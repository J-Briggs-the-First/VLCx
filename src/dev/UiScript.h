#pragma once

// UiScript - drives the real app with input events from a small script, for UI checks and the
// preview gallery (`vlcx --ui-script tools/ui-check.vxs --ui-out preview/screens`).
// Events go through Qt's own input path (QTest), so shortcuts, QML handlers, menus and drags behave
// as with a real mouse and keyboard. One command per line:
//
//   wait <ms>                 shot <name>                  log <text>
//   key <sequence>            (e.g. key Ctrl+E, key Space, key Alt+Right, key Esc)
//   type <text>               click <x> <y>    rclick <x> <y>    dclick <x> <y>
//   move <x> <y>              drag <x1> <y1> <x2> <y2>
//   expect <qml expression>   (evaluated on the main window; FAIL is reported, the script goes on)
//   open <path>               (plays a file)
//   eval <qml expression>     (runs it for its effect, e.g. to fill the queue)
//
// Lines starting with # are comments. ${DEMO} expands to the --ui-demo directory.

#include <QObject>
#include <QPointer>
#include <QStringList>

class QQuickWindow;

class UiScript : public QObject {
    Q_OBJECT

public:
    UiScript(QQuickWindow *window, const QString &scriptPath, const QString &outDir, const QString &demoDir,
             const QString &format = QStringLiteral("png"), QObject *parent = nullptr);
    void start();

signals:
    void finished(int failures);

private:
    void step();
    bool run(const QString &line);

    QPointer<QQuickWindow> m_window;
    QStringList m_lines;
    QString m_outDir;
    QString m_demoDir;
    QString m_format;       // "png" or "jpg" (smaller, for galleries kept in the repository)
    int m_next = 0;
    int m_failures = 0;
    int m_checks = 0;
};
