// Unit tests for pure helpers: picture geometry, URL parsing, sout chains, media file detection.

#include "AppUtils.h"
#include "engine/MediaConverter.h"
#include "engine/VideoSurface.h"
#include "engine/VlcPlayer.h"
#include "presets/PresetStore.h"
#include "settings/AppSettings.h"
#include "settings/Hotkeys.h"

#include <QTemporaryDir>

#include <QSignalSpy>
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

    void settingsSchema()
    {
        QTemporaryDir dir;
        AppSettings s;
        s.setStorage(dir.filePath("s.ini"));
        // The 13 categories of "Settings - global.png" (12 + Extensions), each with something in it.
        const QVariantList cats = s.categories();
        QCOMPARE(cats.size(), 13);
        int total = 0;
        for (const QVariant &c : cats) {
            const QVariantList list = s.settings(c.toMap().value("id").toString());
            QVERIFY2(!list.isEmpty(), qPrintable(c.toMap().value("id").toString()));
            for (const QVariant &v : list) {
                const QVariantMap e = v.toMap();
                ++total;
                // Brief §9: every setting explains itself, and choices are words, not codes.
                QVERIFY2(!e.value("label").toString().isEmpty(), qPrintable(e.value("key").toString()));
                QVERIFY2(e.value("description").toString().size() > 10, qPrintable(e.value("key").toString()));
                for (const QVariant &ch : e.value("choices").toList()) {
                    bool numeric = false;
                    ch.toMap().value("label").toString().toInt(&numeric);
                    QVERIFY2(!numeric, qPrintable(e.value("key").toString()));
                }
            }
        }
        QVERIFY(total >= 40);
    }

    void settingsValues()
    {
        QTemporaryDir dir;
        const QString ini = dir.filePath("s.ini");
        AppSettings s;
        s.setStorage(ini);
        QCOMPARE(s.value("general_theme").toString(), QStringLiteral("dark"));
        QCOMPARE(s.values()->value("interface_hideDelay").toInt(), 2);
        QSignalSpy changed(&s, &AppSettings::changed);
        QVERIFY(s.set("general_theme", "light"));
        QCOMPARE(changed.count(), 1);
        QVERIFY(!s.set("general_theme", "purple"));          // not a listed choice
        QVERIFY(!s.set("interface_hideDelay", 60));           // out of range
        QVERIFY(!s.set("interface_hideDelay", "soon"));       // not a number
        QVERIFY(!s.set("nope", 1));
        QVERIFY(!s.set("privacy_clearHistory", true));        // actions aren't values
        QVERIFY(s.set("interface_hideDelay", "5"));
        QVERIFY(s.set("interface_osd", false));
        QVERIFY(s.set("audio_language", "  fre  "));

        AppSettings reloaded;                                 // persisted
        reloaded.setStorage(ini);
        QCOMPARE(reloaded.value("general_theme").toString(), QStringLiteral("light"));
        QCOMPARE(reloaded.value("interface_hideDelay").toInt(), 5);
        QCOMPARE(reloaded.value("interface_osd").toBool(), false);
        QCOMPARE(reloaded.value("audio_language").toString(), QStringLiteral("fre"));
        reloaded.reset("general_theme");
        QCOMPARE(reloaded.value("general_theme").toString(), QStringLiteral("dark"));
        reloaded.resetCategory("interface");
        QCOMPARE(reloaded.value("interface_hideDelay").toInt(), 2);
        QCOMPARE(reloaded.value("interface_osd").toBool(), true);
    }

    void settingsEngineMapping()
    {
        QTemporaryDir dir;
        AppSettings s;
        s.setStorage(dir.filePath("s.ini"));
        QVERIFY(s.engineArguments().isEmpty());               // VLC's defaults need no options
        QVERIFY(s.mediaOptions().isEmpty());
        QSignalSpy engine(&s, &AppSettings::engineArgumentsChanged);
        s.set("audio_normalize", true);
        QVERIFY(s.engineArguments().contains("--audio-filter=normvol"));
        QCOMPARE(engine.count(), 1);
        s.set("subtitles_autoload", "exact");
        QVERIFY(s.engineArguments().contains("--sub-autodetect-fuzzy=4"));
        s.set("subtitles_autoload", "off");
        QVERIFY(s.engineArguments().contains("--no-sub-autodetect-file"));
        s.set("performance_dropLate", false);
        QVERIFY(s.engineArguments().contains("--no-drop-late-frames"));
        s.set("network_caching", 3000);
        QCOMPARE(s.mediaOptions(), QStringList { ":network-caching=3000" });
        s.set("interface_osd", false);                        // not an engine option
        QCOMPARE(engine.count(), 4);
    }

    void settingsSearch()
    {
        QTemporaryDir dir;
        AppSettings s;
        s.setStorage(dir.filePath("s.ini"));
        auto keys = [&](const QString &q) {
            QStringList out;
            for (const QVariant &v : s.search(q))
                out << v.toMap().value("key").toString();
            return out;
        };
        QVERIFY(keys("subtitle files").contains("subtitles_autoload"));
        QVERIFY(keys("whispers").contains("audio_normalize"));       // description words
        QVERIFY(keys("yadif").contains("video_deinterlace"));        // choice labels
        QCOMPARE(s.search("whispers").first().toMap().value("categoryLabel").toString(), QStringLiteral("Audio"));
        QVERIFY(keys("").isEmpty());
        QVERIFY(keys("zzzz nothing").isEmpty());
    }

    void hotkeys()
    {
        QTemporaryDir dir;
        const QString ini = dir.filePath("h.ini");
        Hotkeys h;
        h.setStorage(ini);
        // VLC's defaults (guardrails/04).
        QCOMPARE(h.keys()->value("play_pause").toString(), QStringLiteral("Space"));
        QCOMPARE(h.keys()->value("vol_up").toString(), QStringLiteral("Ctrl+Up"));
        QCOMPARE(h.keys()->value("hide_ui").toString(), QStringLiteral("Ctrl+\\"));
        QCOMPARE(h.keys()->value("jump_long_back").toString(), QStringLiteral("Ctrl+Alt+Left"));
        QCOMPARE(h.label("vol-up"), QStringLiteral("Ctrl+↑"));
        QVERIFY(h.actions().size() >= 40);

        // A taken key is reported, not stolen.
        QCOMPARE(h.trySet("vol-mute", "B"), QStringLiteral("audio-track"));
        QCOMPARE(h.keys()->value("vol_mute").toString(), QStringLiteral("M"));
        QCOMPARE(h.trySet("vol-mute", "U"), QString());
        QCOMPARE(h.keys()->value("vol_mute").toString(), QStringLiteral("U"));
        h.assign("vol-mute", "B");                            // take it over: B leaves "next audio track"
        QCOMPARE(h.keys()->value("vol_mute").toString(), QStringLiteral("B"));
        QCOMPARE(h.keys()->value("audio_track").toString(), QString());

        Hotkeys reloaded;
        reloaded.setStorage(ini);
        QCOMPARE(reloaded.keys()->value("vol_mute").toString(), QStringLiteral("B"));
        QCOMPARE(reloaded.keys()->value("audio_track").toString(), QString());
        reloaded.resetAll();
        QCOMPARE(reloaded.keys()->value("audio_track").toString(), QStringLiteral("B"));
        QCOMPARE(reloaded.keys()->value("vol_mute").toString(), QStringLiteral("M"));

        QCOMPARE(Hotkeys::sequenceFor(Qt::Key_U, Qt::ControlModifier), QStringLiteral("Ctrl+U"));
        QCOMPARE(Hotkeys::sequenceFor(Qt::Key_Right, Qt::ShiftModifier | Qt::KeypadModifier), QStringLiteral("Shift+Right"));
        QCOMPARE(Hotkeys::sequenceFor(Qt::Key_Control, Qt::ControlModifier), QString());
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
