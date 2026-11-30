// Unit tests for pure helpers: picture geometry, URL parsing, sout chains, media file detection.

#include "AppUtils.h"
#include "engine/MediaConverter.h"
#include "engine/VideoSurface.h"
#include "engine/VlcPlayer.h"
#include "engine/Waveform.h"
#include "library/SeekPreview.h"
#include "models/SubtitleCues.h"
#include "music/SpotifyAccount.h"
#include "music/TrackMatcher.h"
#include "visual/Aurora.h"
#include "visual/BlueFlames.h"
#include "visual/Visualisations.h"
#include "presets/PresetStore.h"
#include "settings/AppSettings.h"
#include "settings/Hotkeys.h"
#include "platform/AndroidSupport.h"
#include "platform/SingleInstance.h"

#include <QElapsedTimer>
#include <QThread>
#include <QPainter>
#include <QTemporaryDir>
#include <QJsonDocument>
#include <QtEndian>

#include <QSettings>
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

    // 0.12 had "interface_aurora" (bool); 0.13 has the "interface_scene" choice. Off carries over as "none".
    void settingsSceneFromOldAurora()
    {
        QTemporaryDir dir;
        const QString ini = dir.filePath("s.ini");
        {
            QSettings old(ini, QSettings::IniFormat);
            old.setValue("settings/interface_aurora", false);
        }
        AppSettings s;
        s.setStorage(ini);
        QCOMPARE(s.value("interface_scene").toString(), QStringLiteral("none"));
        QVERIFY(s.set("interface_scene", "flames"));   // a choice made since wins over the old switch
        AppSettings reloaded;
        reloaded.setStorage(ini);
        QCOMPARE(reloaded.value("interface_scene").toString(), QStringLiteral("flames"));

        AppSettings fresh;
        fresh.setStorage(dir.filePath("fresh.ini"));
        QCOMPARE(fresh.value("interface_scene").toString(), QStringLiteral("aurora"));

        // 0.13/0.14: the blue fire on the bar becomes the Flames visualisation, once; Another world becomes Aurora.
        const QString fire = dir.filePath("fire.ini");
        {
            QSettings old(fire, QSettings::IniFormat);
            old.setValue("settings/interface_scene", "aurora");
            old.setValue("settings/interface_blueFire", true);
        }
        AppSettings f1;
        f1.setStorage(fire);
        QCOMPARE(f1.value("interface_scene").toString(), QStringLiteral("flames"));
        QVERIFY(f1.set("interface_scene", "aurora"));
        AppSettings f2;
        f2.setStorage(fire);
        QCOMPARE(f2.value("interface_scene").toString(), QStringLiteral("aurora"));   // not forced back to flames
        QVERIFY(!QSettings(fire, QSettings::IniFormat).contains("settings/interface_blueFire"));
        const QString world = dir.filePath("world.ini");
        {
            QSettings old(world, QSettings::IniFormat);
            old.setValue("settings/interface_scene", "world");
        }
        AppSettings w;
        w.setStorage(world);
        QCOMPARE(w.value("interface_scene").toString(), QStringLiteral("aurora"));
    }

    void settingsEngineMapping()
    {
        QTemporaryDir dir;
        AppSettings s;
        s.setStorage(dir.filePath("s.ini"));
        QVERIFY(s.engineArguments().isEmpty());               // VLC's defaults need no options
        QCOMPARE(s.mediaOptions(), QStringList { ":file-caching=300" });   // local songs start at once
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
        QCOMPARE(s.mediaOptions(), (QStringList { ":network-caching=3000", ":file-caching=300" }));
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

    void subtitleTimes()
    {
        QCOMPARE(SubtitleCues::parseTime(u"00:01:02,345"), 62345);
        QCOMPARE(SubtitleCues::parseTime(u"1:00:00.000"), 3600000);
        QCOMPARE(SubtitleCues::parseTime(u"02:03.500"), 123500);       // WebVTT without hours
        QCOMPARE(SubtitleCues::parseTime(u"0:00:01.50"), 1500);        // ASS centiseconds
        QCOMPARE(SubtitleCues::parseTime(u"01:02"), 62000);
        QCOMPARE(SubtitleCues::parseTime(u"soon"), -1);
    }

    void subtitleFormats()
    {
        // SRT with CRLF, a BOM, tags and a two-line cue; out of order on purpose.
        const QByteArray srt = "\xEF\xBB\xBF" "2\r\n00:00:05,000 --> 00:00:06,000\r\nSecond\r\n\r\n"
                               "1\r\n00:00:01,000 --> 00:00:03,500\r\n<i>First</i> line\r\n{\\an8}and more\r\n\r\n";
        const QVector<SubtitleCue> a = SubtitleCues::parse(srt, "film.srt");
        QCOMPARE(a.size(), 2);
        QCOMPARE(a.at(0).start, 1000);
        QCOMPARE(a.at(0).end, 3500);
        QCOMPARE(a.at(0).text, QStringLiteral("First line\nand more"));
        QCOMPARE(a.at(1).text, QStringLiteral("Second"));

        // WebVTT with cue settings and short times.
        const QByteArray vtt = "WEBVTT\n\nintro\n00:01.000 --> 00:02.250 align:start\nHello\n\n00:03.000 --> 00:04.000\nWorld\n";
        const QVector<SubtitleCue> b = SubtitleCues::parse(vtt, "film.vtt");
        QCOMPARE(b.size(), 2);
        QCOMPARE(b.at(0).end, 2250);
        QCOMPARE(b.at(1).text, QStringLiteral("World"));

        // ASS: Format line decides the fields; text keeps its commas, loses override tags.
        const QByteArray ass = "[Script Info]\nTitle: x\n\n[Events]\n"
                               "Format: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n"
                               "Dialogue: 0,0:00:01.50,0:00:03.00,Default,,0,0,0,,{\\b1}Hi,{\\b0} there\\Nfriend\n";
        const QVector<SubtitleCue> c = SubtitleCues::parse(ass, "film.ass");
        QCOMPARE(c.size(), 1);
        QCOMPARE(c.at(0).start, 1500);
        QCOMPARE(c.at(0).end, 3000);
        QCOMPARE(c.at(0).text, QStringLiteral("Hi, there\nfriend"));

        // Latin-1 files still read.
        const QVector<SubtitleCue> d = SubtitleCues::parse("1\n00:00:01,000 --> 00:00:02,000\nCaf\xE9\n", "old.srt");
        QCOMPARE(d.at(0).text, QStringLiteral("Café"));

        // The QML type: lines in a window, the line showing now.
        QTemporaryDir dir;
        QFile f(dir.filePath("film.srt"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(srt);
        f.close();
        SubtitleCues cues;
        cues.setSource(QUrl::fromLocalFile(f.fileName()));
        QCOMPARE(cues.count(), 2);
        QCOMPARE(cues.error(), QString());
        QCOMPARE(cues.between(0, 4000).size(), 1);
        QCOMPARE(cues.between(3000, 5500).size(), 2);
        QCOMPARE(cues.indexAt(2000), 0);
        QCOMPARE(cues.indexAt(4000), -1);
        cues.setSource(QUrl::fromLocalFile(dir.filePath("missing.srt")));
        QVERIFY(!cues.error().isEmpty());
    }

    void seekPreviewSlots()
    {
        QCOMPARE(SeekPreview::slotsFor(0), 0);
        QCOMPARE(SeekPreview::slotsFor(30000), 24);          // short clips: at least 24
        QCOMPARE(SeekPreview::slotsFor(45 * 60000), 180);    // about one every 15 s
        QCOMPARE(SeekPreview::slotsFor(3 * 3600000), 200);   // at most 200
        QCOMPARE(SeekPreview::slotTime(0, 24, 24000), 500);
        QCOMPARE(SeekPreview::slotTime(23, 24, 24000), 23500);
        // Every slot exactly once, and the first few spread across the whole bar.
        const QVector<int> order = SeekPreview::coarseToFine(24);
        QCOMPARE(order.size(), 24);
        QCOMPARE(QSet<int>(order.cbegin(), order.cend()).size(), 24);
        QVERIFY(order.at(0) >= 6 && order.at(0) <= 18);
        QVERIFY(std::abs(order.at(1) - order.at(0)) >= 6);
    }

    void waveformPeaks()
    {
        // 1 s of 8 kHz mono: silence, then a loud half, then quiet.
        QByteArray pcm;
        auto put = [&pcm](qint16 v) { char b[2]; qToLittleEndian(v, b); pcm.append(b, 2); };
        for (int i = 0; i < 2000; ++i) put(0);
        for (int i = 0; i < 4000; ++i) put(i % 2 ? 32000 : -32000);
        for (int i = 0; i < 2000; ++i) put(i % 2 ? 320 : -320);
        QByteArray wav = "RIFF" + QByteArray(4, 0) + "WAVEfmt " ;
        char n[4];
        qToLittleEndian<quint32>(16, n); wav.append(n, 4);
        wav.append(QByteArray::fromHex("01000100401f0000803e000002001000"));   // PCM, mono, 8 kHz, 16-bit
        wav.append("data");
        qToLittleEndian<quint32>(0, n); wav.append(n, 4);   // size 0: stream output cut short
        wav.append(pcm);
        const QByteArray peaks = Waveform::peaksFromWav(wav);
        QCOMPARE(peaks.size(), 20);                         // 50 ms buckets
        QCOMPARE(quint8(peaks.at(0)), quint8(0));
        QCOMPARE(quint8(peaks.at(10)), quint8(255));
        QVERIFY(quint8(peaks.at(19)) > 10 && quint8(peaks.at(19)) < 40);   // square-root curve keeps quiet parts visible
        QVERIFY(Waveform::peaksFromWav("not a wav").isEmpty());
    }

    void trackMatcherNormalising()
    {
        QCOMPARE(TrackMatcher::normalizeTitle("Don't Stop Me Now - Remastered 2011"), QStringLiteral("dont stop me now"));
        QCOMPARE(TrackMatcher::normalizeTitle("Señorita (feat. Camila Cabello)"), QStringLiteral("senorita"));
        QCOMPARE(TrackMatcher::normalizeTitle("Blinding Lights [Radio Edit]"), QStringLiteral("blinding lights"));
        QCOMPARE(TrackMatcher::normalizeTitle("Rock & Roll"), QStringLiteral("rock and roll"));
        QCOMPARE(TrackMatcher::normalizeTitle("Song ft. Someone"), QStringLiteral("song"));
        QCOMPARE(TrackMatcher::artistNames("The Weeknd, Daft Punk"), (QStringList { "weeknd", "daft punk" }));
        QCOMPARE(TrackMatcher::artistNames("Shawn Mendes feat. Camila Cabello"), (QStringList { "shawn mendes", "camila cabello" }));
        QCOMPARE(TrackMatcher::titleFromFileName("03 - Queen - Don't Stop Me Now.mp3"), QStringLiteral("Don't Stop Me Now"));
        QCOMPARE(TrackMatcher::artistFromFileName("03 - Queen - Don't Stop Me Now.mp3"), QStringLiteral("Queen"));
        QCOMPARE(TrackMatcher::titleFromFileName("07. Highway.flac"), QStringLiteral("Highway"));
        // Different recordings never count as the same song.
        QVERIFY(TrackMatcher::titleSimilarity("Hurt", "Hurt (Live)") < TrackMatcher::kFound);
        QCOMPARE(TrackMatcher::titleSimilarity("Hurt - 2002 Remaster", "Hurt"), 1.0);
    }

    void trackMatcherMatching()
    {
        const QVector<MatchTrack> local = {
            { "/m/queen/dsmn.mp3", "Don't Stop Me Now", "Queen", "Jazz", 209000 },
            { "/m/queen/dsmn-live.mp3", "Don't Stop Me Now (Live)", "Queen", "Live Killers", 231000 },
            { "/m/weeknd/bl.flac", "Blinding Lights", "The Weeknd", "After Hours", 200000 },
            { "/m/other/bl-cover.mp3", "Blinding Lights", "Some Cover Band", "Covers", 185000 },
            { "/m/untagged/05 - Highway.mp3", "Highway", "", "", 0 },
        };
        const TrackMatcher matcher(local);
        // Remaster suffix on Spotify's side; same length: found, and not the live one.
        MatchResult r = matcher.best({ "sp1", "Don't Stop Me Now - Remastered 2011", "Queen", "Jazz (2011 Remaster)", 210000 });
        QCOMPARE(r.state, QStringLiteral("found"));
        QCOMPARE(r.key, QStringLiteral("/m/queen/dsmn.mp3"));
        // Same title by two artists: the right artist wins.
        r = matcher.best({ "sp2", "Blinding Lights", "The Weeknd", "After Hours", 200040 });
        QCOMPARE(r.key, QStringLiteral("/m/weeknd/bl.flac"));
        QCOMPARE(r.state, QStringLiteral("found"));
        // Untagged file, no artist or length known: a likely match the user confirms.
        r = matcher.best({ "sp3", "Highway", "The Seek Bars", "Night Drive", 30000 });
        QCOMPARE(r.key, QStringLiteral("/m/untagged/05 - Highway.mp3"));
        QCOMPARE(r.state, QStringLiteral("check"));
        // Not in the collection at all.
        r = matcher.best({ "sp4", "Bohemian Rhapsody", "Queen", "A Night at the Opera", 354000 });
        QCOMPARE(r.state, QStringLiteral("missing"));
        QVERIFY(r.key.isEmpty());
        // Right title, wrong artist and length: not good enough to be "found".
        r = matcher.best({ "sp5", "Blinding Lights", "Nobody Known", "", 120000 });
        QVERIFY(r.state != QLatin1String("found"));
    }

    void spotifyPkceAndLinks()
    {
        // RFC 7636 appendix B
        QCOMPARE(SpotifyAccount::codeChallenge("dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk"),
                 QStringLiteral("E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM"));
        const QString v = SpotifyAccount::codeVerifier();
        QCOMPARE(v.size(), 64);
        QVERIFY(v != SpotifyAccount::codeVerifier());
        QCOMPARE(SpotifyAccount::spotifyTrackUrl("abc").toString(), QStringLiteral("https://open.spotify.com/track/abc"));
        QCOMPARE(SpotifyAccount::youTubeMusicSearchUrl("Queen", "Don't Stop Me Now").toString(QUrl::FullyDecoded),
                 QStringLiteral("https://music.youtube.com/search?q=Queen Don't Stop Me Now"));
        QCOMPARE(SpotifyAccount::storeSearchUrls("A", "B").size(), 4);

        // Playlist entries in every shape Spotify has used: since February 2026 the song is under "item"
        // and "track" is a leftover boolean; before, the song was under "track".
        auto doc = [](const char *json) { return QJsonDocument::fromJson(json).object(); };
        const char *songJson = R"({"type":"track","id":"x1","name":"Song","duration_ms":61000,"artists":[{"name":"A"},{"name":"B"}],
                                   "album":{"name":"Al","images":[{"url":"big"},{"url":"mid"},{"url":"small"}]},"external_ids":{"isrc":"ISRC1"}})";
        const QVariantMap now = SpotifyAccount::trackFromItem(doc(QByteArray(R"({"track":true,"item":)") + songJson + "}"));
        QCOMPARE(now.value("id").toString(), QStringLiteral("x1"));
        QCOMPARE(now.value("artist").toString(), QStringLiteral("A, B"));
        QCOMPARE(now.value("durationMs").toLongLong(), 61000);
        QCOMPARE(now.value("isrc").toString(), QStringLiteral("ISRC1"));
        QCOMPARE(now.value("image").toString(), QStringLiteral("mid"));
        QCOMPARE(SpotifyAccount::trackFromItem(doc(QByteArray(R"({"track":)") + songJson + "}")).value("title").toString(), QStringLiteral("Song"));
        QVERIFY(SpotifyAccount::trackFromItem(doc(R"({"track":true,"item":{"type":"episode","id":"e"}})")).isEmpty());
        QVERIFY(SpotifyAccount::trackFromItem(doc(R"({"track":null,"item":null})")).isEmpty());
        QVERIFY(SpotifyAccount::trackFromItem(doc(R"({"track":true})")).isEmpty());
    }

    void auroraFrames()
    {
        Aurora aurora;
        const QImage quiet = aurora.render(240, 110, 3.0, 0.0, 0.0);
        const QImage loud = aurora.render(240, 110, 3.0, 1.0, 0.8);
        auto energy = [](const QImage &img) {
            double sum = 0;
            for (int y = 0; y < img.height(); ++y)
                for (int x = 0; x < img.width(); ++x)
                    sum += qAlpha(img.pixel(x, y));
            return sum;
        };
        QVERIFY(energy(quiet) > 0);                          // a calm aurora even in silence
        QVERIFY(energy(loud) > energy(quiet) * 1.5);         // louder music, brighter sky
        QCOMPARE(aurora.render(240, 110, 3.0, 0.4, 0), aurora.render(240, 110, 3.0, 0.4, 0));   // deterministic
        QVERIFY(aurora.render(240, 110, 3.0, 0.4, 0) != aurora.render(240, 110, 3.5, 0.4, 0));   // it moves
        // Mostly green, as a real aurora: green outweighs red over the picture.
        double red = 0, green = 0;
        for (int y = 0; y < loud.height(); ++y)
            for (int x = 0; x < loud.width(); ++x) { red += qRed(loud.pixel(x, y)); green += qGreen(loud.pixel(x, y)); }
        QVERIFY(green > red * 1.8);
        // Look at it: VLCX_AURORA_PNG=/path/prefix writes a strip of frames, scaled like on screen.
        if (qEnvironmentVariableIsSet("VLCX_AURORA_PNG")) {
            const QString prefix = qEnvironmentVariable("VLCX_AURORA_PNG");
            QImage sheet(1280, 4 * 520, QImage::Format_RGB32);
            sheet.fill(QColor("#0E0E0E"));
            QPainter p(&sheet);
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            const double levels[] = { 0.0, 0.35, 0.7, 1.0 };
            for (int i = 0; i < 4; ++i)
                p.drawImage(QRect(0, i * 520, 1280, 500), aurora.render(320, 200, 2.0 + i * 1.7, levels[i], i == 3 ? 0.9 : 0.0, 0.5, i == 3 ? 0.4 : 99));
            p.end();
            sheet.save(prefix + "-levels.png");
        }
    }

    void flamesFrames()
    {
        BlueFlames flames;
        const int W = 320, H = 176;
        // Alpha in the bottom fifth (flames), the band above the flames (smoke), and the tallest flame.
        auto stats = [&](const QImage &img, double &low, double &smoke, double &blue, double &red, int &top) {
            low = smoke = blue = red = 0;
            top = img.height();
            for (int y = 0; y < img.height(); ++y)
                for (int x = 0; x < img.width(); ++x) {
                    const QRgb p = img.pixel(x, y);
                    if (y > H * 0.8) low += qAlpha(p);
                    if (y > H * 0.25 && y < H * 0.5) smoke += qAlpha(p);
                    blue += qBlue(p); red += qRed(p);
                    if (qAlpha(p) > 200) top = std::min(top, y);
                }
        };
        QElapsedTimer timer;
        timer.start();
        const QImage calm = flames.render(W, H, 2.0, 0.05, 0);
        const qint64 ms = timer.elapsed();
        const QImage loud = flames.render(W, H, 2.0, 1.0, 0.8);
        qInfo("flames: %lld ms a frame at %dx%d", ms, W, H);
        QVERIFY(ms < 60);                       // fine at 30 fps on modest hardware
        double l1, s1, b1, r1, l2, s2, b2, r2;
        int top1, top2;
        stats(calm, l1, s1, b1, r1, top1);
        stats(loud, l2, s2, b2, r2, top2);
        QVERIFY(l1 > 0);
        QVERIFY(s1 > 0);                        // smoke above the flames, even when quiet
        QVERIFY(s2 > s1 * 1.2);                 // louder: thicker smoke…
        QVERIFY(top2 < top1);                   // …and taller flames
        QVERIFY(b2 > r2 * 1.5);                 // blue, not orange
        QVERIFY(qAlpha(calm.pixel(W / 2, 2)) < 40);   // the smoke thins out before the top
        QVERIFY(flames.render(W, H, 2.0, 0.5, 0) != flames.render(W, H, 2.2, 0.5, 0));   // it moves
        // Sparks show as bright points.
        const QVector<BlueFlames::Spark> sparks { { 0.5f, 0.7f, 0, 0.3f, 2.0f, 0.1f } };
        const QImage withSpark = flames.render(W, H, 2.0, 0.5, 0, sparks);
        const QImage without = flames.render(W, H, 2.0, 0.5, 0);
        const QPoint at(W / 2, int(0.3 * H));
        QVERIFY(qBlue(withSpark.pixel(at)) > qBlue(without.pixel(at)) + 60);
        if (qEnvironmentVariableIsSet("VLCX_AURORA_PNG")) {
            QImage sheet(1280, 2 * 704, QImage::Format_RGB32);
            sheet.fill(QColor("#0E0E0E"));
            QPainter p(&sheet);
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            p.drawImage(QRect(0, 0, 1280, 700), calm);
            p.drawImage(QRect(0, 704, 1280, 700), loud);
            p.end();
            sheet.save(qEnvironmentVariable("VLCX_AURORA_PNG") + "-flames.png");
        }
    }

    void visualisationsFolder()
    {
        QTemporaryDir user, shared;
        auto write = [](const QString &path, const QByteArray &text) {
            QDir().mkpath(QFileInfo(path).absolutePath());
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(text);
        };
        write(user.filePath("starfield.qml"), "import QtQuick\nItem { property real level }\n");
        write(user.filePath("starfield.json"), R"({"name": "Star field", "description": "Stars"})");
        write(user.filePath("Rain/main.qml"), "import QtQuick\nItem {}\n");
        write(user.filePath("notes.txt"), "not a visualisation");
        write(user.filePath("Empty/readme.txt"), "no main.qml");
        write(shared.filePath("starfield.qml"), "import QtQuick\nItem {}\n");   // the user's copy wins
        write(shared.filePath("waves_and_more.qml"), "import QtQuick\nItem {}\n");

        Visualisations v;
        v.setFolders({ user.path(), shared.path() });
        QStringList ids, names;
        for (const QVariant &e : v.list()) {
            ids << e.toMap().value("id").toString();
            names << e.toMap().value("name").toString();
        }
        QCOMPARE(ids, (QStringList { "aurora", "flames", "ext:Rain", "ext:starfield", "ext:waves_and_more" }));
        QCOMPARE(names.at(3), QStringLiteral("Star field"));
        QCOMPARE(names.at(4), QStringLiteral("Waves and more"));
        QCOMPARE(QUrl(v.find("ext:starfield").value("source").toString()).toLocalFile(), user.filePath("starfield.qml"));
        QCOMPARE(QUrl(v.find("ext:Rain").value("source").toString()).toLocalFile(), user.filePath("Rain/main.qml"));
        QVERIFY(v.find("ext:missing").isEmpty());

        // Reload picks up a new one and bumps the revision.
        QSignalSpy changed(&v, &Visualisations::listChanged);
        write(user.filePath("Pulse.qml"), "import QtQuick\nItem {}\n");
        const int before = v.revision();
        v.reload();
        QCOMPARE(changed.count(), 1);
        QCOMPARE(v.revision(), before + 1);
        QVERIFY(!v.find("ext:Pulse").isEmpty());

        // Its id can be saved as the setting; anything else that isn't a choice can't.
        QTemporaryDir dir;
        AppSettings s;
        s.setStorage(dir.filePath("s.ini"));
        QVERIFY(s.set("interface_scene", "ext:Pulse"));
        QCOMPARE(s.value("interface_scene").toString(), QStringLiteral("ext:Pulse"));
        QVERIFY(!s.set("interface_scene", "ext:../evil"));
        QVERIFY(!s.set("interface_scene", "world"));
        QVERIFY(s.set("interface_scene", "flames"));
    }

    // One window over a local socket (Windows; Linux built without D-Bus). The D-Bus way is in tst_mpris.
    void oneWindowLocalSocket()
    {
#if VLCX_HAVE_DBUS
        QSKIP("this build hands over through D-Bus (tst_mpris::oneWindow)");
#else
        SingleInstance::setSocketName(QStringLiteral("vlcx-test-%1").arg(QCoreApplication::applicationPid()));
        VlcPlayer player;
        const QUrl song = QUrl::fromLocalFile(QDir::temp().filePath("vlcx-handover-test.mp3"));
        {
            SingleInstance first;
            QVERIFY(first.claim());
            first.setTargets(&player, nullptr);
            SingleInstance second;
            QVERIFY(!second.claim());                   // the first one answers
            // A second VLCx hands its file over (from another thread: the first answers on this one's events).
            bool handed = false;
            std::unique_ptr<QThread> other(QThread::create([&] { handed = SingleInstance::handOver({ song }); }));
            other->start();
            QTRY_VERIFY_WITH_TIMEOUT(other->isFinished(), 8000);
            QVERIFY(handed);
            QTRY_COMPARE_WITH_TIMEOUT(player.queueCount(), 1, 3000);
            QCOMPARE(player.queueItems().constFirst().toMap().value("url").toUrl(), song);
            player.stop();
        }
        QVERIFY(!SingleInstance::handOver({ song }));    // nobody answers once it's gone…
        SingleInstance again;
        QVERIFY(again.claim());                         // …and the next VLCx takes over
#endif
    }

    void androidFolderPaths()
    {
        const auto tree = [](const char *id) {
            return QUrl(QStringLiteral("content://com.android.externalstorage.documents/tree/") + QString::fromUtf8(QUrl::toPercentEncoding(id)));
        };
        QCOMPARE(AndroidSupport::folderPath(tree("primary:Music")), QStringLiteral("/storage/emulated/0/Music"));
        QCOMPARE(AndroidSupport::folderPath(tree("primary:Music/Road trip")), QStringLiteral("/storage/emulated/0/Music/Road trip"));
        QCOMPARE(AndroidSupport::folderPath(tree("primary:")), QStringLiteral("/storage/emulated/0"));
        QCOMPARE(AndroidSupport::folderPath(tree("1A2B-3C4D:Films")), QStringLiteral("/storage/1A2B-3C4D/Films"));   // SD card
        QCOMPARE(AndroidSupport::folderPath(QUrl::fromLocalFile("/home/me/Music")), QStringLiteral("/home/me/Music"));
        QCOMPARE(AndroidSupport::folderPath(QUrl("content://media/external/audio/1")), QStringLiteral("content://media/external/audio/1"));
        QCOMPARE(AndroidSupport::mrl(QUrl::fromLocalFile("/tmp/a b.mp3")), QByteArray("file:///tmp/a%20b.mp3"));   // unchanged off Android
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
