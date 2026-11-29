// Integration test: drives the real libVLC through VlcPlayer with a generated multi-track file.
// Needs ffmpeg to build the fixture; skipped when it is not installed.

#include "engine/MediaConverter.h"
#include "engine/VlcPlayer.h"
#include "engine/Waveform.h"
#include "library/SeekPreview.h"

#include <QImage>
#include <QStandardPaths>

#include <QDir>
#include <QFile>
#include <QSettings>
#include <QProcess>
#include <QStandardPaths>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QtTest>

namespace {

QList<int> ids(const QVariantList &tracks)
{
    QList<int> out;
    for (const QVariant &t : tracks)
        out.append(t.toMap().value(QStringLiteral("id")).toInt());
    return out;
}

void writeSrt(const QString &path, const QString &text)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
    f.write(QStringLiteral("1\n00:00:00,000 --> 00:00:30,000\n%1\n").arg(text).toUtf8());
}

} // namespace

class TestVlcPlayer : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    QString m_media;
    QString m_short;   // ~1.5 s clip for end-of-media behaviour
    QString m_ffmpeg;

    bool ffmpeg(const QStringList &args)
    {
        QProcess p;
        p.start(m_ffmpeg, QStringList { "-loglevel", "error", "-y" } + args);
        return p.waitForFinished(60000) && p.exitCode() == 0;
    }

    // Returns "codec_type:codec_name" for each stream, via ffprobe.
    QStringList probe(const QString &file)
    {
        QProcess p;
        p.start(QStandardPaths::findExecutable("ffprobe"),
                { "-v", "error", "-show_entries", "stream=codec_type,codec_name", "-of", "csv=p=0", file });
        p.waitForFinished(30000);
        QStringList out;
        for (const QString &line : QString::fromUtf8(p.readAllStandardOutput()).split('\n', Qt::SkipEmptyParts)) {
            const QStringList f = line.trimmed().split(',');
            if (f.size() == 2)
                out.append(f.at(0) + ':' + f.at(1));
        }
        return out;
    }

private slots:
    void initTestCase()
    {
        // No windows or sound during tests; caches (previews, waveforms) away from the user's.
        qputenv("VLCX_VLC_ARGS", "--vout=dummy --aout=dummy");
        QStandardPaths::setTestModeEnabled(true);
        QDir(SeekPreview::cacheRoot()).removeRecursively();
        QDir(Waveform::cacheRoot()).removeRecursively();

        // Keep recent-media history away from the user's real settings.
        QCoreApplication::setOrganizationName(QStringLiteral("VLCx-tests"));
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_dir.path());

        m_ffmpeg = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
        if (m_ffmpeg.isEmpty())
            QSKIP("ffmpeg not found; cannot build the multi-track fixture");
        QVERIFY(m_dir.isValid());

        m_short = m_dir.filePath(QStringLiteral("short.mkv"));
        QVERIFY(ffmpeg({ "-f", "lavfi", "-i", "testsrc2=size=320x240:rate=25", "-f", "lavfi", "-i", "sine=frequency=330",
                         "-t", "1.5", "-c:v", "libx264", "-preset", "ultrafast", "-pix_fmt", "yuv420p", "-c:a", "aac", m_short }));

        writeSrt(m_dir.filePath(QStringLiteral("en.srt")), QStringLiteral("Hello"));
        writeSrt(m_dir.filePath(QStringLiteral("es.srt")), QStringLiteral("Hola"));
        writeSrt(m_dir.filePath(QStringLiteral("extra.srt")), QStringLiteral("Bonjour"));
        m_media = m_dir.filePath(QStringLiteral("multi.mkv"));

        QProcess p;
        p.setProgram(m_ffmpeg);
        p.setArguments({
            "-loglevel", "error", "-y",
            "-f", "lavfi", "-i", "testsrc2=size=320x240:rate=25",
            "-f", "lavfi", "-i", "sine=frequency=440",
            "-f", "lavfi", "-i", "sine=frequency=880",
            "-i", m_dir.filePath("en.srt"),
            "-i", m_dir.filePath("es.srt"),
            "-t", "30",
            "-map", "0:v", "-map", "1:a", "-map", "2:a", "-map", "3", "-map", "4",
            "-c:v", "libx264", "-preset", "ultrafast", "-c:a", "aac", "-c:s", "srt",
            "-metadata:s:a:0", "language=eng", "-metadata:s:a:1", "language=fre",
            "-metadata:s:s:0", "language=eng", "-metadata:s:s:1", "language=spa",
            m_media,
        });
        p.start();
        QVERIFY(p.waitForFinished(60000));
        QCOMPARE(p.exitCode(), 0);
    }

    void tracks()
    {
        VlcPlayer player;
        QVERIFY(player.ready());
        player.openUrls({ QUrl::fromLocalFile(m_media) });
        QTRY_VERIFY_WITH_TIMEOUT(player.playing(), 10000);

        // libVLC lists "Off" (-1) plus every track.
        QTRY_COMPARE_WITH_TIMEOUT(player.audioTracks().size(), 3, 10000);
        QTRY_COMPARE_WITH_TIMEOUT(player.subtitleTracks().size(), 3, 10000);
        QTRY_COMPARE_WITH_TIMEOUT(player.videoTracks().size(), 2, 10000);
        QCOMPARE(ids(player.subtitleTracks()).first(), -1);
        QCOMPARE(player.trackName(player.subtitleTracks(), -1), QStringLiteral("Off"));

        // Audio: one track is playing; B cycles between real tracks and never to "Off".
        const QList<int> audioIds = ids(player.audioTracks());
        QVERIFY(player.audioTrack() >= 0);
        const int firstAudio = player.audioTrack();
        const QString otherName = player.cycleAudioTrack();
        QVERIFY(!otherName.isEmpty());
        QVERIFY(player.audioTrack() >= 0);
        QVERIFY(player.audioTrack() != firstAudio);
        player.cycleAudioTrack();
        QCOMPARE(player.audioTrack(), firstAudio);
        QVERIFY(audioIds.contains(player.audioTrack()));

        // Subtitles: select each embedded track explicitly, then V cycles through to "Off".
        const QList<int> subIds = ids(player.subtitleTracks());
        player.setSubtitleTrack(subIds.at(1));
        QCOMPARE(player.subtitleTrack(), subIds.at(1));
        player.setSubtitleTrack(subIds.at(2));
        QCOMPARE(player.subtitleTrack(), subIds.at(2));
        QCOMPARE(player.cycleSubtitleTrack(), QStringLiteral("Off"));
        QCOMPARE(player.subtitleTrack(), -1);

        // External subtitle file: added as a fourth subtitle entry and selected.
        QVERIFY(player.addSubtitleFile(QUrl::fromLocalFile(m_dir.filePath("extra.srt"))));
        QTRY_COMPARE_WITH_TIMEOUT(player.subtitleTracks().size(), 4, 10000);
        QTRY_VERIFY_WITH_TIMEOUT(player.subtitleTrack() >= 0 && !subIds.contains(player.subtitleTrack()), 10000);

        // Synchronisation, in ms.
        player.setSubtitleDelay(250);
        QCOMPARE(player.subtitleDelay(), 250);
        player.setAudioDelay(-100);
        QCOMPARE(player.audioDelay(), -100);

        // A new item resets delays and track lists.
        player.openUrls({ QUrl::fromLocalFile(m_media) });
        QCOMPARE(player.subtitleDelay(), 0);
        QCOMPARE(player.audioDelay(), 0);
        QTRY_COMPARE_WITH_TIMEOUT(player.subtitleTracks().size(), 3, 10000);
    }

    void speedSteps()
    {
        VlcPlayer player;
        QCOMPARE(player.rate(), 1.0);
        QCOMPARE(player.faster(), 1.25);
        QCOMPARE(player.slower(), 1.0);
        QCOMPARE(player.slower(), 0.8);
        player.setRate(9.0);                 // clamped
        QCOMPARE(player.rate(), 4.0);
        QCOMPARE(player.faster(), 4.0);      // already at the top
    }

    void loopAndShuffle()
    {
        VlcPlayer player;
        player.openUrls({ QUrl::fromLocalFile(m_short) });
        QVERIFY(!player.canNext());
        player.setShuffle(true);
        QVERIFY(!player.canNext());          // nothing else to shuffle to

        // Loop one: the item restarts by itself after it ends.
        player.setLoopMode(QStringLiteral("one"));
        QSignalSpy ended(&player, &VlcPlayer::endReached);
        QTRY_VERIFY_WITH_TIMEOUT(ended.count() >= 1, 15000);
        QTRY_VERIFY_WITH_TIMEOUT(player.playing(), 5000);
        QCOMPARE(player.queueIndex(), 0);

        // Loop all: after the last item comes the first.
        player.setShuffle(false);
        player.setLoopMode(QStringLiteral("all"));
        player.openUrls({ QUrl::fromLocalFile(m_short), QUrl::fromLocalFile(m_short) });
        QVERIFY(player.canPrevious());
        player.playIndex(1);
        QVERIFY(player.canNext());
        QTRY_COMPARE_WITH_TIMEOUT(player.queueIndex(), 0, 15000);
        QCOMPARE(player.cycleLoopMode(), QStringLiteral("album"));   // L: playlist → album → song → off
        QCOMPARE(player.cycleLoopMode(), QStringLiteral("one"));
        QCOMPARE(player.cycleLoopMode(), QStringLiteral("off"));
        player.stop();
    }

    void openFolderNaturalOrder()
    {
        const QString folder = m_dir.filePath(QStringLiteral("Show/S01"));
        QVERIFY(QDir().mkpath(folder));
        for (const char *name : { "Episode 10.mkv", "Episode 2.mkv", "notes.txt", "cover.jpg" })
            QVERIFY(QFile::copy(m_short, QDir(folder).filePath(QString::fromLatin1(name))));

        VlcPlayer player;
        QCOMPARE(player.openFolder(QUrl::fromLocalFile(m_dir.filePath(QStringLiteral("Show")))), 2);
        QCOMPARE(player.queueCount(), 2);
        QCOMPARE(player.title(), QStringLiteral("Episode 2.mkv"));
        QCOMPARE(player.folderName(), QStringLiteral("S01"));
        player.stop();
    }

    void playlistExpandsWithTitles()
    {
        const QString m3u = m_dir.filePath(QStringLiteral("channels.m3u"));
        QFile f(m3u);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
        f.write(QStringLiteral("#EXTM3U\n#EXTINF:-1,First channel\n%1\n#EXTINF:-1,Second channel\n%1\n")
                    .arg(QUrl::fromLocalFile(m_short).toString()).toUtf8());
        f.close();

        VlcPlayer player;
        player.openUrls({ QUrl::fromLocalFile(m3u) });
        QTRY_COMPARE_WITH_TIMEOUT(player.queueCount(), 2, 15000);
        QCOMPARE(player.title(), QStringLiteral("First channel"));
        QTRY_VERIFY_WITH_TIMEOUT(player.playing(), 10000);
        player.stop();
    }

    void recentMedia()
    {
        VlcPlayer player;
        player.clearRecent();
        QVERIFY(player.recentMedia().isEmpty());
        player.openUrls({ QUrl::fromLocalFile(m_short) });
        player.openUrls({ QUrl::fromLocalFile(m_media) });
        player.openUrls({ QUrl::fromLocalFile(m_short) });   // moves to the top, no duplicate
        const QVariantList recent = player.recentMedia();
        QCOMPARE(recent.size(), 2);
        QCOMPARE(recent.first().toMap().value("name").toString(), QStringLiteral("short.mkv"));
        player.stop();
        VlcPlayer reloaded;                                    // persisted
        QCOMPARE(reloaded.recentMedia().size(), 2);
        reloaded.clearRecent();
        QVERIFY(reloaded.recentMedia().isEmpty());
    }

    void convert_data()
    {
        QTest::addColumn<QString>("profile");
        QTest::addColumn<QStringList>("expected");
        QTest::newRow("mp4") << "mp4-h264" << QStringList { "h264:video", "aac:audio" };
        QTest::newRow("mp3") << "mp3" << QStringList { "mp3:audio" };
    }

    void convert()
    {
        QFETCH(QString, profile);
        QFETCH(QStringList, expected);
        if (QStandardPaths::findExecutable("ffprobe").isEmpty())
            QSKIP("ffprobe not found");

        MediaConverter converter;
        const QString out = m_dir.filePath("out with spaces." + converter.extensionFor(profile));
        QSignalSpy finished(&converter, &MediaConverter::finished);
        QVERIFY(converter.startConvert(QUrl::fromLocalFile(m_short), profile, QUrl::fromLocalFile(out)));
        QVERIFY(converter.running());
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 30000);
        QCOMPARE(finished.first().first().toBool(), true);
        QVERIFY(!converter.running());
        QCOMPARE(converter.progress(), 1.0);
        QStringList streams = probe(out);   // stream order inside the container may vary
        streams.sort();
        expected.sort();
        QCOMPARE(streams, expected);
    }

    void streamServesHttp()
    {
        MediaConverter converter;
        const int port = 18000 + int(QCoreApplication::applicationPid() % 1000);
        QVERIFY(converter.startStream(QUrl::fromLocalFile(m_media), port, false, "localhost"));
        QCOMPARE(converter.output(), QStringLiteral("http://localhost:%1/stream").arg(port));

        // Read the first bytes of the stream like a client would.
        QByteArray received;
        QTRY_VERIFY_WITH_TIMEOUT([&] {
            QTcpSocket socket;
            socket.connectToHost("127.0.0.1", quint16(port));
            if (!socket.waitForConnected(500))
                return false;
            socket.write("GET /stream HTTP/1.0\r\n\r\n");
            while (received.size() < 2048 && socket.waitForReadyRead(2000))
                received += socket.readAll();
            return received.size() >= 2048;
        }(), 15000);
        QVERIFY(received.startsWith("HTTP/1.0 200") || received.startsWith("HTTP/1.1 200"));
        QVERIFY(received.contains('G'));   // MPEG-TS sync bytes (0x47) follow the headers
        converter.stop();
        QVERIFY(!converter.running());
    }

    void convertRejectsBadInput()
    {
        MediaConverter converter;
        QVERIFY(!converter.startConvert(QUrl::fromLocalFile(m_short), "nope", QUrl::fromLocalFile(m_dir.filePath("x.mp4"))));
        QVERIFY(!converter.startConvert(QUrl::fromLocalFile(m_short), "mp3", QUrl::fromLocalFile(m_short)));
        QVERIFY(!converter.errorString().isEmpty());
        QVERIFY(!converter.startStream(QUrl::fromLocalFile(m_short), 80, true, "localhost"));
    }

    void preferredLanguages()
    {
        VlcPlayer player;
        player.setPreferredAudioLanguage("fre");
        player.setPreferredSubtitleLanguage("Spanish");   // a name works as well as a code
        player.openUrls({ QUrl::fromLocalFile(m_media) });
        QTRY_VERIFY_WITH_TIMEOUT(player.trackName(player.audioTracks(), player.audioTrack()).contains("French"), 10000);
        QTRY_VERIFY_WITH_TIMEOUT(player.trackName(player.subtitleTracks(), player.subtitleTrack()).contains("Spanish"), 10000);

        // Applied once per item: the viewer's own choice is not overridden afterwards.
        const int english = player.subtitleTracks().at(1).toMap().value("id").toInt();
        player.setSubtitleTrack(english);
        QTest::qWait(500);
        QCOMPARE(player.subtitleTrack(), english);

        player.setPreferredSubtitleLanguage("none");
        player.openUrls({ QUrl::fromLocalFile(m_media) });
        QTRY_COMPARE_WITH_TIMEOUT(player.subtitleTracks().size(), 3, 10000);
        QTRY_COMPARE_WITH_TIMEOUT(player.subtitleTrack(), -1, 5000);
        player.stop();
    }

    void abLoop()
    {
        VlcPlayer player;
        player.openUrls({ QUrl::fromLocalFile(m_media) });
        QTRY_VERIFY_WITH_TIMEOUT(player.time() > 500, 10000);
        QCOMPARE(player.toggleAbLoop(), QStringLiteral("a"));
        const qint64 a = player.loopA();
        QTRY_VERIFY_WITH_TIMEOUT(player.time() > a + 800, 10000);
        QCOMPARE(player.toggleAbLoop(), QStringLiteral("ab"));
        const qint64 b = player.loopB();
        QVERIFY(b > a);
        QElapsedTimer watch;
        watch.start();
        while (watch.elapsed() < 3000) {      // keeps looping inside [A, B]
            QTest::qWait(100);
            QVERIFY2(player.time() < b + 700, qPrintable(QString::number(player.time())));
        }
        QCOMPARE(player.toggleAbLoop(), QString());
        QCOMPARE(player.loopA(), -1);
        player.stop();
    }

    void sleepTimer()
    {
        VlcPlayer player;
        player.openUrls({ QUrl::fromLocalFile(m_media) });
        QTRY_VERIFY_WITH_TIMEOUT(player.playing(), 10000);
        QSignalSpy fired(&player, &VlcPlayer::sleepTimerFired);
        player.setSleepTimerSeconds(1);
        QCOMPARE(player.sleepRemaining(), 1);
        QTRY_COMPARE_WITH_TIMEOUT(fired.count(), 1, 5000);
        QTRY_VERIFY_WITH_TIMEOUT(!player.playing(), 3000);
        QCOMPARE(player.sleepRemaining(), 0);

        // "At the end of this item": stops instead of moving on, even with loop all.
        player.setLoopMode("all");
        player.openUrls({ QUrl::fromLocalFile(m_short), QUrl::fromLocalFile(m_short) });
        player.setSleepTimer(-1);
        QCOMPARE(player.sleepRemaining(), -1);
        QTRY_COMPARE_WITH_TIMEOUT(fired.count(), 2, 15000);
        QTest::qWait(500);
        QCOMPARE(player.queueIndex(), 0);
        QVERIFY(!player.playing());
    }

    void equalizerAdjustDeinterlace()
    {
        VlcPlayer player;
        const QVariantList presets = player.equalizerPresets();
        QVERIFY(presets.size() >= 10);
        QCOMPARE(player.equalizerFrequencies().size(), player.equalizerBands().size());

        player.openUrls({ QUrl::fromLocalFile(m_media) });
        QTRY_VERIFY_WITH_TIMEOUT(player.playing(), 10000);
        player.setEqualizerPreset(1);
        QVERIFY(player.equalizerEnabled());
        QCOMPARE(player.equalizerBands(), presets.at(1).toMap().value("bands").toList());
        player.setEqualizerBand(3, 6.0);
        QCOMPARE(player.equalizerPreset(), -1);
        QCOMPARE(player.equalizerBands().at(3).toDouble(), 6.0);
        player.setEqualizerBand(3, 99);                    // clamped
        QCOMPARE(player.equalizerBands().at(3).toDouble(), 20.0);
        player.setEqualizerEnabled(false);

        player.setAdjust("brightness", 1.4);
        QVERIFY(player.adjust().value("enabled").toBool());
        player.setAdjust("saturation", 9);
        QCOMPARE(player.adjust().value("saturation").toDouble(), 3.0);
        player.resetAdjust();
        QVERIFY(!player.adjust().value("enabled").toBool());

        player.setDeinterlace("yadif");
        QCOMPARE(player.deinterlace(), QStringLiteral("yadif"));
        player.setDeinterlace("nonsense");
        QCOMPARE(player.deinterlace(), QString());
        player.stop();
    }

    void mediaInformation()
    {
        VlcPlayer player;
        player.openUrls({ QUrl::fromLocalFile(m_media) });
        QTRY_VERIFY_WITH_TIMEOUT(player.audioTracks().size() == 3, 10000);
        QStringList lines;
        for (const QVariant &e : player.mediaInfo()) {
            const QVariantMap m = e.toMap();
            lines << m.value("section").toString() + "|" + m.value("label").toString() + "|" + m.value("value").toString();
        }
        const QString all = lines.join('\n');
        QVERIFY2(all.contains("Video 1|Resolution|320 × 240"), qPrintable(all));
        QVERIFY2(all.contains("(h264)"), qPrintable(all));
        QVERIFY2(all.contains("Audio 2|Language|fre"), qPrintable(all));
        QVERIFY2(all.contains("Subtitles 2|Language|spa"), qPrintable(all));
        player.stop();
    }

    void subtitleStyleRestartsEngineAndKeepsState()
    {
        VlcPlayer player;
        player.openUrls({ QUrl::fromLocalFile(m_media) });
        QTRY_COMPARE_WITH_TIMEOUT(player.subtitleTracks().size(), 3, 10000);
        const int spanish = player.subtitleTracks().at(2).toMap().value("id").toInt();
        player.setSubtitleTrack(spanish);
        player.setSubtitleDelay(300);
        player.setEqualizerPreset(2);
        QTRY_VERIFY_WITH_TIMEOUT(player.time() > 1500, 10000);
        const qint64 before = player.time();
        const int audio = player.audioTrack();

        QSignalSpy restarted(&player, &VlcPlayer::engineRestarted);
        player.setSubtitleStyle({ { "size", "large" }, { "color", "#FFFF00" }, { "outline", "thick" } });
        QCOMPARE(restarted.count(), 1);
        QTRY_VERIFY_WITH_TIMEOUT(player.playing(), 10000);
        QTRY_VERIFY_WITH_TIMEOUT(player.time() >= before - 300, 10000);       // resumed, not restarted
        QTRY_COMPARE_WITH_TIMEOUT(player.subtitleTrack(), spanish, 10000);
        QCOMPARE(player.audioTrack(), audio);
        QCOMPARE(player.subtitleDelay(), 300);
        QCOMPARE(player.equalizerPreset(), 2);

        player.setSubtitleStyle(player.subtitleStyle());                     // unchanged: no restart
        QCOMPARE(restarted.count(), 1);
        player.stop();
    }

    void settingsRoundTrip()
    {
        VlcPlayer a;
        a.openUrls({ QUrl::fromLocalFile(m_short) });
        a.setRate(1.5);
        a.setSubtitleDelay(-200);
        a.setPreferredAudioLanguage("eng");
        a.setEqualizerPreset(3);
        a.setAdjust("contrast", 1.3);
        a.setDeinterlace("blend");
        const QVariantMap captured = a.captureSettings();
        a.stop();

        VlcPlayer b;
        b.openUrls({ QUrl::fromLocalFile(m_short) });
        b.applySettings(captured);
        QCOMPARE(b.captureSettings(), captured);
        b.stop();
    }

    void shuffleAndRepeat()
    {
        QDir dir(m_dir.filePath("Six"));
        QVERIFY(dir.mkpath("."));
        QList<QUrl> urls;
        for (int i = 0; i < 6; ++i) {
            const QString f = dir.filePath(QStringLiteral("s%1.mkv").arg(i));
            QFile::remove(f);
            QVERIFY(QFile::copy(m_short, f));
            urls.append(QUrl::fromLocalFile(f));
        }
        VlcPlayer player;
        player.setAutoAdvance(false);

        // Shuffle: every item once before any repeats; Previous walks back the same way.
        player.playList(urls, 0);
        player.setShuffle(true);
        QList<int> seen { player.queueIndex() };
        for (int i = 0; i < 5; ++i) {
            QVERIFY(player.canNext());
            player.next();
            seen.append(player.queueIndex());
        }
        QCOMPARE(QSet<int>(seen.cbegin(), seen.cend()).size(), 6);
        QVERIFY(!player.canNext());                          // repeat off: the end
        for (int i = 4; i >= 0; --i) {
            QVERIFY(player.canPrevious());
            player.previous();
            QCOMPARE(player.queueIndex(), seen.at(i));
        }
        // Repeat playlist: at the end a fresh order starts, never with the song that just played.
        player.setLoopMode("all");
        for (int i = 0; i < 5; ++i) player.next();
        const int last = player.queueIndex();
        QVERIFY(player.canNext());
        player.next();
        QVERIFY(player.queueIndex() != last);

        // Repeat album: back to the album's first song in the queue; Previous at its start wraps to its end.
        player.setShuffle(false);
        player.setQueueAlbums({ "A", "A", "A", "B", "B", "B" });
        player.setLoopMode("album");
        player.playIndex(2);
        player.next();
        QCOMPARE(player.queueIndex(), 0);
        player.playIndex(5);
        player.next();
        QCOMPARE(player.queueIndex(), 3);
        player.previous();
        QCOMPARE(player.queueIndex(), 5);
        player.playIndex(1);
        player.next();
        QCOMPARE(player.queueIndex(), 2);                    // inside the album: just the next song

        // L: off → playlist → album → song → off
        player.setLoopMode("off");
        QCOMPARE(player.cycleLoopMode(), QStringLiteral("all"));
        QCOMPARE(player.cycleLoopMode(), QStringLiteral("album"));
        QCOMPARE(player.cycleLoopMode(), QStringLiteral("one"));
        QCOMPARE(player.cycleLoopMode(), QStringLiteral("off"));
        player.stop();
    }

    void folderQueue()
    {
        // A folder with episodes, a song, a text file, and a subfolder that must be left alone.
        QDir dir(m_dir.filePath("Show"));
        QVERIFY(dir.mkpath("Extras"));
        for (const char *name : { "Ep 1.mkv", "Ep 2.mkv", "Ep 10.mkv", "theme.mp3", "notes.txt", "Extras/Ep 3.mkv" }) {
            QFile f(dir.filePath(name));
            QVERIFY(f.open(QIODevice::WriteOnly));
        }
        auto names = [](const QList<QUrl> &urls) {
            QStringList out;
            for (const QUrl &u : urls)
                out << u.fileName();
            return out;
        };
        int index = -1;
        const QUrl ep2 = QUrl::fromLocalFile(dir.filePath("Ep 2.mkv"));
        QCOMPARE(names(VlcPlayer::folderSiblings(ep2, "sameKind", &index)), (QStringList { "Ep 1.mkv", "Ep 2.mkv", "Ep 10.mkv" }));
        QCOMPARE(index, 1);
        QCOMPARE(names(VlcPlayer::folderSiblings(ep2, "all", &index)), (QStringList { "Ep 1.mkv", "Ep 2.mkv", "Ep 10.mkv", "theme.mp3" }));
        QCOMPARE(names(VlcPlayer::folderSiblings(ep2, "off", &index)), QStringList { "Ep 2.mkv" });
        QCOMPARE(names(VlcPlayer::folderSiblings(QUrl::fromLocalFile(dir.filePath("theme.mp3")), "sameKind", &index)), QStringList { "theme.mp3" });
        QCOMPARE(VlcPlayer::folderSiblings(QUrl("http://example.invalid/live.m3u8"), "all", &index).size(), 1);

        // The player: opening one real file queues its playable neighbours and starts at it.
        QDir clips(m_dir.filePath("Clips"));
        QVERIFY(clips.mkpath("."));
        for (const char *name : { "a 1.mkv", "a 2.mkv", "a 3.mkv" })
            QVERIFY(QFile::copy(m_short, clips.filePath(name)));
        VlcPlayer player;
        player.openUrls({ QUrl::fromLocalFile(clips.filePath("a 2.mkv")) });
        QCOMPARE(player.queueCount(), 1);                       // off by default in the engine
        player.setFolderQueue("sameKind");
        player.openUrls({ QUrl::fromLocalFile(clips.filePath("a 2.mkv")) });
        QCOMPARE(player.queueCount(), 3);
        QCOMPARE(player.queueIndex(), 1);
        QVERIFY(player.canNext() && player.canPrevious());
        QTRY_VERIFY_WITH_TIMEOUT(player.playing(), 10000);
        player.openUrls({ QUrl::fromLocalFile(clips.filePath("a 1.mkv")), QUrl::fromLocalFile(clips.filePath("a 3.mkv")) });
        QCOMPARE(player.queueCount(), 2);                       // several files: exactly those
        player.stop();
    }

    void chaptersAndSubtitleFiles()
    {
        // A copy of the fixture with three named chapters, and subtitle files beside it.
        const QString meta = m_dir.filePath("chapters.txt");
        QFile m(meta);
        QVERIFY(m.open(QIODevice::WriteOnly | QIODevice::Text));
        m.write(";FFMETADATA1\n"
                "[CHAPTER]\nTIMEBASE=1/1000\nSTART=0\nEND=10000\ntitle=Opening\n"
                "[CHAPTER]\nTIMEBASE=1/1000\nSTART=10000\nEND=20000\ntitle=Middle\n"
                "[CHAPTER]\nTIMEBASE=1/1000\nSTART=20000\nEND=30000\ntitle=Credits\n");
        m.close();
        const QString film = m_dir.filePath("chapters.mkv");
        QVERIFY(ffmpeg({ "-i", m_media, "-i", meta, "-map", "0", "-map_chapters", "1", "-c", "copy", film }));
        writeSrt(m_dir.filePath("chapters.en.srt"), QStringLiteral("Hello"));
        writeSrt(m_dir.filePath("chapters 2.srt"), QStringLiteral("Other film"));

        const QStringList siblings = VlcPlayer::siblingSubtitleFiles(film);
        QCOMPARE(siblings.size(), 1);
        QVERIFY(siblings.first().endsWith("chapters.en.srt"));

        VlcPlayer player;
        player.openUrls({ QUrl::fromLocalFile(film) });
        QCOMPARE(player.subtitleFiles().size(), 1);
        QTRY_COMPARE_WITH_TIMEOUT(player.chapters().size(), 3, 10000);
        QCOMPARE(player.chapters().at(1).toMap().value("name").toString(), QStringLiteral("Middle"));
        QCOMPARE(player.chapters().at(2).toMap().value("time").toLongLong(), 20000);
        QTRY_COMPARE_WITH_TIMEOUT(player.chapter(), 0, 5000);

        // Shift+N / Shift+P
        QCOMPARE(player.nextChapter(), QStringLiteral("Middle"));
        QTRY_VERIFY_WITH_TIMEOUT(player.time() >= 10000 && player.time() < 15000, 5000);
        QCOMPARE(player.chapter(), 1);
        QCOMPARE(player.previousChapter(), QStringLiteral("Opening"));
        QTRY_VERIFY_WITH_TIMEOUT(player.time() < 5000, 5000);
        QCOMPARE(player.chapter(), 0);

        // An added file goes first: the timeline follows it.
        QVERIFY(player.addSubtitleFile(QUrl::fromLocalFile(m_dir.filePath("extra.srt"))));
        QCOMPARE(player.subtitleFiles().size(), 2);
        QCOMPARE(player.subtitleFiles().first().toMap().value("name").toString(), QStringLiteral("extra.srt"));

        // A file without chapters has none, not one big one.
        player.openUrls({ QUrl::fromLocalFile(m_short) });
        QCOMPARE(player.chapters().size(), 0);
        QTRY_VERIFY_WITH_TIMEOUT(player.playing(), 10000);
        QTest::qWait(300);
        QCOMPARE(player.chapters().size(), 0);
        QCOMPARE(player.chapter(), -1);
    }

    void waveformAndSeekPreviews()
    {
        // Waveform: VLC's stream output → peaks; cached for the next time.
        Waveform wave;
        wave.setSource(QUrl::fromLocalFile(m_media));
        QVERIFY(!wave.ready());
        wave.setEnabled(true);
        QTRY_VERIFY_WITH_TIMEOUT(wave.ready(), 60000);
        QVERIFY2(std::abs(wave.duration() - 30000) <= 1000, qPrintable(QString::number(wave.duration())));
        const QVariantList peaks = wave.peaks(10);
        QCOMPARE(peaks.size(), 10);
        QVERIFY(peaks.at(5).toDouble() > 0.5);                 // a steady sine: loud all the way
        QCOMPARE(wave.range(-2000, -1000, 4).at(0).toDouble(), 0.0);
        Waveform again;
        again.setSource(QUrl::fromLocalFile(m_media));
        QVERIFY(again.ready());                                 // from the cache, without analysing

        // Seek previews: frames arrive; the nearest ready one is offered; the size is small.
        SeekPreview preview;
        preview.setSource(QUrl::fromLocalFile(m_media));
        preview.setLength(30000);
        QCOMPARE(preview.slotCount(), 24);
        QVERIFY(preview.available());
        QTRY_VERIFY_WITH_TIMEOUT(preview.readyCount() >= 3, 60000);
        const QString frame = preview.frameAt(15000);
        QVERIFY(!frame.isEmpty());
        const QImage image(QUrl(frame).toLocalFile());
        QCOMPARE(image.width(), 192);
        QVERIFY(image.height() > 50 && image.height() < 192);
        // Audio and streams get none.
        preview.setSource(QUrl(QStringLiteral("http://example.invalid/stream.ts")));
        QVERIFY(!preview.available());
    }

    void settingsWiring()
    {
        VlcPlayer player;
        // Media options reach libVLC: start 20 s into a 30 s clip.
        player.setMediaOptions({ ":start-time=20" });
        player.openUrls({ QUrl::fromLocalFile(m_media) });
        QTRY_VERIFY_WITH_TIMEOUT(player.time() >= 20000, 10000);
        player.setMediaOptions({});

        // Engine options restart the engine in place.
        QSignalSpy restarted(&player, &VlcPlayer::engineRestarted);
        player.setEngineOptions({ "--audio-filter=normvol" });
        QCOMPARE(restarted.count(), 1);
        QTRY_VERIFY_WITH_TIMEOUT(player.playing(), 10000);
        QTRY_VERIFY_WITH_TIMEOUT(player.time() >= 19000, 10000);     // kept its place
        player.setEngineOptions({ "--audio-filter=normvol" });       // unchanged: no restart
        QCOMPARE(restarted.count(), 1);

        // Log file at the chosen detail.
        const QString log = m_dir.filePath("engine.log");
        player.setLogLevel("everything");
        player.setLogFile(log);
        QTRY_VERIFY_WITH_TIMEOUT(QFileInfo(log).size() > 0, 10000);
        player.setLogFile(QString());

        // Auto-advance off: stop after the item instead of moving on.
        player.setAutoAdvance(false);
        QSignalSpy ended(&player, &VlcPlayer::endReached);
        player.openUrls({ QUrl::fromLocalFile(m_short), QUrl::fromLocalFile(m_short) });
        QTRY_COMPARE_WITH_TIMEOUT(ended.count(), 1, 15000);   // (also: no stale restore after the log restart)
        QTest::qWait(600);
        QCOMPARE(player.queueIndex(), 0);
        QVERIFY(!player.playing());

        // Recent media off: nothing new is remembered.
        player.clearRecent();
        player.setRememberRecent(false);
        player.openUrls({ QUrl::fromLocalFile(m_media) });
        QVERIFY(player.recentMedia().isEmpty());
        player.stop();
    }

    void audioDevicesDoNotCrash()
    {
        VlcPlayer player;
        player.refreshAudioDevices();      // the dummy output may list nothing; it must not crash
        player.setAudioDevice(QString());  // "system default"
        QCOMPARE(player.audioDevice(), QString());
    }
};

QTEST_GUILESS_MAIN(TestVlcPlayer)
#include "tst_vlcplayer.moc"
