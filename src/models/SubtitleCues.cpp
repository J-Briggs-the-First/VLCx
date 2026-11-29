#include "models/SubtitleCues.h"

#include <QFile>
#include <QRegularExpression>
#include <QStringDecoder>

#include <algorithm>

namespace {

constexpr qint64 kMaxFileSize = 8 * 1024 * 1024;   // subtitle files are small; refuse anything odd

// Removes formatting: <i>…</i>, <font …>, {\an8} and ASS override blocks; \N and \n become line breaks.
QString plainText(QString text)
{
    static const QRegularExpression tags(QStringLiteral("<[^>]*>"));
    static const QRegularExpression overrides(QStringLiteral("\\{[^}]*\\}"));
    text.replace(QLatin1String("\\N"), QLatin1String("\n")).replace(QLatin1String("\\n"), QLatin1String("\n"));
    text.replace(QLatin1String("\\h"), QLatin1String(" "));
    text.remove(tags).remove(overrides);
    return text.trimmed();
}

QVector<SubtitleCue> parseSrtOrVtt(const QStringList &lines)
{
    QVector<SubtitleCue> out;
    for (qsizetype i = 0; i < lines.size(); ++i) {
        const QString &line = lines.at(i);
        const qsizetype arrow = line.indexOf(QLatin1String("-->"));
        if (arrow < 0)
            continue;
        const qint64 start = SubtitleCues::parseTime(QStringView(line).left(arrow).trimmed());
        // WebVTT puts cue settings after the end time ("00:01.000 --> 00:02.000 align:start").
        QStringView rest = QStringView(line).mid(arrow + 3).trimmed();
        const qsizetype space = rest.indexOf(QLatin1Char(' '));
        const qint64 end = SubtitleCues::parseTime(space < 0 ? rest : rest.left(space));
        if (start < 0 || end < 0)
            continue;
        QStringList text;
        while (i + 1 < lines.size() && !lines.at(i + 1).trimmed().isEmpty() && !lines.at(i + 1).contains(QLatin1String("-->")))
            text.append(lines.at(++i));
        out.append({ start, std::max(start, end), plainText(text.join(QLatin1Char('\n'))) });
    }
    return out;
}

QVector<SubtitleCue> parseAss(const QStringList &lines)
{
    QVector<SubtitleCue> out;
    // The [Events] "Format:" line names the fields; Text is always last and may contain commas.
    QStringList format = { QStringLiteral("layer"), QStringLiteral("start"), QStringLiteral("end"), QStringLiteral("style"),
                           QStringLiteral("name"), QStringLiteral("marginl"), QStringLiteral("marginr"),
                           QStringLiteral("marginv"), QStringLiteral("effect"), QStringLiteral("text") };
    bool inEvents = false;
    for (const QString &raw : lines) {
        const QString line = raw.trimmed();
        if (line.startsWith(QLatin1Char('['))) {
            inEvents = line.compare(QLatin1String("[Events]"), Qt::CaseInsensitive) == 0;
            continue;
        }
        if (!inEvents)
            continue;
        if (line.startsWith(QLatin1String("Format:"), Qt::CaseInsensitive)) {
            format.clear();
            for (const QString &f : line.mid(7).split(QLatin1Char(',')))
                format.append(f.trimmed().toLower());
            continue;
        }
        if (!line.startsWith(QLatin1String("Dialogue:"), Qt::CaseInsensitive))
            continue;
        const QStringList fields = line.mid(9).split(QLatin1Char(','));
        if (fields.size() < format.size())
            continue;
        const qsizetype s = format.indexOf(QLatin1String("start"));
        const qsizetype e = format.indexOf(QLatin1String("end"));
        if (s < 0 || e < 0)
            continue;
        const qint64 start = SubtitleCues::parseTime(fields.at(s).trimmed());
        const qint64 end = SubtitleCues::parseTime(fields.at(e).trimmed());
        if (start < 0 || end < 0)
            continue;
        const QString text = fields.mid(format.size() - 1).join(QLatin1Char(','));
        out.append({ start, std::max(start, end), plainText(text) });
    }
    return out;
}

} // namespace

SubtitleCues::SubtitleCues(QObject *parent)
    : QObject(parent)
{
}

qint64 SubtitleCues::parseTime(QStringView text)
{
    // [h:]mm:ss[,.]fraction — the fraction is ms (SRT/VTT, 3 digits) or centiseconds (ASS, 2 digits).
    static const QRegularExpression re(QStringLiteral("^(?:(\\d+):)?(\\d{1,2}):(\\d{1,2})(?:[,.](\\d{1,3}))?$"));
    const QRegularExpressionMatch m = re.match(text.toString());   // matchView() is Qt 6.5+
    if (!m.hasMatch())
        return -1;
    const qint64 h = m.capturedView(1).isEmpty() ? 0 : m.capturedView(1).toLongLong();
    const qint64 min = m.capturedView(2).toLongLong();
    const qint64 sec = m.capturedView(3).toLongLong();
    const QStringView frac = m.capturedView(4);
    qint64 ms = 0;
    if (!frac.isEmpty()) {
        ms = frac.toLongLong();
        if (frac.size() == 1)
            ms *= 100;
        else if (frac.size() == 2)
            ms *= 10;
    }
    return ((h * 60 + min) * 60 + sec) * 1000 + ms;
}

QString SubtitleCues::decode(const QByteArray &data)
{
    QStringDecoder utf8(QStringDecoder::Utf8);
    const QString text = utf8.decode(data);
    if (!utf8.hasError())
        return text.startsWith(QChar(0xFEFF)) ? text.mid(1) : text;
    return QString::fromLatin1(data);   // older files are often Windows-1252; close enough for the timeline
}

QVector<SubtitleCue> SubtitleCues::parse(const QByteArray &data, const QString &hint)
{
    const QString text = decode(data);
    QStringList lines = text.split(QLatin1Char('\n'));
    for (QString &l : lines)
        if (l.endsWith(QLatin1Char('\r')))
            l.chop(1);
    const bool ass = hint.endsWith(QLatin1String("ass"), Qt::CaseInsensitive) || hint.endsWith(QLatin1String("ssa"), Qt::CaseInsensitive)
                     || text.contains(QLatin1String("[Script Info]")) || text.contains(QLatin1String("\nDialogue:"));
    QVector<SubtitleCue> cues = ass ? parseAss(lines) : parseSrtOrVtt(lines);
    std::stable_sort(cues.begin(), cues.end(), [](const SubtitleCue &a, const SubtitleCue &b) { return a.start < b.start; });
    return cues;
}

void SubtitleCues::setSource(const QUrl &url)
{
    if (url == m_source)
        return;
    m_source = url;
    m_cues.clear();
    m_error.clear();
    if (url.isLocalFile()) {
        QFile f(url.toLocalFile());
        if (f.size() > kMaxFileSize)
            m_error = tr("This file is too large to be a subtitle file.");
        else if (!f.open(QIODevice::ReadOnly))
            m_error = tr("Could not read \"%1\".").arg(url.fileName());
        else
            m_cues = parse(f.readAll(), url.fileName());
        if (m_error.isEmpty() && m_cues.isEmpty())
            m_error = tr("No subtitle lines were found in \"%1\".").arg(url.fileName());
    } else if (!url.isEmpty()) {
        m_error = tr("Only subtitle files on this computer can be shown on the timeline.");
    }
    emit changed();
}

QVariantList SubtitleCues::between(qint64 fromMs, qint64 toMs) const
{
    QVariantList out;
    for (qsizetype i = 0; i < m_cues.size(); ++i) {
        const SubtitleCue &c = m_cues.at(i);
        if (c.start > toMs)
            break;
        if (c.end < fromMs)
            continue;
        out.append(QVariantMap { { QStringLiteral("index"), int(i) }, { QStringLiteral("start"), c.start },
                                 { QStringLiteral("end"), c.end }, { QStringLiteral("text"), c.text } });
    }
    return out;
}

int SubtitleCues::indexAt(qint64 ms) const
{
    for (qsizetype i = 0; i < m_cues.size(); ++i) {
        const SubtitleCue &c = m_cues.at(i);
        if (c.start > ms)
            break;
        if (ms <= c.end)
            return int(i);
    }
    return -1;
}
