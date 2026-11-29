// Unit tests for pure helpers: picture geometry, URL parsing, sout chains, media file detection.

#include "AppUtils.h"
#include "engine/MediaConverter.h"
#include "engine/VideoSurface.h"
#include "engine/VlcPlayer.h"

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
