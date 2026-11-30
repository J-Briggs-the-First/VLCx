#include "music/TrackMatcher.h"

#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <cmath>

namespace {

// Lower case, accents removed, "&" → "and", punctuation → spaces, spaces collapsed.
QString fold(QString s)
{
    s = s.normalized(QString::NormalizationForm_KD);
    QString out;
    out.reserve(s.size());
    for (const QChar c : std::as_const(s)) {
        if (c.category() == QChar::Mark_NonSpacing)
            continue;
        if (c == QLatin1Char('&') || c == QLatin1Char('+'))
            out += QLatin1String(" and ");
        else if (c.isLetterOrNumber())
            out += c.toLower();
        else if (c == QLatin1Char('\''))
            continue;   // "don't" = "dont"
        else
            out += QLatin1Char(' ');
    }
    return out.simplified();
}

int levenshtein(const QString &a, const QString &b)
{
    QVector<int> prev(b.size() + 1), cur(b.size() + 1);
    for (int j = 0; j <= b.size(); ++j)
        prev[j] = j;
    for (int i = 1; i <= a.size(); ++i) {
        cur[0] = i;
        for (int j = 1; j <= b.size(); ++j)
            cur[j] = std::min({ prev[j] + 1, cur[j - 1] + 1, prev[j - 1] + (a.at(i - 1) == b.at(j - 1) ? 0 : 1) });
        std::swap(prev, cur);
    }
    return prev[b.size()];
}

double ratio(const QString &a, const QString &b)
{
    if (a.isEmpty() && b.isEmpty())
        return 1.0;
    const int longest = int(std::max(a.size(), b.size()));
    return 1.0 - double(levenshtein(a, b)) / longest;
}

double tokenDice(const QStringList &a, const QStringList &b)
{
    if (a.isEmpty() || b.isEmpty())
        return 0;
    const QSet<QString> sa(a.cbegin(), a.cend()), sb(b.cbegin(), b.cend());
    int common = 0;
    for (const QString &t : sa)
        common += sb.contains(t) ? 1 : 0;
    return 2.0 * common / (sa.size() + sb.size());
}

} // namespace

QString TrackMatcher::normalizeTitle(const QString &title)
{
    QString t = title;
    // Credits and edition notes in brackets or after " - ": (feat. X), [Remastered 2011], - Radio Edit…
    static const QRegularExpression credits(QStringLiteral("\\s*[\\(\\[](feat\\.?|ft\\.?|featuring|with)\\s[^\\)\\]]*[\\)\\]]"),
                                            QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression creditsTail(QStringLiteral("\\s+(feat\\.?|ft\\.?|featuring)\\s.*$"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression edition(
        QStringLiteral("\\s*(?:[\\(\\[]|\\s-\\s)\\s*(?:\\d{4}\\s+)?(?:remaster(?:ed)?|re-?master(?:ed)?|radio edit|single version|album version|"
                       "original mix|mono|stereo|deluxe(?: edition)?|bonus track|explicit|clean)(?:\\s+(?:version|edition|mix))?"
                       "(?:\\s+\\d{4})?\\s*[\\)\\]]?"),
        QRegularExpression::CaseInsensitiveOption);
    t.remove(credits);
    t.remove(creditsTail);
    t.remove(edition);
    return fold(t);
}

QStringList TrackMatcher::artistNames(const QString &artist)
{
    QString a = artist;
    static const QRegularExpression separators(QStringLiteral("\\s*(?:,|;|/|\\bfeat\\.?|\\bft\\.?|\\bfeaturing\\b|\\bwith\\b|\\bx\\b|&|\\band\\b)\\s*"),
                                               QRegularExpression::CaseInsensitiveOption);
    QStringList out;
    for (const QString &part : a.split(separators, Qt::SkipEmptyParts)) {
        QString n = fold(part);
        if (n.startsWith(QLatin1String("the ")))
            n = n.mid(4);   // "The Beatles" = "Beatles"
        if (!n.isEmpty())
            out.append(n);
    }
    return out;
}

double TrackMatcher::titleSimilarity(const QString &a, const QString &b)
{
    const QString na = normalizeTitle(a), nb = normalizeTitle(b);
    if (na.isEmpty() || nb.isEmpty())
        return 0;
    if (na == nb)
        return 1.0;
    const double edit = ratio(na, nb);
    const double words = tokenDice(na.split(QLatin1Char(' ')), nb.split(QLatin1Char(' ')));
    double s = std::max(edit, words * 0.95);
    // "Song" vs "Song (Live)": a different recording, never a full match.
    static const QStringList variants = { QStringLiteral("live"), QStringLiteral("acoustic"), QStringLiteral("remix"),
                                          QStringLiteral("instrumental"), QStringLiteral("demo"), QStringLiteral("karaoke") };
    for (const QString &v : variants) {
        const bool inA = na.split(QLatin1Char(' ')).contains(v), inB = nb.split(QLatin1Char(' ')).contains(v);
        if (inA != inB)
            s = std::min(s, 0.7);
    }
    return s;
}

double TrackMatcher::score(const MatchTrack &wanted, const MatchTrack &local)
{
    const double title = titleSimilarity(wanted.title, local.title);
    if (title < 0.5)
        return title * 0.6;

    // Artist: any credited artist in common counts fully; otherwise the closest names.
    double artist = 0.5;   // unknown on either side: neutral
    const QStringList wa = artistNames(wanted.artist), la = artistNames(local.artist);
    if (!wa.isEmpty() && !la.isEmpty()) {
        artist = 0;
        for (const QString &x : wa)
            for (const QString &y : la)
                artist = std::max(artist, x == y ? 1.0 : ratio(x, y));
    }

    double duration = 0.5;   // unknown: neutral
    if (wanted.durationMs > 0 && local.durationMs > 0) {
        const double diff = std::abs(double(wanted.durationMs - local.durationMs)) / 1000.0;
        duration = diff <= 3 ? 1.0 : diff >= 15 ? 0.0 : 1.0 - (diff - 3) / 12.0;
    }

    double s = title * 0.6 + artist * 0.3 + duration * 0.1;
    if (!wanted.album.isEmpty() && fold(wanted.album) == fold(local.album))
        s += 0.05;
    return std::min(1.0, s);
}

QString TrackMatcher::titleFromFileName(const QString &fileName)
{
    QString base = QFileInfo(fileName).completeBaseName();
    static const QRegularExpression number(QStringLiteral("^\\s*(?:\\d{1,3}|[A-D]\\d{1,2})\\s*[-._)]?\\s+"));
    base.remove(number);
    const QStringList parts = base.split(QStringLiteral(" - "));
    return parts.last().trimmed();
}

QString TrackMatcher::artistFromFileName(const QString &fileName)
{
    QString base = QFileInfo(fileName).completeBaseName();
    static const QRegularExpression number(QStringLiteral("^\\s*(?:\\d{1,3}|[A-D]\\d{1,2})\\s*[-._)]?\\s+"));
    base.remove(number);
    const QStringList parts = base.split(QStringLiteral(" - "));
    return parts.size() >= 2 ? parts.at(parts.size() - 2).trimmed() : QString();
}

TrackMatcher::TrackMatcher(const QVector<MatchTrack> &locals)
    : m_locals(locals)
{
    m_titles.reserve(locals.size());
    for (int i = 0; i < locals.size(); ++i) {
        const QString t = normalizeTitle(locals.at(i).title);
        m_titles.append(t);
        for (const QString &w : t.split(QLatin1Char(' '), Qt::SkipEmptyParts))
            m_byWord[w].append(i);
    }
}

MatchResult TrackMatcher::best(const MatchTrack &wanted) const
{
    MatchResult result { {}, 0, QStringLiteral("missing") };
    const QString t = normalizeTitle(wanted.title);
    // Candidates: songs sharing title words, ranked by how many they share (weighted towards rare
    // words); only the best few get the full score. Common words ("the", "love", "song") alone never
    // drag the whole library in. Exact title matches always make the list.
    const QStringList words = t.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    QHash<int, double> overlap;
    for (const QString &w : words) {
        const auto it = m_byWord.constFind(w);
        if (it == m_byWord.cend())
            continue;
        const double weight = 1.0 / std::log2(2.0 + it->size());   // rarer word, more weight
        for (int i : *it)
            overlap[i] += weight;
    }
    QVector<QPair<double, int>> ranked;
    ranked.reserve(overlap.size());
    for (auto it = overlap.cbegin(); it != overlap.cend(); ++it)
        ranked.append({ m_titles.at(it.key()) == t ? 1e9 : it.value(), it.key() });
    constexpr int kKeep = 40;
    if (ranked.size() > kKeep) {
        std::partial_sort(ranked.begin(), ranked.begin() + kKeep, ranked.end(),
                          [](const auto &a, const auto &b) { return a.first > b.first; });
        ranked.resize(kKeep);
    }
    QVector<int> candidates;
    for (const auto &r : std::as_const(ranked))
        candidates.append(r.second);
    for (int i : std::as_const(candidates)) {
        const double s = score(wanted, m_locals.at(i));
        if (s > result.score) {
            result.score = s;
            result.key = m_locals.at(i).key;
        }
    }
    result.state = result.score >= kFound ? QStringLiteral("found") : result.score >= kCheck ? QStringLiteral("check") : QStringLiteral("missing");
    if (result.state == QLatin1String("missing"))
        result.key.clear();
    return result;
}
