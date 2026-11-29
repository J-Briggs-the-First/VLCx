#pragma once

// SubtitleCues - when each line of a subtitle file appears, for the subtitle timeline (brief §5:
// "a subtitle timeline that shows when lines appear, so syncing is drag-to-align").
// libVLC 3 renders subtitles but can't list their lines, so this reads only the timing and text of
// SRT, WebVTT and ASS/SSA files. VLC still draws the subtitles (guardrails/05 rule 4).

#include <QObject>
#include <QString>
#include <QUrl>
#include <QVariantList>
#include <QVector>
#include <QtQml/qqmlregistration.h>

struct SubtitleCue {
    qint64 start = 0;   // ms
    qint64 end = 0;
    QString text;       // plain text, lines joined with "\n"
};

class SubtitleCues : public QObject {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QUrl source READ source WRITE setSource NOTIFY changed)
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)    // "" when the file was read

public:
    explicit SubtitleCues(QObject *parent = nullptr);

    QUrl source() const { return m_source; }
    void setSource(const QUrl &url);
    int count() const { return int(m_cues.size()); }
    QString error() const { return m_error; }

    // Lines overlapping fromMs…toMs: [{ index, start, end, text }].
    Q_INVOKABLE QVariantList between(qint64 fromMs, qint64 toMs) const;
    // The line showing at `ms` (-1 if none).
    Q_INVOKABLE int indexAt(qint64 ms) const;

    // Exposed for tests. `hint` is the file name or extension; the content decides when it's clear.
    static QVector<SubtitleCue> parse(const QByteArray &data, const QString &hint = {});
    // "01:02:03,456", "02:03.456", "1:02:03.45" (ASS centiseconds) → ms; -1 if not a time.
    static qint64 parseTime(QStringView text);
    static QString decode(const QByteArray &data);   // UTF-8 (with or without BOM), else Latin-1

signals:
    void changed();

private:
    QUrl m_source;
    QVector<SubtitleCue> m_cues;   // sorted by start
    QString m_error;
};
