#include "dev/UiScript.h"

#include <QDir>
#include <QFile>
#include <QKeySequence>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQmlExpression>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTimer>
#include <QUrl>
#include <QtTest/QTest>

#include <cstdio>

UiScript::UiScript(QQuickWindow *window, const QString &scriptPath, const QString &outDir, const QString &demoDir,
                   const QString &format, QObject *parent)
    : QObject(parent)
    , m_window(window)
    , m_outDir(outDir)
    , m_demoDir(demoDir)
    , m_format(format == QLatin1String("jpg") ? QStringLiteral("jpg") : QStringLiteral("png"))
    , m_timing(qEnvironmentVariableIntValue("VLCX_UI_TIMING") == 1)
{
    QFile f(scriptPath);
    if (f.open(QIODevice::ReadOnly | QIODevice::Text))
        m_lines = QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'));
    else
        std::fprintf(stderr, "ui-script: cannot read %s\n", qPrintable(scriptPath));
    QDir().mkpath(m_outDir);
}

void UiScript::start()
{
    // Keyboard shortcuts only fire in the active window. Without a window manager (Xvfb, CI)
    // nothing activates it, so ask for it.
    if (m_window)
        m_window->requestActivate();
    QTimer::singleShot(300, this, &UiScript::step);
}

void UiScript::step()
{
    while (m_next < m_lines.size()) {
        const QString line = m_lines.at(m_next++).trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#')))
            continue;
        // Each command gets a short pause after it, so animations and libVLC events settle.
        int delay = 350;
        if (line.startsWith(QLatin1String("wait "))) {
            delay = line.mid(5).toInt();
        } else {
            if (m_timing && !m_ticker.isActive()) {
                m_ticker.setInterval(20);
                connect(&m_ticker, &QTimer::timeout, this, [this] {
                    m_maxStall = std::max(m_maxStall, m_lastTick.restart() - 20);
                });
                m_lastTick.start();
                m_ticker.start();
            }
            QElapsedTimer own;
            own.start();
            const qint64 stall = m_maxStall;
            m_maxStall = 0;
            if (!run(line))
                ++m_failures;
            if (m_timing)
                std::printf("ui-script: %lld ms, stall %lld ms before: %s\n", own.elapsed(), stall, qPrintable(line.left(90)));
        }
        QTimer::singleShot(delay, this, &UiScript::step);
        return;
    }
    if (m_timing)
        std::printf("ui-script: stall %lld ms at the end\n", m_maxStall);
    std::printf("ui-script: done, %d check(s), %d failure(s)\n", m_checks, m_failures);
    std::fflush(stdout);
    emit finished(m_failures);
}

bool UiScript::run(const QString &rawLine)
{
    if (!m_window)
        return false;
    QString line = rawLine;
    line.replace(QLatin1String("${DEMO}"), m_demoDir);
    const QString cmd = line.section(QLatin1Char(' '), 0, 0);
    const QString arg = line.section(QLatin1Char(' '), 1).trimmed();
    const QStringList n = arg.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    auto pt = [&n](int i) { return QPoint(n.value(i).toInt(), n.value(i + 1).toInt()); };

    if (cmd == QLatin1String("log")) {
        std::printf("ui-script: %s\n", qPrintable(arg));
    } else if (cmd == QLatin1String("shot")) {
        const QString file = QDir(m_outDir).filePath(arg + QLatin1Char('.') + m_format);
        if (!m_window->grabWindow().save(file, nullptr, m_format == QLatin1String("jpg") ? 88 : -1)) {
            std::printf("ui-script: FAIL cannot save %s\n", qPrintable(file));
            return false;
        }
        std::printf("ui-script: shot %s\n", qPrintable(arg));
    } else if (cmd == QLatin1String("key") || cmd == QLatin1String("type")) {
        if (!m_window->isActive()) {
            m_window->requestActivate();
            if (!QTest::qWaitForWindowActive(m_window.data(), 2000))
                std::printf("ui-script: note: window did not become active; key input may be ignored\n");
        }
        if (cmd == QLatin1String("type")) {
            for (const QChar c : arg)   // keyClicks() exists for widgets only
                QTest::keyClick(m_window.data(), c.toLatin1());
            std::fflush(stdout);
            return true;
        }
        const QKeySequence seq = QKeySequence::fromString(arg);
        if (seq.isEmpty()) {
            std::printf("ui-script: FAIL unknown key '%s'\n", qPrintable(arg));
            return false;
        }
        const QKeyCombination k = seq[0];
        QTest::keyClick(m_window.data(), k.key(), k.keyboardModifiers());
    } else if (cmd == QLatin1String("click")) {
        QTest::mouseClick(m_window.data(), Qt::LeftButton, {}, pt(0));
    } else if (cmd == QLatin1String("rclick")) {
        QTest::mouseClick(m_window.data(), Qt::RightButton, {}, pt(0));
    } else if (cmd == QLatin1String("dclick")) {
        QTest::mouseDClick(m_window.data(), Qt::LeftButton, {}, pt(0));
    } else if (cmd == QLatin1String("move")) {
        QTest::mouseMove(m_window.data(), pt(0));
    } else if (cmd == QLatin1String("drag")) {
        const QPoint a = pt(0), b = pt(2);
        QTest::mousePress(m_window.data(), Qt::LeftButton, {}, a);
        for (int i = 1; i <= 12; ++i)
            QTest::mouseMove(m_window.data(), a + (b - a) * i / 12, 15);
        QTest::mouseRelease(m_window.data(), Qt::LeftButton, {}, b, 30);
    } else if (cmd == QLatin1String("open")) {
        QQmlExpression e(qmlContext(m_window.data()), m_window.data(),
                         QStringLiteral("player.openUrls([\"%1\"])").arg(QUrl::fromLocalFile(arg).toString()));
        e.evaluate();
        if (e.hasError()) {
            std::printf("ui-script: FAIL open: %s\n", qPrintable(e.error().description()));
            return false;
        }
    } else if (cmd == QLatin1String("eval")) {
        QQmlExpression e(qmlContext(m_window.data()), m_window.data(), arg);
        e.evaluate();
        if (e.hasError()) {
            std::printf("ui-script: FAIL eval: %s\n", qPrintable(e.error().description()));
            return false;
        }
    } else if (cmd == QLatin1String("expect")) {
        ++m_checks;
        QQmlExpression e(qmlContext(m_window.data()), m_window.data(), arg);
        const QVariant v = e.evaluate();
        const bool ok = !e.hasError() && v.toBool();
        std::printf("ui-script: %s  %s%s\n", ok ? "PASS" : "FAIL", qPrintable(arg),
                    e.hasError() ? qPrintable(QStringLiteral("  (") + e.error().description() + QLatin1Char(')')) : "");
        std::fflush(stdout);
        return ok;
    } else {
        std::printf("ui-script: FAIL unknown command '%s'\n", qPrintable(cmd));
        return false;
    }
    std::fflush(stdout);
    return true;
}
