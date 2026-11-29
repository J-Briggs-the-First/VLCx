// Library, queue and thumbnail tests against SQLite and the real libVLC.
// Builds a small media tree with ffmpeg; skipped when ffmpeg is missing.

#include "engine/VlcPlayer.h"
#include "library/Library.h"
#include "models/QueueModel.h"

#include <QDir>
#include <QFile>
#include <QImageReader>
#include <QProcess>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

class TestLibrary : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    QString m_ffmpeg;
    QString m_shows, m_music, m_elsewhere;
    QString m_ep2, m_ep10, m_long, m_song;

    bool ffmpeg(const QStringList &args)
    {
        QProcess p;
        p.start(m_ffmpeg, QStringList { "-loglevel", "error", "-y" } + args);
        return p.waitForFinished(60000) && p.exitCode() == 0;
    }
    bool video(const QString &path, double seconds)
    {
        QDir().mkpath(QFileInfo(path).absolutePath());
        return ffmpeg({ "-f", "lavfi", "-i", "testsrc2=size=320x240:rate=25", "-f", "lavfi", "-i", "sine=frequency=330",
                        "-t", QString::number(seconds), "-c:v", "libx264", "-preset", "ultrafast", "-pix_fmt", "yuv420p",
                        "-c:a", "aac", path });
    }
    // A fresh library on its own database file.
    void setUp(Library &lib, const QString &name)
    {
        lib.setDatabasePath(m_dir.filePath(name + ".sqlite"));
        lib.setThumbnailDirectory(m_dir.filePath(name + "-thumbs"));
    }
    static QStringList names(const QVariantList &items)
    {
        QStringList out;
        for (const QVariant &v : items)
            out << v.toMap().value("name").toString();
        return out;
    }

private slots:
    void initTestCase()
    {
        qputenv("VLCX_VLC_ARGS", "--vout=dummy --aout=dummy");
        m_ffmpeg = QStandardPaths::findExecutable("ffmpeg");
        if (m_ffmpeg.isEmpty())
            QSKIP("ffmpeg not found");
        QVERIFY(m_dir.isValid());
        m_shows = m_dir.filePath("Videos/Shows");
        m_music = m_dir.filePath("Music");
        m_elsewhere = m_dir.filePath("Downloads");
        m_ep2 = m_shows + "/The Wand/S01/The Wand E2.mkv";
        m_ep10 = m_shows + "/The Wand/S01/The Wand E10.mkv";
        m_long = m_shows + "/Film/Long film.mkv";
        QVERIFY(video(m_ep2, 1.5));
        QVERIFY(video(m_ep10, 1.5));
        QVERIFY(video(m_long, 60));
        QVERIFY(video(m_elsewhere + "/clip.mkv", 1.5));
        QFile notes(m_shows + "/The Wand/notes.txt");
        QVERIFY(notes.open(QIODevice::WriteOnly));
        notes.write("not media");
        notes.close();
        m_song = m_music + "/Juxtopposed/Theme.mp3";
        QDir().mkpath(QFileInfo(m_song).absolutePath());
        QVERIFY(ffmpeg({ "-f", "lavfi", "-i", "sine=frequency=440", "-t", "2", "-c:a", "libmp3lame",
                         "-metadata", "title=Main Theme", "-metadata", "artist=Juxtopposed", "-metadata", "album=Redesign OST",
                         m_song }));
    }

    void scanAndBrowse()
    {
        Library lib;
        setUp(lib, "browse");
        QVERIFY(lib.empty());
        QSignalSpy scanned(&lib, &Library::scanFinished);
        QVERIFY(lib.addRoot(QUrl::fromLocalFile(m_shows), "video"));
        QVERIFY(!lib.addRoot(QUrl::fromLocalFile(m_dir.filePath("missing")), "video"));
        QTRY_COMPARE_WITH_TIMEOUT(scanned.count(), 1, 10000);
        QCOMPARE(scanned.first().at(0).toInt(), 3);               // 3 videos, notes.txt ignored
        QVERIFY(!lib.empty());

        // One video folder: the Videos section shows its contents directly.
        QCOMPARE(names(lib.browse("videos")), (QStringList { "Film", "The Wand" }));
        QCOMPARE(lib.roots().first().toMap().value("count").toInt(), 3);

        QCOMPARE(names(lib.browse(m_shows)), (QStringList { "Film", "The Wand" }));
        const QVariantList wand = lib.browse(m_shows + "/The Wand");
        QCOMPARE(names(wand), QStringList { "S01" });
        QCOMPARE(wand.first().toMap().value("type").toString(), QStringLiteral("folder"));
        QCOMPARE(names(lib.browse(m_shows + "/The Wand/S01")), (QStringList { "The Wand E2.mkv", "The Wand E10.mkv" }));
        QCOMPARE(names(lib.browse(m_shows + "/The Wand/S01", "name", "e10")), QStringList { "The Wand E10.mkv" });

        QCOMPARE(lib.sectionOf(m_shows + "/The Wand/S01"), QStringLiteral("videos"));
        QStringList crumbs;
        for (const QVariant &c : lib.breadcrumbs(m_shows + "/The Wand/S01"))
            crumbs << c.toMap().value("name").toString();
        QCOMPARE(crumbs, (QStringList { "Videos", "The Wand", "S01" }));   // no "Videos › Shows" duplicate

        // Two video folders: the section lists both, and the address bar names the folder.
        QVERIFY(lib.addRoot(QUrl::fromLocalFile(m_elsewhere), "video"));
        QTRY_VERIFY_WITH_TIMEOUT(!lib.scanning(), 10000);
        QTRY_COMPARE_WITH_TIMEOUT(scanned.count(), 2, 10000);
        QCOMPARE(names(lib.browse("videos")), (QStringList { "Downloads", "Shows" }));
        crumbs.clear();
        for (const QVariant &c : lib.breadcrumbs(m_shows + "/The Wand"))
            crumbs << c.toMap().value("name").toString();
        QCOMPARE(crumbs, (QStringList { "Videos", "Shows", "The Wand" }));
        lib.removeRoot(m_elsewhere);

        QCOMPARE(names(lib.search("wand e")), (QStringList { "The Wand E10.mkv", "The Wand E2.mkv" }));
        QCOMPARE(lib.recentlyAdded(10).size(), 3);

        // Rescan notices files added and removed on disk.
        const QString extra = m_shows + "/The Wand/S01/The Wand E3.mkv";
        QVERIFY(QFile::copy(m_ep2, extra));
        QVERIFY(QFile::rename(m_ep10, m_ep10 + ".bak"));
        lib.rescan();
        QTRY_COMPARE_WITH_TIMEOUT(scanned.count(), 3, 10000);
        QCOMPARE(scanned.last().at(0).toInt(), 1);
        QCOMPARE(scanned.last().at(1).toInt(), 1);
        QCOMPARE(names(lib.browse(m_shows + "/The Wand/S01")), (QStringList { "The Wand E2.mkv", "The Wand E3.mkv" }));
        QVERIFY(QFile::rename(m_ep10 + ".bak", m_ep10));
        QVERIFY(QFile::remove(extra));

        lib.pin("folder", m_shows + "/The Wand", "The Wand");
        QVERIFY(lib.isPinned("folder", m_shows + "/The Wand"));
        lib.removeRoot(m_shows);                                  // media and folder pins go with it
        QVERIFY(lib.empty());
        QVERIFY(lib.browse(m_shows).isEmpty() || lib.browse(m_shows).first().toMap().value("count").toInt() == -1);
        QVERIFY(lib.pins().isEmpty());
    }

    void folderOutsideLibrary()
    {
        Library lib;
        setUp(lib, "outside");
        const QVariantList items = lib.browse(m_elsewhere);       // read from disk
        QCOMPARE(names(items), QStringList { "clip.mkv" });
        QCOMPARE(lib.sectionOf(m_elsewhere), QString());
        QCOMPARE(lib.breadcrumbs(m_elsewhere).size(), 1);
    }

    void progressAndResume()
    {
        VlcPlayer player;
        Library lib;
        setUp(lib, "progress");
        lib.addRoot(QUrl::fromLocalFile(m_shows), "video");
        QTRY_VERIFY_WITH_TIMEOUT(!lib.scanning(), 10000);
        lib.setPlayer(&player);

        const QUrl longUrl = QUrl::fromLocalFile(m_long);
        player.openUrls({ longUrl });
        QTRY_VERIFY_WITH_TIMEOUT(player.playing() && player.length() > 0, 10000);
        player.jump(40000);
        QTRY_VERIFY_WITH_TIMEOUT(player.time() >= 40000, 10000);
        QTest::qWait(300);

        // Switching items saves where we were.
        const QUrl ep = QUrl::fromLocalFile(m_ep2);
        player.openUrls({ ep });
        const qint64 resume = lib.resumePosition(longUrl);
        QVERIFY2(resume >= 39000 && resume <= 45000, qPrintable(QString::number(resume)));
        const QVariantList cont = lib.continueWatching();
        QCOMPARE(cont.size(), 1);
        QCOMPARE(cont.first().toMap().value("name").toString(), QStringLiteral("Long film.mkv"));
        QVERIFY(cont.first().toMap().value("durationMs").toLongLong() >= 59000);

        // Played to the end: watched, nothing to resume.
        QSignalSpy ended(&player, &VlcPlayer::endReached);
        QTRY_COMPARE_WITH_TIMEOUT(ended.count(), 1, 10000);
        QCOMPARE(lib.resumePosition(ep), 0);
        bool watched = false;
        for (const QVariant &v : lib.browse(m_shows + "/The Wand/S01"))
            if (v.toMap().value("name") == "The Wand E2.mkv")
                watched = v.toMap().value("watched").toBool();
        QVERIFY(watched);
        QCOMPARE(lib.browse(m_shows + "/The Wand/S01", "unwatched").first().toMap().value("name").toString(),
                 QStringLiteral("The Wand E10.mkv"));
        QCOMPARE(lib.browse(m_shows + "/The Wand", "name").first().toMap().value("watchedCount").toInt(), 1);

        QCOMPARE(lib.history().size(), 2);
        lib.setWatched(longUrl, true);
        QCOMPARE(lib.resumePosition(longUrl), 0);
        QVERIFY(lib.continueWatching().isEmpty());
        lib.clearHistory();
        QVERIFY(lib.history().isEmpty());
        player.stop();
    }

    void playlistsStreamsPins()
    {
        Library lib;
        setUp(lib, "lists");
        const QUrl a = QUrl::fromLocalFile(m_ep2), b = QUrl::fromLocalFile(m_ep10), c = QUrl::fromLocalFile(m_long);
        QCOMPARE(lib.createPlaylist("  ", { a }), -1);
        const int id = lib.createPlaylist("Binge", { a, b });
        QVERIFY(id > 0);
        lib.addToPlaylist(id, { c });
        QCOMPARE(lib.playlists().first().toMap().value("count").toInt(), 3);
        QCOMPARE(lib.playlistUrls(id), (QList<QUrl> { a, b, c }));
        lib.removeFromPlaylist(id, 0);
        QCOMPARE(lib.playlistUrls(id), (QList<QUrl> { b, c }));
        QCOMPARE(lib.playlistItems(id).at(1).toMap().value("pos").toInt(), 1);   // renumbered
        lib.renamePlaylist(id, "Weekend");
        QCOMPARE(lib.playlists().first().toMap().value("name").toString(), QStringLiteral("Weekend"));
        lib.pin("playlist", QString::number(id), "Weekend");
        lib.deletePlaylist(id);
        QVERIFY(lib.playlists().isEmpty());
        QVERIFY(lib.pins().isEmpty());

        QVERIFY(lib.addStream(QUrl("https://example.com/tv/index.m3u"), "Public TV"));
        QVERIFY(!lib.addStream(QUrl("no scheme"), "x"));
        QVERIFY(lib.addStream(QUrl("https://example.com/tv/index.m3u"), "Renamed"));  // same URL: updated, not duplicated
        QCOMPARE(lib.streams().size(), 1);
        QCOMPARE(lib.streams().first().toMap().value("title").toString(), QStringLiteral("Renamed"));
        lib.removeStream(lib.streams().first().toMap().value("id").toInt());
        QVERIFY(lib.streams().isEmpty());
    }

    void thumbnailsAndMusicTags()
    {
        Library lib;
        setUp(lib, "thumbs");
        lib.addRoot(QUrl::fromLocalFile(m_shows), "video");
        lib.addRoot(QUrl::fromLocalFile(m_music), "music");
        QTRY_VERIFY_WITH_TIMEOUT(!lib.scanning(), 10000);
        lib.rescan();                                    // second root queued while the first scan ran
        QTRY_VERIFY_WITH_TIMEOUT(!lib.scanning(), 10000);

        QSignalSpy ready(&lib, &Library::thumbnailReady);
        QCOMPARE(lib.thumbnail(m_long), QString());                      // queued
        QTRY_VERIFY_WITH_TIMEOUT(ready.count() >= 1, 20000);
        const QString image = ready.first().at(1).toString();
        QVERIFY2(QFileInfo::exists(image), qPrintable(image));
        QImageReader reader(image);
        QCOMPARE(reader.format(), QByteArray("jpeg"));
        QCOMPARE(reader.size().width(), 320);
        QCOMPARE(reader.size().height(), 240);
        QCOMPARE(lib.thumbnail(m_long), image);                          // cached

        lib.thumbnail(m_song);                                           // audio: tags (no cover art)
        QTRY_VERIFY_WITH_TIMEOUT(ready.count() >= 2, 20000);
        const QVariantList found = lib.search("Juxtopposed");
        QCOMPARE(found.size(), 1);
        QCOMPARE(found.first().toMap().value("title").toString(), QStringLiteral("Main Theme"));
        QCOMPARE(found.first().toMap().value("album").toString(), QStringLiteral("Redesign OST"));
        QCOMPARE(lib.thumbnail(m_song), QString());                      // no art: not retried forever
        QCOMPARE(names(lib.browse("music")), QStringList { "Juxtopposed" });
    }

    void queueEditing()
    {
        VlcPlayer player;
        QueueModel model;
        model.setPlayer(&player);
        const QUrl a = QUrl::fromLocalFile(m_ep2), b = QUrl::fromLocalFile(m_ep10), c = QUrl::fromLocalFile(m_long);
        player.openUrls({ a, b, c });
        QCOMPARE(model.count(), 3);
        QCOMPARE(player.queueIndex(), 0);

        model.move(0, 2);                           // move the playing item to the end
        QCOMPARE(model.urls(), (QList<QUrl> { b, c, a }));
        QCOMPARE(player.queueIndex(), 2);           // still the same item
        QCOMPARE(model.data(model.index(2), QueueModel::CurrentRole).toBool(), true);

        QVERIFY(!model.remove(2));                  // can't remove what's playing
        QVERIFY(model.remove(0));
        QCOMPARE(model.urls(), (QList<QUrl> { c, a }));
        QCOMPARE(player.queueIndex(), 1);

        player.playNext({ b });                     // goes right after the current item
        QCOMPARE(model.urls(), (QList<QUrl> { c, a, b }));
        player.enqueue({ b });
        QCOMPARE(model.count(), 4);
        player.clearQueue();                        // keeps what's playing
        QCOMPARE(model.urls(), QList<QUrl> { a });
        QCOMPARE(player.queueIndex(), 0);
        player.stop();
    }
};

QTEST_MAIN(TestLibrary)
#include "tst_library.moc"
