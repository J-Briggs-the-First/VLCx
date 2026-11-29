// Unit tests for pure helpers: picture geometry, URL parsing, sout chains, media file detection.

#include "AppUtils.h"
#include "engine/MediaConverter.h"
#include "engine/VideoSurface.h"
#include "engine/VlcPlayer.h"
#include "presets/PresetStore.h"

#include <QTemporaryDir>

#include <QtTest>

using P = VideoSurface::Placement;

class TestUnits : public QObject {
    Q_OBJECT

private slots:
    void parseRatio()
    {
        QCOMPARE(VideoSurface::parseRatio("16:9"), 16.0 / 9.0);
        QCOMPARE(VideoSurface::parseRatio("2.35:1"), 2.35);
        QCOMPARE(VideoSurface::parseRatio(""), 0.0);
        QCOMPARE(VideoSurface::parseRatio("abc"), 0.0);
        QCOMPARE(VideoSurface::parseRatio("4:0"), 0.0);
    }

    void placeFitsAndLetterboxes()
    {
        P p = VideoSurface::place({ 1280, 720 }, 1.0, 0, 0, false, { 1280, 720 });
        QCOMPARE(p.source, QRectF(0, 0, 1280, 720));
        QCOMPARE(p.target, QRectF(0, 0, 1280, 720));

        p = VideoSurface::place({ 1280, 720 }, 1.0, 0, 0, false, { 1000, 1000 });
        QCOMPARE(p.target, QRectF(0, 218.75, 1000, 562.5));
    }

    void placeAnamorphic()
    {
        // PAL DVD 720x576 with 64:45 pixels displays as 1024x576.
        const P p = VideoSurface::place({ 720, 576 }, 64.0 / 45.0, 0, 0, false, { 1024, 576 });
        QCOMPARE(p.target, QRectF(0, 0, 1024, 576));
        QCOMPARE(p.source, QRectF(0, 0, 720, 576));
    }

    void placeAspectOverride()
    {
        const P p = VideoSurface::place({ 1280, 720 }, 1.0, 4.0 / 3.0, 0, false, { 1600, 900 });
        QCOMPARE(p.target, QRectF(200, 0, 1200, 900));
        QCOMPARE(p.source, QRectF(0, 0, 1280, 720));
    }

    void placeCrop()
    {
        const P p = VideoSurface::place({ 1280, 720 }, 1.0, 0, 1.0, false, { 720, 720 });
        QCOMPARE(p.source, QRectF(280, 0, 720, 720));
        QCOMPARE(p.target, QRectF(0, 0, 720, 720));
    }

    void placeFill()
    {
        const P p = VideoSurface::place({ 1280, 720 }, 1.0, 0, 0, true, { 1000, 1000 });
        QCOMPARE(p.target, QRectF(0, 0, 1000, 1000));
        QCOMPARE(p.source, QRectF(280, 0, 720, 720));
    }

    void mediaUrlFromText()
    {
        QCOMPARE(AppUtils::mediaUrlFromText("https://example.com/live.m3u8"), QUrl("https://example.com/live.m3u8"));
        QCOMPARE(AppUtils::mediaUrlFromText("  rtsp://cam.local/stream  "), QUrl("rtsp://cam.local/stream"));
        QVERIFY(!AppUtils::mediaUrlFromText("").isValid());
        QVERIFY(!AppUtils::mediaUrlFromText("just some words").isValid());
        QVERIFY(!AppUtils::mediaUrlFromText("line one\nline two").isValid());
        QVERIFY(!AppUtils::mediaUrlFromText("/definitely/not/here.mkv").isValid());
        QCOMPARE(AppUtils::mediaUrlFromText(QDir::tempPath()), QUrl::fromLocalFile(QDir::tempPath()));
    }

    void suggestedOutput()
    {
        QCOMPARE(AppUtils::suggestedOutput(QUrl::fromLocalFile("/videos/My Film.mkv"), "mp4"),
                 QUrl::fromLocalFile("/videos/My Film (converted).mp4"));
    }

    void soutChains()
    {
        QCOMPARE(MediaConverter::convertChain("mp3", "/tmp/a b.mp3"),
                 QStringLiteral("#transcode{vcodec=none,acodec=mp3,ab=192,channels=2,samplerate=44100,scodec=none}"
                                ":std{access=file,mux=raw,dst=\"/tmp/a b.mp3\"}"));
        QVERIFY(MediaConverter::convertChain("mp3", "/tmp/bad\"name.mp3").isEmpty());
        QVERIFY(MediaConverter::convertChain("unknown", "/tmp/x").isEmpty());
        QCOMPARE(MediaConverter::streamChain(8080, false), QStringLiteral("#http{mux=ts,dst=:8080/stream}"));
        QVERIFY(MediaConverter::streamChain(8080, true).startsWith("#transcode{vcodec=h264"));
        QVERIFY(MediaConverter::streamChain(80, false).isEmpty());
    }

    void placeRotated()
    {
        // 16:9 turned 90° in a 16:9 window: the unrotated quad is 720×405, centred; on screen it is 405×720.
        const P p = VideoSurface::placeOriented({ 1280, 720 }, 1.0, 0, 0, false, 90, { 1280, 720 });
        QCOMPARE(p.target, QRectF(280, 157.5, 720, 405));
        QCOMPARE(p.source, QRectF(0, 0, 1280, 720));
        const P q = VideoSurface::placeOriented({ 1280, 720 }, 1.0, 0, 0, false, 180, { 1280, 720 });
        QCOMPARE(q.target, QRectF(0, 0, 1280, 720));
    }

    void adjustMatchesVlcSemantics()
    {
        QImage img(4, 1, QImage::Format_RGB32);
        img.setPixel(0, 0, qRgb(200, 40, 40));
        img.setPixel(1, 0, qRgb(40, 200, 40));
        img.setPixel(2, 0, qRgb(128, 128, 128));
        img.setPixel(3, 0, qRgb(10, 10, 10));

        const QImage same = VideoSurface::applyAdjust(img, {});
        for (int x = 0; x < 4; ++x) {
            QVERIFY(std::abs(qRed(same.pixel(x, 0)) - qRed(img.pixel(x, 0))) <= 3);
            QVERIFY(std::abs(qGreen(same.pixel(x, 0)) - qGreen(img.pixel(x, 0))) <= 3);
        }
        const QImage grey = VideoSurface::applyAdjust(img, { { "saturation", 0.0 } });
        QVERIFY(std::abs(qRed(grey.pixel(0, 0)) - qGreen(grey.pixel(0, 0))) <= 2);
        const QImage bright = VideoSurface::applyAdjust(img, { { "brightness", 1.5 } });
        QVERIFY(qGray(bright.pixel(3, 0)) > qGray(img.pixel(3, 0)) + 60);
        const QImage flat = VideoSurface::applyAdjust(img, { { "contrast", 0.0 } });
        // Zero contrast flattens luma to mid-grey (colour is left to saturation, as in VLC).
        QVERIFY(std::abs(qGray(flat.pixel(2, 0)) - 128) <= 2);
        QVERIFY(std::abs(qGray(flat.pixel(3, 0)) - 128) <= 2);
    }

    void languageMatching()
    {
        QVERIFY(VlcPlayer::languageMatches("eng", "eng", "Track 1"));
        QVERIFY(VlcPlayer::languageMatches("en", "eng", "Track 1"));
        QVERIFY(VlcPlayer::languageMatches("fre", "fr", "Track 2"));
        QVERIFY(VlcPlayer::languageMatches("French", "", "Track 2 - [French]"));
        QVERIFY(VlcPlayer::languageMatches("english", "", "Track 1 - [English]"));
        QVERIFY(!VlcPlayer::languageMatches("eng", "spa", "Track 3 - [Spanish]"));
        QVERIFY(!VlcPlayer::languageMatches("", "eng", "x"));
        QVERIFY(!VlcPlayer::languageMatches("en", "", "Track 1 - [Spanish]")); // 2 letters: codes only
    }

    void subtitleStyleArguments()
    {
        QCOMPARE(VlcPlayer::styleArguments({}), QStringList());
        QCOMPARE(VlcPlayer::styleArguments({ { "size", "large" }, { "color", "#FFFF00" }, { "outline", "thick" } }),
                 (QStringList { "--freetype-rel-fontsize=12", "--freetype-color=16776960", "--freetype-outline-thickness=6" }));
        const QStringList px = VlcPlayer::styleArguments({ { "size", "large" }, { "fontSize", 42 }, { "bold", true },
                                                           { "backgroundOpacity", 128 }, { "margin", 40 } });
        QVERIFY(px.contains("--freetype-fontsize=42"));
        QVERIFY(!px.contains("--freetype-rel-fontsize=12"));   // precise size wins over relative
        QVERIFY(px.contains("--freetype-bold"));
        QVERIFY(px.contains("--freetype-background-opacity=128"));
        QVERIFY(px.contains("--freetype-background-color=0"));
        QVERIFY(px.contains("--sub-margin=40"));
    }

    void presetStore()
    {
        QTemporaryDir dir;
        const QString file = dir.filePath("presets.json");
        const QString show = dir.filePath("The Wand");
        QVERIFY(QDir().mkpath(show + "/S01"));
        const QUrl episode = QUrl::fromLocalFile(show + "/S01/The_Wand_S01E05.mp4");

        PresetStore store;
        store.setFilePath(file);
        QVERIFY(store.names().isEmpty());
        QVERIFY(!store.save("  ", {}));
        QVERIFY(store.save("Anime", { { "subtitleDelay", 250 }, { "subtitleLanguage", "eng" } }));
        QVERIFY(store.save("Movies", { { "rate", 1.0 } }));
        QCOMPARE(store.names(), (QStringList { "Anime", "Movies" }));

        QCOMPARE(store.presetForUrl(episode), QString());
        store.assignFolder(QUrl::fromLocalFile(show), "Anime");               // the show folder…
        QCOMPARE(store.presetForUrl(episode), QStringLiteral("Anime"));      // …covers its seasons
        QCOMPARE(store.linkedFolder(episode), QDir::cleanPath(show));
        store.assignFolder(episode, "Movies");                               // a closer link wins
        QCOMPARE(store.presetForUrl(episode), QStringLiteral("Movies"));

        PresetStore reloaded;                                                // persisted as JSON
        reloaded.setFilePath(file);
        QCOMPARE(reloaded.preset("Anime").value("subtitleDelay").toInt(), 250);
        QCOMPARE(reloaded.presetForUrl(episode), QStringLiteral("Movies"));

        reloaded.remove("Movies");                                           // removes its links too
        QCOMPARE(reloaded.presetForUrl(episode), QStringLiteral("Anime"));
        reloaded.unassignFolder(episode);
        QCOMPARE(reloaded.presetForUrl(episode), QString());
    }

    void mediaFiles()
    {
        QVERIFY(VlcPlayer::isMediaFile("Episode 1.MKV"));
        QVERIFY(VlcPlayer::isMediaFile("song.flac"));
        QVERIFY(!VlcPlayer::isMediaFile("notes.txt"));
        QVERIFY(!VlcPlayer::isMediaFile("cover.jpg"));
    }
};

QTEST_MAIN(TestUnits)
#include "tst_units.moc"
