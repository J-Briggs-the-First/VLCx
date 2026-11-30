#include "settings/AppSettings.h"

#include "AppUtils.h"

#include <QCoreApplication>
#include <QDir>
#include <QSettings>
#include <QStandardPaths>

#include <algorithm>
#include <memory>

namespace {

using Choices = QList<QPair<QString, QString>>;   // value, label in words

QVariantList choiceList(const Choices &c)
{
    QVariantList out;
    for (const auto &p : c)
        out.append(QVariantMap { { QStringLiteral("value"), p.first }, { QStringLiteral("label"), p.second } });
    return out;
}

// One schema entry. `applies`: "now" | "nextItem" | "restart" (the engine restarts in place, keeping
// position) | "start" (next time VLCx starts).
QVariantMap entry(const char *key, const char *category, const char *section, const QString &label,
                  const QString &description, const char *type, const QVariant &def, bool advanced = false,
                  const char *applies = "now")
{
    return { { QStringLiteral("key"), QString::fromLatin1(key) }, { QStringLiteral("category"), QString::fromLatin1(category) },
             { QStringLiteral("section"), QString::fromUtf8(section) }, { QStringLiteral("label"), label },
             { QStringLiteral("description"), description }, { QStringLiteral("type"), QString::fromLatin1(type) },
             { QStringLiteral("default"), def }, { QStringLiteral("advanced"), advanced },
             { QStringLiteral("applies"), QString::fromLatin1(applies) } };
}
QVariantMap choice(QVariantMap e, const Choices &c) { e.insert(QStringLiteral("choices"), choiceList(c)); return e; }
QVariantMap range(QVariantMap e, int min, int max, int step, const QString &unit)
{
    e.insert(QStringLiteral("min"), min);
    e.insert(QStringLiteral("max"), max);
    e.insert(QStringLiteral("step"), step);
    e.insert(QStringLiteral("unit"), unit);
    return e;
}

const QList<QVariantMap> &schema()
{
    static const QList<QVariantMap> s = [] {
        const auto tr = [](const char *t) { return QCoreApplication::translate("AppSettings", t); };
        // Screenshots: Downloads/screenshots on every system (QStandardPaths finds Downloads on each OS).
        const QString pictures = AppUtils::defaultScreenshotDirectory();
        const QString logFile = QDir(QStandardPaths::writableLocation(QStandardPaths::CacheLocation)).filePath(QStringLiteral("vlcx.log"));
        QList<QVariantMap> l;

        // ---- General
        l << choice(entry("general_theme", "general", "Appearance", tr("Theme"),
                          tr("Dark suits watching in a dim room. System follows your desktop's light or dark setting."), "choice", "dark"),
                    { { "dark", tr("Dark") }, { "light", tr("Light") }, { "system", tr("System") } });
        l << choice(entry("general_accent", "general", "Appearance", tr("Accent colour"),
                          tr("The colour of progress lines, selected items and switches. Orange is VLC's."), "accent", "orange"),
                    { { "orange", tr("Orange") }, { "red", tr("Red") }, { "olive", tr("Olive") }, { "green", tr("Green") },
                      { "teal", tr("Teal") }, { "blue", tr("Blue") }, { "purple", tr("Purple") }, { "pink", tr("Pink") }, { "grey", tr("Grey") } });
        l << choice(entry("general_startup", "general", "Startup", tr("When VLCx starts without a file"),
                          tr("What to show when you open VLCx on its own, rather than by opening a file."), "choice", "library", false, "start"),
                    { { "library", tr("Show the library") }, { "player", tr("Show an empty player") },
                      { "resume", tr("Open what I watched last, paused") } });
#if VLCX_HAVE_DBUS   // Linux desktop bus only
        l << entry("general_mpris", "general", "Desktop", tr("Media keys and desktop controls"),
                   tr("Shows VLCx in your desktop's media controls (the panel, lock screen, headset buttons, media keys) through MPRIS, and lets other programs and `vlcx --remote` control it. Only on this computer."), "bool", true);
        l << entry("general_onePlayer", "general", "Desktop", tr("One player at a time"),
                   tr("When VLCx starts playing, other players on this computer (Spotify, a browser, …) pause; when one of them starts, VLCx pauses. Two songs never play over each other."), "bool", true);
#endif
        l << entry("general_rememberWindow", "general", "Startup", tr("Remember the window size and position"),
                   tr("Reopen the window where you left it."), "bool", true, false, "start");
        l << entry("general_log", "general", "Diagnostics", tr("Save a log"),
                   tr("Write what the playback engine reports to a file, to help find out why something doesn't play."),
                   "bool", false, true, "restart");
        l << entry("general_logFile", "general", "Diagnostics", tr("Log file"),
                   tr("Where the log is written. It is replaced each time VLCx starts."), "path", logFile, true, "restart");
        l << choice(entry("general_logDetail", "general", "Diagnostics", tr("Log details"),
                          tr("How much to write. “Everything” is very long; use it only while looking into a problem."), "choice", "errors", true, "restart"),
                    { { "errors", tr("Errors only") }, { "warnings", tr("Errors and warnings") }, { "everything", tr("Everything") } });

        // ---- Interface
        l << range(entry("interface_hideDelay", "interface", "Controls on screen", tr("Hide the controls after"),
                         tr("While a video plays, the bars disappear after this many seconds without moving the mouse."), "int", 2),
                   1, 10, 1, tr("s"));
        l << entry("interface_seekPreviews", "interface", "Seek bar", tr("Show a picture when pointing at the seek bar"),
                   tr("Small frames of the video are made in the background, so you can see where you'll land before you click. Kept with your thumbnails (Settings → Privacy clears them)."), "bool", true);
        l << choice(entry("interface_waveform", "interface", "Seek bar", tr("Show the sound on the seek bar"),
                          tr("Draws how loud each moment is, so quiet and loud parts are easy to find. The sound is read once in the background and remembered."), "choice", "off"),
                    { { "off", tr("Never") }, { "music", tr("For music") }, { "always", tr("For everything") } });
        l << choice(entry("interface_scene", "interface", "Music", tr("Visualisation"),
                          tr("What fills the now-playing screen while music plays, moving with the music: northern lights hanging below the top bar, or blue flames burning up from the bottom with smoke rising, which keep burning when the controls hide. The song moves to a small card above the play bar. More can be added to the visualisations folder (menu on the now-playing screen)."), "choice", "aurora"),
                    { { "aurora", tr("Aurora") }, { "flames", tr("Flames") }, { "none", tr("None, just the cover") } });
        l << entry("interface_osd", "interface", "On-screen messages", tr("Show on-screen messages"),
                   tr("Short messages over the video, such as the volume when you change it."), "bool", true);
        l << entry("interface_osdKeys", "interface", "On-screen messages", tr("Name the key that was pressed"),
                   tr("Add the shortcut to each message, e.g. “Volume 80 % · Ctrl+↑”, so you learn the keys as you go."), "bool", true);
        l << entry("interface_miniPlayer", "interface", "Library", tr("Keep playing in a mini player while browsing"),
                   tr("When you open the library during playback, the video continues in a small window in the corner."), "bool", true);
        l << entry("interface_ownTitleBar", "interface", "Window", tr("Use VLCx's title bar"),
                   tr("The bar at the top holds the menu, library, title and the window buttons, so there's one bar instead of two. Drag it to move the window. Turn off to use your desktop's title bar."), "bool", true);
        l << entry("interface_fullscreenOnStart", "interface", "Window", tr("Start videos in fullscreen"),
                   tr("Go fullscreen as soon as something starts playing."), "bool", false);
        l << entry("interface_pauseOnMinimize", "interface", "Window", tr("Pause when the window is minimised"),
                   tr("Pause playback when you minimise VLCx, and leave it paused when you come back."), "bool", false, true);

        // ---- Privacy
        l << entry("privacy_history", "privacy", "History", tr("Remember what I play and where I stop"),
                   tr("Needed for “Continue watching”, resuming and watched marks. Kept on this computer only."), "bool", true);
        l << entry("privacy_recent", "privacy", "History", tr("Keep a list of recent media"),
                   tr("The list under ⋯ → Open media → Recent media."), "bool", true);
        l << entry("privacy_clearHistory", "privacy", "History", tr("Clear watch history"),
                   tr("Forget what you played, where you stopped and what you've watched. Your files are not touched."), "action", QVariant());
        l << entry("privacy_clearRecent", "privacy", "History", tr("Clear recent media"),
                   tr("Empty the recent media list."), "action", QVariant());
        l << entry("privacy_clearThumbnails", "privacy", "Stored pictures", tr("Clear thumbnails"),
                   tr("Delete the pictures VLCx made for the library. They are made again when needed."), "action", QVariant(), true);

        // ---- Controls
        l << entry("controls_shortcuts", "controls", "Keyboard", tr("Keyboard shortcuts"),
                   tr("See every shortcut and change any of them. VLC's own keys are the defaults."), "shortcuts", QVariant());
        l << choice(entry("controls_wheel", "controls", "Mouse", tr("Mouse wheel over the video"),
                          tr("What scrolling over the picture does."), "choice", "volume"),
                    { { "volume", tr("Change the volume") }, { "seek", tr("Jump back and forward") }, { "none", tr("Nothing") } });
        l << entry("controls_doubleClick", "controls", "Mouse", tr("Double-click for fullscreen"),
                   tr("Double-clicking the video switches fullscreen on and off."), "bool", true);
        l << range(entry("controls_volumeStep", "controls", "Steps", tr("Volume step"),
                         tr("How much the volume keys and the wheel change the volume."), "int", 5, true), 1, 25, 1, QStringLiteral("%"));
        l << range(entry("controls_jumpExtraShort", "controls", "Steps", tr("Very short jump (Shift+←/→)"),
                         tr("VLC's default is 3 seconds."), "int", 3, true), 1, 60, 1, tr("s"));
        l << range(entry("controls_jumpShort", "controls", "Steps", tr("Short jump (←/→, Alt+←/→)"),
                         tr("VLC's default is 10 seconds."), "int", 10, true), 1, 300, 1, tr("s"));
        l << range(entry("controls_jumpMedium", "controls", "Steps", tr("Medium jump (Ctrl+←/→)"),
                         tr("VLC's default is 1 minute."), "int", 60, true), 5, 1800, 5, tr("s"));
        l << range(entry("controls_jumpLong", "controls", "Steps", tr("Long jump (Ctrl+Alt+←/→)"),
                         tr("VLC's default is 5 minutes."), "int", 300, true), 10, 3600, 10, tr("s"));

        // ---- Playback
        l << choice(entry("playback_resume", "playback", "Continue where you left off", tr("When an item was left part-way"),
                          tr("VLCx remembers where you stopped. Ask shows “Continue from 12:34?” above the play button."), "choice", "ask"),
                    { { "ask", tr("Ask") }, { "always", tr("Always continue") }, { "never", tr("Always start over") } });
        l << choice(entry("playback_folderQueue", "playback", "Queue", tr("When you open one file, queue the rest of its folder"),
                          tr("Opening one episode or song also queues the other files beside it (not in subfolders), in order, so playback can carry on. The library does this for seasons and albums already."), "choice", "sameKind"),
                    { { "sameKind", tr("Files of the same kind") }, { "all", tr("Everything playable") }, { "off", tr("Just that file") } });
        l << entry("playback_autoAdvance", "playback", "Queue", tr("Play the next item automatically"),
                   tr("When an item ends, start the next one in the queue."), "bool", true);
        l << choice(entry("playback_loop", "playback", "Queue", tr("Repeat at start"),
                          tr("The repeat mode VLCx starts with. L changes it while playing."), "choice", "off", true, "start"),
                    { { "off", tr("No repeat") }, { "all", tr("Repeat the queue") }, { "one", tr("Repeat one item") } });

        // ---- Video
        l << choice(entry("video_deinterlace", "video", "Picture", tr("Deinterlacing"),
                          tr("Removes comb-like lines from interlaced video such as TV recordings and DVDs. The sidebar can change it per video."),
                          "choice", ""),
                    { { "", tr("Off") }, { "blend", tr("Blend") }, { "bob", tr("Bob") }, { "linear", tr("Linear") },
                      { "yadif", tr("Yadif (good default)") }, { "yadif2x", tr("Yadif, double rate") } });
        l << entry("video_fill", "video", "Picture", tr("Fill the window"),
                   tr("Zoom so the picture fills the window, cropping the edges instead of showing black bars."), "bool", false);
        l << entry("video_snapshotDir", "video", "Screenshots", tr("Save screenshots to"),
                   tr("Where Shift+S (or right-click → Video → Take a screenshot) saves the picture. Only the video is saved, at its full size: no pointer, no controls, no subtitles drawn by VLCx."), "path", pictures);
        l << choice(entry("video_snapshotFormat", "video", "Screenshots", tr("Screenshot format"),
                          tr("PNG keeps every detail; JPEG files are smaller."), "choice", "png"),
                    { { "png", QStringLiteral("PNG") }, { "jpg", QStringLiteral("JPEG") } });

        // ---- Audio
        l << range(entry("audio_volume", "audio", "Volume", tr("Volume when VLCx starts"),
                         tr("The volume each session starts at."), "int", 100, false, "start"), 0, 125, 5, QStringLiteral("%"));
        l << entry("audio_normalize", "audio", "Volume", tr("Even out loud and quiet parts"),
                   tr("Keeps whispers audible and explosions bearable, useful late at night. VLC calls it volume normalisation."),
                   "bool", false, false, "restart");
        l << entry("audio_language", "audio", "Tracks", tr("Preferred audio language"),
                   tr("Chosen automatically when a video has a track in this language. A code (eng, fr) or a name (Japanese). Presets can set their own."),
                   "text", QString(), false, "nextItem");

        // ---- Subtitles
        l << entry("subtitles_language", "subtitles", "Tracks", tr("Preferred subtitle language"),
                   tr("Picked automatically on every new item when there is a subtitle track in this language. “none” starts with subtitles off."),
                   "text", QString(), false, "nextItem");
        l << choice(entry("subtitles_autoload", "subtitles", "Subtitle files", tr("Load subtitle files next to the video"),
                          tr("Which subtitle files in the video's folder are loaded by themselves. VLC sets this with a number from 0 to 4; these are the same choices in words."),
                          "choice", "extra", false, "restart"),
                    { { "off", tr("Don't load them") }, { "any", tr("Any subtitle file in the folder") },
                      { "contains", tr("Files whose name contains the video's name") },
                      { "extra", tr("Files named like the video, plus a language or note (e.g. Film.en.srt)") },
                      { "exact", tr("Only files named exactly like the video") } });
        l << entry("subtitles_style", "subtitles", "Appearance", tr("Subtitle text style"),
                   tr("Size, colours and outline are set in the sidebar's Subtitles tab (Ctrl+E) and kept for next time."),
                   "action", QVariant());

        // ---- Library
        l << entry("library_folders", "library", "Folders", tr("Library folders"),
                   tr("The folders VLCx lists in the library. Files stay where they are; VLCx only reads them."), "folders", QVariant());
        l << entry("library_watch", "library", "Folders", tr("Notice new and removed files"),
                   tr("Update the library by itself when files change in these folders."), "bool", true);
        l << entry("library_rescanOnStart", "library", "Folders", tr("Check the folders when VLCx starts"),
                   tr("Look for changes made while VLCx was closed."), "bool", true, false, "start");
        l << entry("library_thumbnails", "library", "Pictures", tr("Make thumbnails"),
                   tr("Take a picture from each video for the library. Turning it off saves a little work on slow computers."), "bool", true);
        l << entry("library_spotify", "library", "Spotify", tr("Your Spotify playlists"),
                   tr("Connect to Spotify (read only) to rebuild your Liked Songs and playlists from the music on this computer. Off until you connect; Disconnect forgets the account."), "action", QVariant());

        // ---- Network
        l << entry("network_discovery", "network", "Local network", tr("Look for media servers on the local network"),
                   tr("While Library → Network is open, list DLNA/UPnP servers and shared folders on your network. Nothing goes to the internet."),
                   "bool", true);
        l << range(entry("network_caching", "network", "Streaming", tr("Network buffer"),
                         tr("How much of a network stream to load ahead. Raise it if streams stutter; lower it for less delay. VLC's default is 1000 ms."),
                         "int", 1000, true, "nextItem"), 0, 60000, 100, tr("ms"));

        // ---- Performance
        l << range(entry("performance_fileCaching", "performance", "Reading files", tr("File buffer"),
                         tr("How much of a local file to read before playing starts. VLCx uses 300 ms so songs start at once (VLC's own default is 1000 ms); raise it for slow disks or network folders."),
                         "int", 300, true, "nextItem"), 0, 60000, 100, tr("ms"));
        l << entry("performance_dropLate", "performance", "Smoothness", tr("Skip late frames"),
                   tr("On a slow computer, drop frames that are late so sound and picture stay together. Turn off to see every frame."),
                   "bool", true, false, "restart");

        // ---- Recording
        l << entry("recording_convertDir", "recording", "Convert / save", tr("Save conversions to"),
                   tr("Leave empty to save next to the original file."), "path", QString());
        l << range(entry("recording_streamPort", "recording", "Stream to network", tr("Stream port"),
                         tr("Other devices open http://this-computer:port/stream."), "int", 8080), 1024, 65535, 1, QString());

        // ---- Extensions
        l << entry("extensions_modules", "extensions", "Built-in modules", tr("VLC modules available"),
                   tr("The audio and video filters in this computer's VLC engine. Add-ons and extensions are not supported yet."),
                   "modules", QVariant(), true);
        return l;
    }();
    return s;
}

const QVariantMap *find(const QString &key)
{
    for (const QVariantMap &e : schema())
        if (e.value(QStringLiteral("key")).toString() == key)
            return &e;
    return nullptr;
}

bool storable(const QVariantMap &e)
{
    const QString t = e.value(QStringLiteral("type")).toString();
    return t != QLatin1String("action") && t != QLatin1String("folders") && t != QLatin1String("shortcuts")
        && t != QLatin1String("modules");
}

} // namespace

AppSettings::AppSettings(QObject *parent)
    : QObject(parent)
{
    load();
}

void AppSettings::setStorage(const QString &iniPath)
{
    m_iniPath = iniPath;
    load();
}

static std::unique_ptr<QSettings> openStore(const QString &iniPath)
{
    return iniPath.isEmpty() ? std::make_unique<QSettings>() : std::make_unique<QSettings>(iniPath, QSettings::IniFormat);
}

void AppSettings::load()
{
    auto store = openStore(m_iniPath);
    for (const QVariantMap &e : schema()) {
        if (!storable(e))
            continue;
        const QString key = e.value(QStringLiteral("key")).toString();
        bool ok = false;
        const QVariant stored = store->value(QStringLiteral("settings/") + key);
        QVariant v = stored.isValid() ? normalized(e, stored, &ok) : QVariant();
        if (!ok)
            v = e.value(QStringLiteral("default"));
        m_values.insert(key, v);
    }
    // 0.12's "Aurora while music plays" switch became the now-playing scene: keep "off" as "none".
    if (!store->contains(QStringLiteral("settings/interface_scene"))
        && store->value(QStringLiteral("settings/interface_aurora")).toString() == QLatin1String("false"))
        m_values.insert(QStringLiteral("interface_scene"), QStringLiteral("none"));
    // 0.15: "Another world" is gone, and the blue fire on the bar became the Flames visualisation.
    // Done once: the old keys are removed and the result is saved.
    if (store->contains(QStringLiteral("settings/interface_blueFire"))) {
        if (store->value(QStringLiteral("settings/interface_blueFire")).toString() == QLatin1String("true")) {
            m_values.insert(QStringLiteral("interface_scene"), QStringLiteral("flames"));
            store->setValue(QStringLiteral("settings/interface_scene"), QStringLiteral("flames"));
        }
        store->remove(QStringLiteral("settings/interface_blueFire"));
    }
    if (store->value(QStringLiteral("settings/interface_scene")).toString() == QLatin1String("world"))
        store->setValue(QStringLiteral("settings/interface_scene"), QStringLiteral("aurora"));   // already "aurora" in m_values
    // Hidden values the app keeps for itself ("state_…": window geometry, subtitle style), not listed.
    store->beginGroup(QStringLiteral("state"));
    for (const QString &k : store->childKeys())
        m_values.insert(QStringLiteral("state_") + k, store->value(k));
    store->endGroup();
}

QVariantList AppSettings::categories() const
{
    const auto tr = [](const char *t) { return QCoreApplication::translate("AppSettings", t); };
    auto c = [](const char *id, const QString &label, const char *icon, const QString &group) {
        return QVariantMap { { QStringLiteral("id"), QString::fromLatin1(id) }, { QStringLiteral("label"), label },
                             { QStringLiteral("icon"), QString::fromLatin1(icon) }, { QStringLiteral("group"), group } };
    };
    // The order and grouping of "Settings - global.png".
    const QString app = tr("App"), media = tr("Media"), system = tr("System");
    return { c("general", tr("General"), "settings", app), c("interface", tr("Interface"), "hideUi", app),
             c("privacy", tr("Privacy"), "watched", app), c("controls", tr("Controls"), "keyboard", app),
             c("playback", tr("Playback"), "playback", media), c("video", tr("Video"), "video", media),
             c("audio", tr("Audio"), "audio", media), c("subtitles", tr("Subtitles"), "subtitles", media),
             c("library", tr("Library"), "library", media), c("network", tr("Network"), "network", system),
             c("performance", tr("Performance"), "speed", system), c("recording", tr("Recording"), "record", system),
             c("extensions", tr("Extensions"), "plus", system) };
}

QVariantList AppSettings::settings(const QString &category) const
{
    QVariantList out;
    for (QVariantMap e : schema()) {
        if (e.value(QStringLiteral("category")).toString() != category)
            continue;
        e.insert(QStringLiteral("value"), m_values.value(e.value(QStringLiteral("key")).toString()));
        out.append(e);
    }
    return out;
}

QVariantMap AppSettings::entry(const QString &key) const
{
    const QVariantMap *e = find(key);
    if (!e)
        return {};
    QVariantMap m = *e;
    m.insert(QStringLiteral("value"), m_values.value(key));
    return m;
}

QVariant AppSettings::value(const QString &key) const
{
    return m_values.value(key);
}

QVariant AppSettings::normalized(const QVariantMap &e, const QVariant &v, bool *ok) const
{
    *ok = false;
    const QString type = e.value(QStringLiteral("type")).toString();
    if (type == QLatin1String("bool")) {
        if (v.typeId() == QMetaType::QString) {
            const QString s = v.toString();
            if (s != QLatin1String("true") && s != QLatin1String("false"))
                return {};
            *ok = true;
            return s == QLatin1String("true");
        }
        if (!v.canConvert<bool>())
            return {};
        *ok = true;
        return v.toBool();
    }
    if (type == QLatin1String("int")) {
        bool isInt = false;
        const int n = v.toString().toInt(&isInt);
        if (!isInt || n < e.value(QStringLiteral("min")).toInt() || n > e.value(QStringLiteral("max")).toInt())
            return {};
        *ok = true;
        return n;
    }
    if (type == QLatin1String("choice") || type == QLatin1String("accent")) {
        const QString s = v.toString();
        for (const QVariant &c : e.value(QStringLiteral("choices")).toList())
            if (c.toMap().value(QStringLiteral("value")).toString() == s) {
                *ok = true;
                return s;
            }
        // A visualisation from the visualisations folder ("ext:<name>", src/visual/Visualisations.h).
        if (e.value(QStringLiteral("key")).toString() == QLatin1String("interface_scene")
            && s.startsWith(QLatin1String("ext:")) && s.size() > 4 && !s.contains(QLatin1Char('/'))) {
            *ok = true;
            return s;
        }
        return {};
    }
    if (type == QLatin1String("text") || type == QLatin1String("path")) {
        *ok = true;
        return v.toString().trimmed();
    }
    return {};
}

bool AppSettings::set(const QString &key, const QVariant &value)
{
    if (key.startsWith(QLatin1String("state_"))) {   // kept by the app, not shown in the window
        m_values.insert(key, value);
        openStore(m_iniPath)->setValue(QStringLiteral("state/") + key.mid(6), value);
        emit changed(key);
        return true;
    }
    const QVariantMap *e = find(key);
    if (!e || !storable(*e))
        return false;
    bool ok = false;
    const QVariant v = normalized(*e, value, &ok);
    if (!ok)
        return false;
    if (m_values.value(key) == v)
        return true;
    const QStringList engineBefore = engineArguments();
    const QStringList mediaBefore = mediaOptions();
    m_values.insert(key, v);
    openStore(m_iniPath)->setValue(QStringLiteral("settings/") + key, v);
    emit changed(key);
    if (engineArguments() != engineBefore)
        emit engineArgumentsChanged();
    if (mediaOptions() != mediaBefore)
        emit mediaOptionsChanged();
    return true;
}

void AppSettings::reset(const QString &key)
{
    const QVariantMap *e = find(key);
    if (e && storable(*e))
        set(key, e->value(QStringLiteral("default")));
}

void AppSettings::resetCategory(const QString &category)
{
    for (const QVariantMap &e : schema())
        if (e.value(QStringLiteral("category")).toString() == category)
            reset(e.value(QStringLiteral("key")).toString());
}

QVariantList AppSettings::search(const QString &query) const
{
    QVariantList out;
    const QStringList words = query.toLower().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (words.isEmpty())
        return out;
    const QVariantList cats = categories();
    for (const QVariantMap &e : schema()) {
        QString categoryLabel;
        for (const QVariant &c : cats)
            if (c.toMap().value(QStringLiteral("id")) == e.value(QStringLiteral("category")))
                categoryLabel = c.toMap().value(QStringLiteral("label")).toString();
        // The page name counts too: "subtitle" finds everything on the Subtitles page.
        QString hay = e.value(QStringLiteral("label")).toString() + QLatin1Char(' ') + e.value(QStringLiteral("description")).toString()
            + QLatin1Char(' ') + e.value(QStringLiteral("section")).toString() + QLatin1Char(' ') + categoryLabel;
        for (const QVariant &c : e.value(QStringLiteral("choices")).toList())
            hay += QLatin1Char(' ') + c.toMap().value(QStringLiteral("label")).toString();
        hay = hay.toLower();
        if (!std::all_of(words.cbegin(), words.cend(), [&hay](const QString &w) { return hay.contains(w); }))
            continue;
        QVariantMap m = entry(e.value(QStringLiteral("key")).toString());
        m.insert(QStringLiteral("categoryLabel"), categoryLabel);
        out.append(m);
    }
    return out;
}

QStringList AppSettings::engineArguments() const
{
    QStringList args;
    if (m_values.value(QStringLiteral("audio_normalize")).toBool())
        args << QStringLiteral("--audio-filter=normvol");
    static const QHash<QString, int> fuzzy { { "off", 0 }, { "any", 1 }, { "contains", 2 }, { "extra", 3 }, { "exact", 4 } };
    const QString autoload = m_values.value(QStringLiteral("subtitles_autoload")).toString();
    if (autoload == QLatin1String("off"))
        args << QStringLiteral("--no-sub-autodetect-file");
    else if (autoload != QLatin1String("extra"))   // 3 is VLC's default
        args << QStringLiteral("--sub-autodetect-fuzzy=%1").arg(fuzzy.value(autoload, 3));
    if (!m_values.value(QStringLiteral("performance_dropLate")).toBool())
        args << QStringLiteral("--no-drop-late-frames") << QStringLiteral("--no-skip-frames");
    return args;
}

QStringList AppSettings::mediaOptions() const
{
    QStringList opts;
    const int net = m_values.value(QStringLiteral("network_caching")).toInt();
    if (net != 1000)
        opts << QStringLiteral(":network-caching=%1").arg(net);
    // Always passed: VLC's own default (1000 ms) delays the start of every local song by a second.
    const int file = m_values.value(QStringLiteral("performance_fileCaching")).toInt();
    opts << QStringLiteral(":file-caching=%1").arg(file);
    return opts;
}
