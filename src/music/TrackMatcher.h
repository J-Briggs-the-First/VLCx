#pragma once

// TrackMatcher - finds the local file for a streaming-service track (phase 8: rebuilding Spotify
// playlists from your own music). Pure logic, no I/O, so it is unit-tested on its own.
//
// Scoring: title (60 %), artist (30 %), duration (10 %, within 3 s = full marks, beyond 15 s = none),
// plus a small album bonus. Titles and artists are normalised first: case, accents, punctuation,
// "feat./with" credits, and edition words ("Remastered 2011", "Radio Edit", "Single Version") don't
// count. "Live", "Acoustic", "Remix" and "Instrumental" do count: they're different recordings.
// Thresholds: ≥ 0.85 found, ≥ 0.65 "check" (likely; the user confirms), below that missing.

#include <QHash>
#include <QString>
#include <QStringList>
#include <QVector>

struct MatchTrack {
    QString key;          // local file path, or the service's track id
    QString title;
    QString artist;       // one string; "A, B & C" or "A feat. B" are split for comparison
    QString album;
    qint64 durationMs = 0;
};

struct MatchResult {
    QString key;          // the chosen local track's key ("" when missing)
    double score = 0;
    QString state;        // "found" | "check" | "missing"
};

class TrackMatcher {
public:
    static constexpr double kFound = 0.85;
    static constexpr double kCheck = 0.65;

    // Builds the index once; then best() is fast even for thousands of local songs.
    explicit TrackMatcher(const QVector<MatchTrack> &locals);

    MatchResult best(const MatchTrack &wanted) const;

    // Exposed for tests.
    static QString normalizeTitle(const QString &title);
    static QStringList artistNames(const QString &artist);
    static double titleSimilarity(const QString &a, const QString &b);
    static double score(const MatchTrack &wanted, const MatchTrack &local);
    // A title from a file name when there is no tag: "03 - Artist - Song.mp3" → "Song".
    static QString titleFromFileName(const QString &fileName);
    static QString artistFromFileName(const QString &fileName);

private:
    QVector<MatchTrack> m_locals;
    QVector<QString> m_titles;             // normalised titles, parallel to m_locals
    QHash<QString, QVector<int>> m_byWord; // title word → local indexes (candidates)
};
