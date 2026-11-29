#include "settings/Hotkeys.h"

#include <QCoreApplication>
#include <QKeySequence>
#include <QSettings>

#include <memory>

namespace {

struct Action {
    const char *id;
    const char *group;
    const char *label;
    const char *key;   // VLC 3's default (guardrails/04); VLCx additions are marked there
};

// Order = order in the shortcuts dialog.
constexpr Action kActions[] = {
    { "play-pause", "Playback", "Play / pause", "Space" },
    { "stop", "Playback", "Stop", "S" },
    { "next", "Playback", "Next item", "N" },
    { "prev", "Playback", "Previous item", "P" },
    { "faster", "Playback", "Faster", "+" },
    { "slower", "Playback", "Slower", "-" },
    { "rate-normal", "Playback", "Normal speed", "=" },
    { "loop", "Playback", "Repeat mode", "L" },
    { "random", "Playback", "Shuffle", "R" },
    { "bookmark", "Bookmarks and chapters", "Add a bookmark", "Ctrl+B" },
    { "chapter-next", "Bookmarks and chapters", "Next chapter", "Shift+N" },
    { "chapter-prev", "Bookmarks and chapters", "Previous chapter", "Shift+P" },
    { "jump-back", "Jumps", "Back (short)", "Left" },
    { "jump-forward", "Jumps", "Forward (short)", "Right" },
    { "jump-extrashort-back", "Jumps", "Back (very short)", "Shift+Left" },
    { "jump-extrashort-forward", "Jumps", "Forward (very short)", "Shift+Right" },
    { "jump-short-back", "Jumps", "Back (short, VLC)", "Alt+Left" },
    { "jump-short-forward", "Jumps", "Forward (short, VLC)", "Alt+Right" },
    { "jump-medium-back", "Jumps", "Back (medium)", "Ctrl+Left" },
    { "jump-medium-forward", "Jumps", "Forward (medium)", "Ctrl+Right" },
    { "jump-long-back", "Jumps", "Back (long)", "Ctrl+Alt+Left" },
    { "jump-long-forward", "Jumps", "Forward (long)", "Ctrl+Alt+Right" },
    { "vol-up", "Audio", "Volume up", "Ctrl+Up" },
    { "vol-down", "Audio", "Volume down", "Ctrl+Down" },
    { "vol-up-arrow", "Audio", "Volume up (arrow key)", "Up" },        // VLCx addition (guardrails/04)
    { "vol-down-arrow", "Audio", "Volume down (arrow key)", "Down" },
    { "vol-mute", "Audio", "Mute", "M" },
    { "audio-track", "Audio", "Next audio track", "B" },
    { "audiodelay-down", "Audio", "Audio earlier", "J" },
    { "audiodelay-up", "Audio", "Audio later", "K" },
    { "subtitle-track", "Subtitles", "Next subtitle track", "V" },
    { "subdelay-down", "Subtitles", "Subtitles earlier", "G" },
    { "subdelay-up", "Subtitles", "Subtitles later", "H" },
    { "fullscreen", "Video", "Fullscreen", "F" },
    { "aspect-ratio", "Video", "Next aspect ratio", "A" },
    { "crop", "Video", "Next crop", "C" },
    { "snapshot", "Video", "Take a screenshot", "Shift+S" },
    { "hide-ui", "Window", "Hide the interface", "Ctrl+\\" },
    { "sidebar", "Window", "Media sidebar", "Ctrl+E" },
    { "library", "Window", "Library", "Ctrl+L" },
    { "settings", "Window", "Settings", "Ctrl+P" },
    { "shortcuts", "Window", "Keyboard shortcuts", "F1" },
    { "quit", "Window", "Quit", "Ctrl+Q" },
    { "open-file", "Open", "Open file", "Ctrl+O" },
    { "open-folder", "Open", "Open folder", "Ctrl+F" },
    { "open-network", "Open", "Network stream", "Ctrl+N" },
    { "open-capture", "Open", "Capture device", "Ctrl+C" },
    { "open-clipboard", "Open", "Open from clipboard", "Ctrl+V" },
    { "convert", "Open", "Convert / save", "Ctrl+R" },
    { "stream", "Open", "Stream to network", "Ctrl+S" },
};

const Action *findAction(const QString &id)
{
    for (const Action &a : kActions)
        if (id == QLatin1String(a.id))
            return &a;
    return nullptr;
}

QString normalize(const QString &sequence)
{
    if (sequence.trimmed().isEmpty())
        return {};
    const QKeySequence k = QKeySequence::fromString(sequence, QKeySequence::PortableText);
    return k.isEmpty() ? QString() : k.toString(QKeySequence::PortableText);
}

std::unique_ptr<QSettings> openStore(const QString &iniPath)
{
    return iniPath.isEmpty() ? std::make_unique<QSettings>() : std::make_unique<QSettings>(iniPath, QSettings::IniFormat);
}

} // namespace

Hotkeys::Hotkeys(QObject *parent)
    : QObject(parent)
{
    load();
}

void Hotkeys::setStorage(const QString &iniPath)
{
    m_iniPath = iniPath;
    load();
}

void Hotkeys::load()
{
    auto s = openStore(m_iniPath);
    for (const Action &a : kActions) {
        const QString stored = s->value(QStringLiteral("hotkeys/") + QLatin1String(a.id), QStringLiteral("\x01")).toString();
        const QString seq = stored == QLatin1String("\x01") ? normalize(QLatin1String(a.key)) : normalize(stored);
        m_keys.insert(mapKey(QLatin1String(a.id)), seq);
        m_labels.insert(mapKey(QLatin1String(a.id)), display(seq));
    }
}

void Hotkeys::store(const QString &id, const QString &sequence)
{
    const Action *a = findAction(id);
    auto s = openStore(m_iniPath);
    if (a && sequence == normalize(QLatin1String(a->key)))
        s->remove(QStringLiteral("hotkeys/") + id);       // back to the default: nothing to store
    else
        s->setValue(QStringLiteral("hotkeys/") + id, sequence);
    m_keys.insert(mapKey(id), sequence);
    m_labels.insert(mapKey(id), display(sequence));
    emit changed(id);
}

QVariantList Hotkeys::actions() const
{
    QVariantList out;
    for (const Action &a : kActions) {
        const QString key = m_keys.value(mapKey(QLatin1String(a.id))).toString();
        out.append(QVariantMap { { QStringLiteral("id"), QLatin1String(a.id) },
                                 { QStringLiteral("label"), QCoreApplication::translate("Hotkeys", a.label) },
                                 { QStringLiteral("group"), QCoreApplication::translate("Hotkeys", a.group) },
                                 { QStringLiteral("key"), key },
                                 { QStringLiteral("display"), display(key) },
                                 { QStringLiteral("defaultKey"), normalize(QLatin1String(a.key)) },
                                 { QStringLiteral("isDefault"), key == normalize(QLatin1String(a.key)) } });
    }
    return out;
}

QString Hotkeys::label(const QString &id) const
{
    return display(m_keys.value(mapKey(id)).toString());
}

QString Hotkeys::trySet(const QString &id, const QString &sequence)
{
    if (!findAction(id))
        return id;
    const QString seq = normalize(sequence);
    if (!seq.isEmpty()) {
        for (const Action &a : kActions)
            if (QLatin1String(a.id) != id && m_keys.value(mapKey(QLatin1String(a.id))).toString() == seq)
                return QLatin1String(a.id);
    }
    store(id, seq);
    return {};
}

void Hotkeys::assign(const QString &id, const QString &sequence)
{
    if (!findAction(id))
        return;
    const QString seq = normalize(sequence);
    if (!seq.isEmpty())
        for (const Action &a : kActions)
            if (QLatin1String(a.id) != id && m_keys.value(mapKey(QLatin1String(a.id))).toString() == seq)
                store(QLatin1String(a.id), QString());
    store(id, seq);
}

void Hotkeys::reset(const QString &id)
{
    if (const Action *a = findAction(id))
        assign(id, QLatin1String(a->key));
}

void Hotkeys::resetAll()
{
    for (const Action &a : kActions)
        store(QLatin1String(a.id), normalize(QLatin1String(a.key)));
}

QString Hotkeys::sequenceFor(int key, int modifiers)
{
    switch (key) {
    case Qt::Key_Shift: case Qt::Key_Control: case Qt::Key_Alt: case Qt::Key_Meta:
    case Qt::Key_AltGr: case Qt::Key_unknown: case 0:
        return {};
    default:
        break;
    }
    const auto mods = Qt::KeyboardModifiers(modifiers) & (Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier);
    return QKeySequence(QKeyCombination(mods, Qt::Key(key))).toString(QKeySequence::PortableText);
}

QString Hotkeys::display(const QString &sequence)
{
    QString s = sequence;
    s.replace(QLatin1String("Left"), QStringLiteral("←")).replace(QLatin1String("Right"), QStringLiteral("→"))
     .replace(QLatin1String("Up"), QStringLiteral("↑")).replace(QLatin1String("Down"), QStringLiteral("↓"));
    return s;
}
