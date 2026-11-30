// VlcPlayer: chapters and the item's subtitle files (phase 6). Split from VlcPlayer.cpp to keep it readable.

#include "engine/VlcPlayer.h"

#include <QCollator>
#include <QDir>
#include <QFileInfo>
#include <QUrl>

#include "engine/LibVlc.h"

#include <algorithm>

void VlcPlayer::resetMarks()
{
    if (!m_chapters.isEmpty()) {
        m_chapters.clear();
        emit chaptersChanged();
    }
    if (m_chapter != -1) {
        m_chapter = -1;
        emit chapterChanged();
    }
    QVariantList files;
    const QUrl url = currentUrl();
    // Subtitle files only matter for video; a 1,500-song music folder isn't scanned on every song.
    if (url.isLocalFile() && mediaKind(url.fileName()) != QLatin1String("audio")) {
        for (const QString &f : siblingSubtitleFiles(url.toLocalFile()))
            files.append(QVariantMap { { QStringLiteral("url"), QUrl::fromLocalFile(f) }, { QStringLiteral("name"), QFileInfo(f).fileName() } });
    }
    if (files != m_subtitleFiles) {
        m_subtitleFiles = files;
        emit subtitleFilesChanged();
    }
}

void VlcPlayer::refreshChapters()
{
    if (!m_player)
        return;
    QVariantList list;
    libvlc_chapter_description_t **chapters = nullptr;
    const int count = libvlc_media_player_get_full_chapter_descriptions(m_player, -1, &chapters);
    for (int i = 0; i < count; ++i) {
        const libvlc_chapter_description_t *c = chapters[i];
        QString name = c->psz_name ? QString::fromUtf8(c->psz_name).trimmed() : QString();
        if (name.isEmpty())
            name = tr("Chapter %1").arg(i + 1);
        list.append(QVariantMap { { QStringLiteral("index"), i }, { QStringLiteral("name"), name },
                                  { QStringLiteral("time"), qint64(c->i_time_offset) }, { QStringLiteral("duration"), qint64(c->i_duration) } });
    }
    if (chapters && count > 0)
        libvlc_chapter_descriptions_release(chapters, unsigned(count));
    // One "chapter" covering everything is no chapter at all.
    if (list.size() == 1)
        list.clear();
    if (list != m_chapters) {
        m_chapters = list;
        emit chaptersChanged();
    }
    updateChapter();
}

void VlcPlayer::updateChapter()
{
    int current = -1;
    for (const QVariant &v : std::as_const(m_chapters)) {
        const QVariantMap c = v.toMap();
        if (c.value(QStringLiteral("time")).toLongLong() <= m_time + 250)   // a just-started chapter counts
            current = c.value(QStringLiteral("index")).toInt();
    }
    if (current != m_chapter) {
        m_chapter = current;
        emit chapterChanged();
    }
}

void VlcPlayer::setChapter(int index)
{
    if (!m_player || index < 0 || index >= m_chapters.size())
        return;
    const qint64 at = m_chapters.at(index).toMap().value(QStringLiteral("time")).toLongLong();
    // Seek by time rather than libvlc_media_player_set_chapter: it works the same whether or not the
    // demuxer has a native chapter seek, and keeps the A→B loop and the OSD logic in one place.
    jump(at - m_time);
}

QString VlcPlayer::nextChapter()
{
    if (m_chapters.isEmpty() || m_chapter + 1 >= m_chapters.size())
        return {};
    const int target = m_chapter + 1;
    setChapter(target);
    return m_chapters.at(target).toMap().value(QStringLiteral("name")).toString();
}

QString VlcPlayer::previousChapter()
{
    if (m_chapters.isEmpty())
        return {};
    // Like VLC: Shift+P always goes to the chapter before (or to the start of the first one).
    const int target = std::max(0, m_chapter - 1);
    setChapter(target);
    return m_chapters.at(target).toMap().value(QStringLiteral("name")).toString();
}

QStringList VlcPlayer::siblingSubtitleFiles(const QString &mediaFile)
{
    const QFileInfo media(mediaFile);
    const QString base = media.completeBaseName().toLower();
    if (base.isEmpty())
        return {};
    static const QStringList kExt = { QStringLiteral("srt"), QStringLiteral("vtt"), QStringLiteral("ass"), QStringLiteral("ssa") };
    QStringList out;
    const QFileInfoList entries = media.dir().entryInfoList(QDir::Files | QDir::Readable);
    for (const QFileInfo &f : entries) {
        if (!kExt.contains(f.suffix().toLower()))
            continue;
        const QString name = f.completeBaseName().toLower();
        // "Film.srt", "Film.en.srt", "Film - English.ass"; not "Film 2.srt" (another film) or "Filmography.srt".
        if (name == base) {
            out.append(f.absoluteFilePath());
            continue;
        }
        if (!name.startsWith(base) || name.at(base.size()).isLetterOrNumber())
            continue;
        qsizetype i = base.size();
        while (i < name.size() && QStringLiteral(" ._-[(").contains(name.at(i)))
            ++i;
        if (i < name.size() && !name.at(i).isDigit())
            out.append(f.absoluteFilePath());
    }
    QCollator collator;
    collator.setNumericMode(true);
    std::sort(out.begin(), out.end(), [&collator](const QString &a, const QString &b) { return collator.compare(a, b) < 0; });
    return out;
}
