// Library, queue and thumbnail tests against SQLite and the real libVLC.
// Builds a small media tree with ffmpeg; skipped when ffmpeg is missing.

#include "engine/VlcPlayer.h"
#include "engine/NetworkBrowser.h"
#include "library/Library.h"
#include "models/QueueModel.h"
#include "music/SpotifyAccount.h"

#include <QDir>
#include <QFile>
#include <QImageReader>
#include <QImage>
#include <QProcess>
#include <QSettings>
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
        QStandardPaths::setTestModeEnabled(true);   // clearThumbnails() also clears the preview caches
        // Settings (the Spotify Client ID) away from the user's own.
        QCoreApplication::setOrganizationName(QStringLiteral("VLCx-tests"));
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_dir.path());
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

        // Audio tags are read by the background sweep after the scan.
        QTRY_COMPARE_WITH_TIMEOUT(lib.search("Juxtopposed").size(), 1, 20000);
        const QVariantList found = lib.search("Juxtopposed");
        QCOMPARE(found.size(), 1);
        QCOMPARE(found.first().toMap().value("title").toString(), QStringLiteral("Main Theme"));
        QCOMPARE(found.first().toMap().value("album").toString(), QStringLiteral("Redesign OST"));
        QCOMPARE(lib.thumbnail(m_song), QString());                      // no art: not retried forever
        QCOMPARE(names(lib.browse("music")), QStringList { "Redesign OST" });        // Music opens on Albums
        QCOMPARE(names(lib.browse("music:folders")), QStringList { "Juxtopposed" });
    }

    void musicViews()
    {
        const QString music = m_dir.filePath("Music2");
        auto song = [&](const QString &file, const QStringList &tags) {
            QStringList args { "-f", "lavfi", "-i", "sine=frequency=500", "-t", "1", "-c:a", "libmp3lame" };
            for (const QString &t : tags)
                args << "-metadata" << t;
            args << music + "/" + file;
            QVERIFY(ffmpeg(args));
        };
        QDir().mkpath(music + "/Mixed");
        song("Mixed/b.mp3", { "title=Second Song", "artist=Juxtopposed", "album=Redesign OST", "genre=Soundtrack", "track=2" });
        song("Mixed/a.mp3", { "title=First Song", "artist=Juxtopposed", "album=Redesign OST", "genre=Soundtrack", "track=1/12" });
        song("Mixed/c.mp3", { "title=Highway", "artist=Juxtopposed", "album=Night Drive", "genre=Synthwave", "track=1", "date=2026" });
        song("Mixed/untagged.mp3", {});

        Library lib;
        setUp(lib, "music");
        QVERIFY(lib.addRoot(QUrl::fromLocalFile(music), "music"));
        // Tags are read in the background after the scan; the views fill in when it's done.
        QTRY_COMPARE_WITH_TIMEOUT(names(lib.browse("music:albums")), (QStringList { "Night Drive", "Redesign OST", "Unknown album" }), 20000);
        // …and the album is complete only when the sweep has read both of its songs (in any order).
        QTRY_COMPARE_WITH_TIMEOUT(lib.browse("music").at(1).toMap().value("count").toInt(), 2, 20000);

        const QVariantList albums = lib.browse("music");
        const QVariantMap ost = albums.at(1).toMap();
        QCOMPARE(ost.value("type").toString(), QStringLiteral("album"));
        QCOMPARE(ost.value("artist").toString(), QStringLiteral("Juxtopposed"));
        QCOMPARE(ost.value("count").toInt(), 2);
        QCOMPARE(albums.at(0).toMap().value("year").toString(), QStringLiteral("2026"));

        // An album lists its songs in track order (not file-name order).
        QStringList titles;
        for (const QVariant &v : lib.browse(ost.value("location").toString()))
            titles << v.toMap().value("title").toString();
        QCOMPARE(titles, (QStringList { "First Song", "Second Song" }));
        QCOMPARE(lib.mediaUrlsUnder(ost.value("location").toString()).first().fileName(), QStringLiteral("a.mp3"));
        QStringList crumbs;
        for (const QVariant &c : lib.breadcrumbs(ost.value("location").toString()))
            crumbs << c.toMap().value("name").toString();
        QCOMPARE(crumbs, (QStringList { "Music", "Albums", "Redesign OST" }));

        QCOMPARE(names(lib.browse("music:artists")), (QStringList { "Juxtopposed", "Unknown artist" }));
        const QVariantList artist = lib.browse("music:artist:Juxtopposed");
        QCOMPARE(artist.at(0).toMap().value("type").toString(), QStringLiteral("album"));   // 2 albums, then 3 songs
        QCOMPARE(artist.size(), 5);
        QCOMPARE(names(lib.browse("music:genres")), (QStringList { "Soundtrack", "Synthwave", "Unknown genre" }));
        QCOMPARE(lib.browse("music:genre:Soundtrack").size(), 2);
        QCOMPARE(lib.browse("music:songs").size(), 4);
        QCOMPARE(lib.browse("music:songs", "name", "highway").size(), 1);
        QCOMPARE(lib.sectionOf("music:album:x\ty"), QStringLiteral("music"));
    }

    void coverArtAndNowPlaying()
    {
        // An MP3 with an embedded front cover.
        const QString cover = m_dir.filePath("cover.png");
        QVERIFY(ffmpeg({ "-f", "lavfi", "-i", "color=c=0xD37918:size=300x300", "-frames:v", "1", cover }));
        const QString plain = m_dir.filePath("plain.mp3");
        QVERIFY(ffmpeg({ "-f", "lavfi", "-i", "sine=frequency=600", "-t", "3", "-c:a", "libmp3lame", plain }));
        const QString withArt = m_dir.filePath("Art/withart.mp3");
        QDir().mkpath(QFileInfo(withArt).absolutePath());
        QVERIFY(ffmpeg({ "-i", plain, "-i", cover, "-map", "0", "-map", "1", "-c", "copy", "-id3v2_version", "3",
                         "-metadata", "title=Covered", "-metadata", "artist=Juxtopposed", "-metadata", "album=Orange",
                         "-metadata:s:v", "comment=Cover (front)", withArt }));

        Library lib;
        setUp(lib, "art");
        lib.addRoot(QUrl::fromLocalFile(QFileInfo(withArt).absolutePath()), "music");
        QTRY_VERIFY_WITH_TIMEOUT(!lib.browse("music").isEmpty() && !lib.browse("music").first().toMap().value("thumb").toString().isEmpty(), 20000);
        QVERIFY(QFileInfo::exists(lib.browse("music").first().toMap().value("thumb").toString()));   // album art from the tag

        VlcPlayer player;
        player.openUrls({ QUrl::fromLocalFile(withArt) });
        QTRY_COMPARE_WITH_TIMEOUT(player.metadata().value("artist").toString(), QStringLiteral("Juxtopposed"), 10000);
        QCOMPARE(player.metadata().value("album").toString(), QStringLiteral("Orange"));
        QCOMPARE(player.metadata().value("title").toString(), QStringLiteral("Covered"));
        QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(player.metadata().value("artworkUrl").toUrl().toLocalFile()), 10000);
        player.stop();
    }

    void watchesFolders()
    {
        const QString folder = m_dir.filePath("Watched");
        QDir().mkpath(folder + "/Season 1");
        QVERIFY(QFile::copy(m_ep2, folder + "/Season 1/e1.mkv"));

        Library lib;
        setUp(lib, "watch");
        lib.setRescanDelay(300);
        QSignalSpy scanned(&lib, &Library::scanFinished);
        lib.addRoot(QUrl::fromLocalFile(folder), "video");
        QTRY_COMPARE_WITH_TIMEOUT(scanned.count(), 1, 10000);
        QVERIFY(lib.watching());

        // New file in a watched folder: picked up without asking.
        QVERIFY(QFile::copy(m_ep2, folder + "/Season 1/e2.mkv"));
        QTRY_COMPARE_WITH_TIMEOUT(scanned.count(), 2, 10000);
        QCOMPARE(scanned.last().at(0).toInt(), 1);
        // Deleted file: removed.
        QVERIFY(QFile::remove(folder + "/Season 1/e1.mkv"));
        QTRY_COMPARE_WITH_TIMEOUT(scanned.count(), 3, 10000);
        QCOMPARE(scanned.last().at(1).toInt(), 1);
        QCOMPARE(names(lib.browse(folder + "/Season 1")), QStringList { "e2.mkv" });
    }

    void networkBrowsing()
    {
        NetworkBrowser net;
        QStringList services;
        for (const QVariant &s : net.services())
            services << s.toMap().value("name").toString();
        QVERIFY2(services.contains("upnp"), qPrintable(services.join(", ")));

        // Browsing goes through libVLC's parser, so a plain folder works like a share.
        const QString share = m_dir.filePath("Share");
        QDir().mkpath(share + "/Inner");
        QVERIFY(QFile::copy(m_ep2, share + "/movie.mkv"));
        QFile txt(share + "/readme.txt");
        QVERIFY(txt.open(QIODevice::WriteOnly));
        txt.close();
        QSignalSpy browsed(&net, &NetworkBrowser::browsed);
        net.browse(QUrl::fromLocalFile(share));
        QTRY_COMPARE_WITH_TIMEOUT(browsed.count(), 1, 15000);
        QCOMPARE(browsed.first().at(2).toString(), QString());
        QStringList entries;
        for (const QVariant &v : browsed.first().at(1).toList())
            entries << v.toMap().value("name").toString() + ":" + v.toMap().value("type").toString();
        entries.sort();
        QCOMPARE(entries, (QStringList { "Inner:folder", "movie.mkv:media" }));   // readme.txt left out

        net.browse(QUrl());
        QCOMPARE(browsed.count(), 2);
        QVERIFY(!browsed.last().at(2).toString().isEmpty());

        net.startDiscovery();
        QVERIFY(net.discovering());
        QTest::qWait(500);
        net.stopDiscovery();
        QVERIFY(!net.discovering());
        QVERIFY(net.servers().isEmpty());
    }

    void bookmarks()
    {
        Library lib;
        setUp(lib, "bookmarks");
        const QUrl film = QUrl::fromLocalFile(m_long);
        const QUrl other = QUrl::fromLocalFile(m_ep2);
        QSignalSpy changed(&lib, &Library::bookmarksChanged);
        const int revision = lib.revision();

        // Ctrl+B: numbered names, listed by time; other items keep their own.
        const int b1 = lib.addBookmark(film, 40000);
        const int b2 = lib.addBookmark(film, 12000);
        QVERIFY(b1 > 0 && b2 > b1);
        lib.addBookmark(other, 500, "Intro ends");
        QCOMPARE(changed.count(), 3);
        QCOMPARE(lib.revision(), revision);                     // the library views don't reload
        QVariantList list = lib.bookmarks(film);
        QCOMPARE(list.size(), 2);
        QCOMPARE(list.at(0).toMap().value("time").toLongLong(), 12000);
        QCOMPARE(list.at(0).toMap().value("name").toString(), QStringLiteral("Bookmark 2"));
        QCOMPARE(list.at(1).toMap().value("name").toString(), QStringLiteral("Bookmark 1"));
        QCOMPARE(lib.bookmarks(other).at(0).toMap().value("name").toString(), QStringLiteral("Intro ends"));

        // Rename (blank names are ignored), remove, and numbering continues past the highest.
        lib.renameBookmark(b2, "The twist");
        lib.renameBookmark(b2, "   ");
        QCOMPARE(lib.bookmarks(film).at(0).toMap().value("name").toString(), QStringLiteral("The twist"));
        lib.removeBookmark(b1);
        QCOMPARE(lib.bookmarks(film).size(), 1);
        lib.addBookmark(film, 50000);
        QCOMPARE(lib.bookmarks(film).at(1).toMap().value("name").toString(), QStringLiteral("Bookmark 1"));
        lib.addBookmark(film, 51000);
        QCOMPARE(lib.bookmarks(film).at(2).toMap().value("name").toString(), QStringLiteral("Bookmark 2"));

        // They survive a restart (schema v3).
        Library reopened;
        setUp(reopened, "bookmarks");
        QCOMPARE(reopened.bookmarks(film).size(), 3);
    }

    void spotifyReconcileAndLikes()
    {
        // A small collection: one tagged song, one untagged (artist and title only in the file name).
        const QString dir = m_dir.filePath("Music3");
        QDir().mkpath(dir);
        QVERIFY(ffmpeg({ "-f", "lavfi", "-i", "sine=frequency=300", "-t", "30", "-c:a", "libmp3lame",
                         "-metadata", "title=Highway", "-metadata", "artist=The Seek Bars", "-metadata", "album=Night Drive",
                         dir + "/01 Highway.mp3" }));
        QVERIFY(ffmpeg({ "-f", "lavfi", "-i", "sine=frequency=350", "-t", "20", "-c:a", "libmp3lame",
                         dir + "/02 - The Seek Bars - Neon Rain.mp3" }));
        QVERIFY(ffmpeg({ "-f", "lavfi", "-i", "sine=frequency=400", "-t", "10", "-c:a", "libmp3lame",
                         "-metadata", "title=Interlude", "-metadata", "artist=Someone Else", dir + "/03 Interlude.mp3" }));
        Library lib;
        setUp(lib, "spotify");
        QVERIFY(lib.addRoot(QUrl::fromLocalFile(dir), "music"));
        QTRY_COMPARE_WITH_TIMEOUT(lib.browse("music:songs").size(), 3, 20000);
        QTRY_VERIFY_WITH_TIMEOUT(names(lib.browse("music:albums")).contains("Night Drive"), 20000);   // tags read

        // An imported playlist: a remastered title, an untagged file's song, and one not in the collection.
        QSignalSpy changed(&lib, &Library::musicChanged);
        lib.saveSpotifyPlaylist({ { "id", "pl1" }, { "name", "Road trip" }, { "owner", "me" } },
                                { QVariantMap { { "id", "t1" }, { "title", "Highway - 2026 Remaster" }, { "artist", "The Seek Bars" },
                                                { "album", "Night Drive" }, { "durationMs", 30100 } },
                                  QVariantMap { { "id", "t2" }, { "title", "Neon Rain (feat. Somebody)" }, { "artist", "The Seek Bars" },
                                                { "durationMs", 20000 } },
                                  QVariantMap { { "id", "t3" }, { "title", "Last Exit" }, { "artist", "The Seek Bars" },
                                                { "durationMs", 200000 } } });
        QTRY_VERIFY_WITH_TIMEOUT(!lib.matching(), 15000);   // matching runs in the background
        QVERIFY(changed.count() >= 1);
        QVariantList tracks = lib.spotifyTracks("pl1");
        QCOMPARE(tracks.size(), 3);
        auto state = [&](int i) { return tracks.at(i).toMap().value("state").toString(); };
        QCOMPARE(state(0), QStringLiteral("found"));
        QVERIFY(tracks.at(0).toMap().value("path").toString().endsWith("01 Highway.mp3"));
        QVERIFY(state(1) == "found" || state(1) == "check");
        QVERIFY(tracks.at(1).toMap().value("path").toString().endsWith("Neon Rain.mp3"));
        QCOMPARE(state(2), QStringLiteral("missing"));
        QVariantMap pl = lib.spotifyPlaylist("pl1");
        QCOMPARE(pl.value("count").toInt(), 3);
        QCOMPARE(pl.value("missing").toInt(), 1);
        QCOMPARE(lib.spotifyPlaylistUrls("pl1").size(), 2);
        QCOMPARE(lib.breadcrumbs("music:spotify:pl1").last().toMap().value("name").toString(), QStringLiteral("Road trip"));

        // Manual decisions: link the missing one to a file, reject a match; both survive a re-import.
        lib.linkSpotifyTrack("pl1", 2, dir + "/03 Interlude.mp3");
        lib.rejectSpotifyMatch("pl1", 1);
        tracks = lib.spotifyTracks("pl1");
        QCOMPARE(state(2), QStringLiteral("linked"));
        QCOMPARE(state(1), QStringLiteral("missing"));
        lib.saveSpotifyPlaylist({ { "id", "pl1" }, { "name", "Road trip (renamed)" } },
                                { QVariantMap { { "id", "t3" }, { "title", "Last Exit" }, { "artist", "The Seek Bars" } },
                                  QVariantMap { { "id", "t2" }, { "title", "Neon Rain (feat. Somebody)" }, { "artist", "The Seek Bars" } },
                                  QVariantMap { { "id", "t1" }, { "title", "Highway - 2026 Remaster" }, { "artist", "The Seek Bars" } } });
        QTRY_VERIFY_WITH_TIMEOUT(!lib.matching(), 15000);   // matching runs in the background
        tracks = lib.spotifyTracks("pl1");
        QCOMPARE(state(0), QStringLiteral("linked"));                    // Last Exit, now first
        QCOMPARE(state(1), QStringLiteral("missing"));                   // still rejected
        QCOMPARE(lib.spotifyPlaylistUrls("pl1").first().fileName(), QStringLiteral("03 Interlude.mp3"));   // Spotify's order
        QCOMPARE(lib.spotifyPlaylists().size(), 1);

        // Liked Songs is listed first; removing a playlist removes its tracks.
        lib.saveSpotifyPlaylist({ { "id", "liked" }, { "name", "Liked Songs" } },
                                { QVariantMap { { "id", "t1" }, { "title", "Highway" }, { "artist", "The Seek Bars" } } });
        QTRY_VERIFY_WITH_TIMEOUT(!lib.matching(), 15000);   // matching runs in the background
        QCOMPARE(lib.spotifyPlaylists().first().toMap().value("id").toString(), QStringLiteral("liked"));
        lib.removeSpotifyPlaylist("pl1");
        QCOMPARE(lib.spotifyPlaylists().size(), 1);
        QCOMPARE(lib.spotifyTracks("pl1").size(), 0);

        // Local liked songs: a ♥ on any song, and their own list.
        const QString highway = dir + "/01 Highway.mp3";
        QVERIFY(!lib.isLiked(highway));
        lib.setLiked(highway, true);
        QVERIFY(lib.isLiked(highway));
        const QVariantList liked = lib.browse("music:liked");
        QCOMPARE(liked.size(), 1);
        QVERIFY(liked.first().toMap().value("liked").toBool());
        QVERIFY(!lib.browse("music:songs").at(1).toMap().value("liked").toBool() || lib.browse("music:songs").size() == 3);
        lib.setLiked(highway, false);
        QCOMPARE(lib.browse("music:liked").size(), 0);
    }

    void playlistCovers()
    {
        Library lib;
        setUp(lib, "covers");
        lib.saveSpotifyPlaylist({ { "id", "pl" }, { "name", "Mix" }, { "image", "https://example.invalid/spotify-cover.jpg" } },
                                { QVariantMap { { "id", "t1" }, { "title", "A" }, { "artist", "B" }, { "album", "Al" },
                                                { "image", "https://example.invalid/album.jpg" } } });
        QTRY_VERIFY_WITH_TIMEOUT(!lib.matching(), 15000);
        QImage pic(40, 40, QImage::Format_RGB32);
        pic.fill(Qt::red);
        const QString chosen = m_dir.filePath("my-cover.png");
        QVERIFY(pic.save(chosen));

        // The VLCx cover is yours; Spotify's stays as it was.
        lib.setSpotifyPlaylistCover("pl", chosen);
        QVariantMap p = lib.spotifyPlaylist("pl");
        const QString first = p.value("customImage").toString();
        QVERIFY(first.startsWith("file:"));
        QVERIFY(QFileInfo::exists(QUrl(first).toLocalFile()));
        QCOMPARE(p.value("image").toString(), first);                                  // shown: yours
        QCOMPARE(p.value("spotifyImage").toString(), QStringLiteral("https://example.invalid/spotify-cover.jpg"));
        // A sync changes Spotify's cover and leaves yours alone.
        lib.saveSpotifyPlaylist({ { "id", "pl" }, { "name", "Mix" }, { "image", "https://example.invalid/new-spotify-cover.jpg" } }, {});
        QTRY_VERIFY_WITH_TIMEOUT(!lib.matching(), 15000);
        p = lib.spotifyPlaylist("pl");
        QCOMPARE(p.value("customImage").toString(), first);
        QCOMPARE(p.value("spotifyImage").toString(), QStringLiteral("https://example.invalid/new-spotify-cover.jpg"));
        // Choosing again: a new file, the old one removed; re-choosing the current cover file works too.
        lib.setSpotifyPlaylistCover("pl", QUrl(first).toLocalFile());
        const QString second = lib.spotifyPlaylist("pl").value("customImage").toString();
        QVERIFY(second != first);
        QVERIFY(QFileInfo::exists(QUrl(second).toLocalFile()));
        QVERIFY(!QFileInfo::exists(QUrl(first).toLocalFile()));
        // A song's album art (a web address) is kept as it is.
        lib.setSpotifyPlaylistCover("pl", "https://example.invalid/album.jpg");
        QCOMPARE(lib.spotifyPlaylist("pl").value("image").toString(), QStringLiteral("https://example.invalid/album.jpg"));
        QVERIFY(!QFileInfo::exists(QUrl(second).toLocalFile()));
        // Back to Spotify's.
        lib.setSpotifyPlaylistCover("pl", "");
        p = lib.spotifyPlaylist("pl");
        QVERIFY(p.value("customImage").toString().isEmpty());
        QCOMPARE(p.value("image").toString(), p.value("spotifyImage").toString());
        // Your own playlists: just the VLCx cover.
        const int own = lib.createPlaylist("Mine");
        lib.setPlaylistCover(own, chosen);
        QVERIFY(lib.playlists().first().toMap().value("image").toString().startsWith("file:"));
        lib.setPlaylistCover(own, "");
        QVERIFY(lib.playlists().first().toMap().value("image").toString().isEmpty());
    }

    void spotifyAccountFlow()
    {
        // The whole flow against tools/fake-spotify.py: consent (answered at once), PKCE token
        // exchange, profile, paged playlists and Liked Songs, import into the library.
        QProcess fake;
        fake.start(QStringLiteral("python3"), { QStringLiteral(VLCX_SOURCE_DIR "/tools/fake-spotify.py"), QStringLiteral("0") });
        QVERIFY(fake.waitForReadyRead(10000));
        const QByteArray ready = fake.readLine().trimmed();
        QVERIFY(ready.startsWith("ready "));
        const QString base = QStringLiteral("http://127.0.0.1:") + QString::fromLatin1(ready.mid(6));
        qputenv("VLCX_SPOTIFY_AUTOLOGIN", "1");

        Library lib;
        setUp(lib, "spotify-account");
        SpotifyAccount account;
        account.setEndpoints(base, base + "/v1");
        account.setTokenFile(m_dir.filePath("spotify.json"));
        account.setLibrary(&lib);
        QCOMPARE(account.state(), QStringLiteral("disconnected"));
        account.connectAccount();
        QVERIFY(!account.error().isEmpty());                 // no Client ID yet
        account.setClientId("  test-client ");
        QCOMPARE(account.clientId(), QStringLiteral("test-client"));
        account.connectAccount();
        QTRY_COMPARE_WITH_TIMEOUT(account.state(), QStringLiteral("connected"), 10000);
        QCOMPARE(account.userName(), QStringLiteral("Demo Listener"));
        QTRY_COMPARE_WITH_TIMEOUT(account.playlists().size(), 4, 10000);   // Liked Songs + three (paged one by one)
        QCOMPARE(account.playlists().first().toMap().value("id").toString(), QStringLiteral("liked"));
        QTRY_COMPARE_WITH_TIMEOUT(account.playlists().first().toMap().value("count").toInt(), 5, 5000);   // after one 429
        auto playlist = [&](const QString &id) {
            for (const QVariant &v : account.playlists())
                if (v.toMap().value("id").toString() == id)
                    return v.toMap();
            return QVariantMap();
        };
        QCOMPARE(playlist("roadtrip").value("count").toInt(), 8);            // "items.total" (2026 shape)
        QVERIFY(playlist("roadtrip").value("readable").toBool());
        QVERIFY(!playlist("editorial").value("readable").toBool());          // followed, not owned
        QCOMPARE(playlist("editorial").value("count").toInt(), -1);          // Spotify gives no count
        QVERIFY(!playlist("editorial").value("why").toString().isEmpty());

        // The refresh token is kept, readable only by you; a new session is signed in from it.
        const QFileInfo token(m_dir.filePath("spotify.json"));
        QVERIFY(token.exists());
        QCOMPARE(token.permissions() & (QFileDevice::ReadGroup | QFileDevice::ReadOther), QFileDevice::Permissions());
        SpotifyAccount again;
        again.setTokenFile(token.filePath());
        QCOMPARE(again.state(), QStringLiteral("connected"));

        // Import Liked Songs (paged two at a time), a playlist (2026 "item" entries, with an episode, a
        // Spotify local file and a removed song; its first page answers 401 once), and a followed playlist
        // Spotify refuses: that one is reported, the others still come in.
        QSignalSpy finished(&account, &SpotifyAccount::importFinished);
        account.importPlaylists({ "liked", "editorial", "roadtrip" });
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 15000);
        QTRY_VERIFY_WITH_TIMEOUT(!lib.matching(), 15000);
        QCOMPARE(finished.first().at(0).toInt(), 2);
        QCOMPARE(finished.first().at(1).toInt(), 11);
        QCOMPARE(account.importProblems().size(), 1);
        QCOMPARE(account.importProblems().first().toMap().value("id").toString(), QStringLiteral("editorial"));
        QVERIFY(account.importProblems().first().toMap().value("reason").toString().contains("403"));
        QCOMPARE(lib.spotifyPlaylists().size(), 2);
        QCOMPARE(lib.spotifyTracks("liked").size(), 5);
        const QVariantList road = lib.spotifyTracks("roadtrip");
        QCOMPARE(road.size(), 6);                                           // the episode and the removed song left out
        QCOMPARE(road.at(1).toMap().value("artist").toString(), QStringLiteral("The Seek Bars, The Cones"));
        QCOMPARE(road.at(4).toMap().value("title").toString(), QStringLiteral("Garage Demo"));
        QCOMPARE(road.at(4).toMap().value("id").toString(), QString());   // a Spotify local file: no id
        QCOMPARE(lib.spotifyPlaylist("roadtrip").value("name").toString(), QStringLiteral("Road Trip"));

        // An account that isn't on the app's user list: told exactly what to do, and not left half signed in.
        QProcess unregistered;
        unregistered.start(QStringLiteral("python3"), { QStringLiteral(VLCX_SOURCE_DIR "/tools/fake-spotify.py"), QStringLiteral("0"),
                                                        QStringLiteral("--unregistered") });
        QVERIFY(unregistered.waitForReadyRead(10000));
        const QString base2 = QStringLiteral("http://127.0.0.1:") + QString::fromLatin1(unregistered.readLine().trimmed().mid(6));
        SpotifyAccount stranger;
        stranger.setEndpoints(base2, base2 + "/v1");
        stranger.setTokenFile(m_dir.filePath("spotify-stranger.json"));
        stranger.setClientId("test-client");
        stranger.connectAccount();
        QTRY_VERIFY_WITH_TIMEOUT(stranger.error().contains("User Management"), 10000);
        QCOMPARE(stranger.state(), QStringLiteral("disconnected"));
        QVERIFY(!QFileInfo::exists(m_dir.filePath("spotify-stranger.json")));
        unregistered.kill();
        unregistered.waitForFinished();

        // Disconnect forgets the account, keeps the imports.
        account.disconnectAccount();
        QVERIFY(!token.exists() || !QFileInfo::exists(token.filePath()));
        QCOMPARE(account.state(), QStringLiteral("disconnected"));
        QCOMPARE(lib.spotifyPlaylists().size(), 2);
        fake.kill();
        fake.waitForFinished();
    }

    void settingsSwitches()
    {
        VlcPlayer player;
        Library lib;
        setUp(lib, "switches");
        lib.setPlayer(&player);

        // History off: playing records nothing.
        lib.setHistoryEnabled(false);
        player.openUrls({ QUrl::fromLocalFile(m_ep2) });
        QTRY_VERIFY_WITH_TIMEOUT(player.playing(), 10000);
        player.openUrls({ QUrl::fromLocalFile(m_ep10) });
        QTest::qWait(300);
        QVERIFY(lib.history().isEmpty());
        lib.setHistoryEnabled(true);
        player.openUrls({ QUrl::fromLocalFile(m_ep2) });
        QCOMPARE(lib.history().size(), 1);
        player.stop();

        // Thumbnails off: none are made; back on, and cleared.
        lib.addRoot(QUrl::fromLocalFile(m_shows), "video");
        QTRY_VERIFY_WITH_TIMEOUT(!lib.scanning(), 10000);
        lib.setThumbnailsEnabled(false);
        QSignalSpy ready(&lib, &Library::thumbnailReady);
        QCOMPARE(lib.thumbnail(m_ep10), QString());
        QTest::qWait(2000);
        QCOMPARE(ready.count(), 0);
        lib.setThumbnailsEnabled(true);
        lib.thumbnail(m_ep10);
        QTRY_COMPARE_WITH_TIMEOUT(ready.count(), 1, 15000);
        QCOMPARE(lib.clearThumbnails(), 1);
        QCOMPARE(lib.thumbnail(m_ep10), QString());               // made again when asked

        // Watching off and on.
        QVERIFY(lib.watching());
        lib.setWatchEnabled(false);
        QVERIFY(!lib.watching());
        lib.setWatchEnabled(true);
        QVERIFY(lib.watching());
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
