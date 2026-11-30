// VlcPlayer, part 2: the media sidebar's engine features (brief §5).
// Languages, sleep timer, A→B loop, equalizer, picture adjustments, deinterlacing, media information,
// subtitle style (engine restart) and presets.

#include "engine/VlcPlayer.h"

#include "util/TimeFormat.h"

#include <QColor>

#include "engine/LibVlc.h"

#include <algorithm>
#include <cmath>

namespace {

QVariantMap entry(const QString &section, const QString &label, const QString &value)
{
    return { { QStringLiteral("section"), section }, { QStringLiteral("label"), label },
             { QStringLiteral("value"), value } };
}

QString fourcc(uint32_t codec)
{
    QString s;
    for (int i = 0; i < 4; ++i) {
        const char c = char((codec >> (8 * i)) & 0xff);
        if (c > ' ' && c < 127)
            s += QLatin1Char(c);
    }
    return s;
}

bool listHasId(const QVariantList &tracks, int id)
{
    for (const QVariant &t : tracks)
        if (t.toMap().value(QStringLiteral("id")).toInt() == id)
            return true;
    return false;
}

bool hasRealTrack(const QVariantList &tracks)
{
    for (const QVariant &t : tracks)
        if (t.toMap().value(QStringLiteral("id")).toInt() >= 0)
            return true;
    return false;
}

} // namespace

// ---- Preferred languages -------------------------------------------------------------------

bool VlcPlayer::languageMatches(const QString &preferred, const QString &trackLanguage, const QString &trackName)
{
    const QString p = preferred.trimmed().toLower();
    if (p.isEmpty())
        return false;
    const QString l = trackLanguage.trimmed().toLower();
    if (!l.isEmpty()) {
        if (l == p)
            return true;
        // ISO 639-1 vs 639-2: "en" ~ "eng", "fr" ~ "fre"/"fra".
        if ((p.size() == 2) != (l.size() == 2) && p.left(2) == l.left(2))
            return true;
    }
    // A language name ("English", "Español") inside libVLC's track label.
    return p.size() > 3 && trackName.toLower().contains(p);
}

void VlcPlayer::setPreferredAudioLanguage(const QString &lang)
{
    if (lang == m_prefAudioLang)
        return;
    m_prefAudioLang = lang.trimmed();
    m_audioLangPending = hasMedia() && !m_prefAudioLang.isEmpty();
    emit languagesChanged();
    applyPreferredTracks();
}

void VlcPlayer::setPreferredSubtitleLanguage(const QString &lang)
{
    if (lang == m_prefSubLang)
        return;
    m_prefSubLang = lang.trimmed();
    m_subLangPending = hasMedia() && !m_prefSubLang.isEmpty();
    emit languagesChanged();
    applyPreferredTracks();
}

// Runs after every track refresh: restores tracks after an engine restart, otherwise applies the
// preferred languages once per item, as soon as the item has listed its tracks.
void VlcPlayer::applyPreferredTracks()
{
    if (!m_player || !hasMedia())
        return;

    if (m_restoreAudio >= 0 && listHasId(m_audioTracks, m_restoreAudio)) {
        const int id = m_restoreAudio;
        m_restoreAudio = -1;
        setAudioTrack(id);
    }
    if (m_restoreSub != -2 && (m_restoreSub == -1 ? hasRealTrack(m_subtitleTracks) : listHasId(m_subtitleTracks, m_restoreSub))) {
        const int id = m_restoreSub;
        m_restoreSub = -2;
        setSubtitleTrack(id);
    }

    if (!m_audioLangPending && !m_subLangPending)
        return;

    // ES id → language code, from the item's track list.
    if (libvlc_media_t *media = libvlc_media_player_get_media(m_player)) {
        libvlc_media_track_t **tracks = nullptr;
        const unsigned count = libvlc_media_tracks_get(media, &tracks);
        for (unsigned i = 0; i < count; ++i)
            if (tracks[i]->psz_language)
                m_trackLanguages.insert(tracks[i]->i_id, QString::fromUtf8(tracks[i]->psz_language));
        if (tracks)
            libvlc_media_tracks_release(tracks, count);
        libvlc_media_release(media);
    }

    auto choose = [this](const QVariantList &tracks, const QString &pref) -> int {
        for (const QVariant &t : tracks) {
            const QVariantMap m = t.toMap();
            const int id = m.value(QStringLiteral("id")).toInt();
            if (id >= 0 && languageMatches(pref, m_trackLanguages.value(id), m.value(QStringLiteral("name")).toString()))
                return id;
        }
        return -2;
    };

    if (m_audioLangPending && hasRealTrack(m_audioTracks)) {
        m_audioLangPending = false;
        const int id = choose(m_audioTracks, m_prefAudioLang);
        if (id >= 0 && id != m_audioTrack)
            setAudioTrack(id);
    }
    if (m_subLangPending && hasRealTrack(m_subtitleTracks)) {
        m_subLangPending = false;
        if (m_prefSubLang.compare(QLatin1String("none"), Qt::CaseInsensitive) == 0) {
            setSubtitleTrack(-1);
        } else {
            const int id = choose(m_subtitleTracks, m_prefSubLang);
            if (id >= 0 && id != m_subtitleTrack)
                setSubtitleTrack(id);
        }
    }
}

// ---- Sleep timer ---------------------------------------------------------------------------

void VlcPlayer::setSleepTimer(int minutes)
{
    if (minutes == -1) {
        m_sleepTimer.stop();
        m_sleepTick.stop();
        m_sleepAtEnd = true;
        emit sleepTimerChanged();
        return;
    }
    setSleepTimerSeconds(minutes * 60);
}

void VlcPlayer::setSleepTimerSeconds(int seconds)
{
    m_sleepAtEnd = false;
    if (seconds <= 0) {
        m_sleepTimer.stop();
        m_sleepTick.stop();
    } else {
        m_sleepTimer.start(seconds * 1000);
        m_sleepTick.start();
    }
    emit sleepTimerChanged();
}

int VlcPlayer::sleepRemaining() const
{
    if (m_sleepAtEnd)
        return -1;
    return m_sleepTimer.isActive() ? (m_sleepTimer.remainingTime() + 999) / 1000 : 0;
}

// ---- A→B loop ------------------------------------------------------------------------------

QString VlcPlayer::toggleAbLoop()
{
    if (!hasMedia())
        return {};
    if (m_loopA < 0) {
        m_loopA = m_time;
    } else if (m_loopB < 0 && m_time > m_loopA) {
        m_loopB = m_time;
        jump(m_loopA - m_time);
    } else {
        m_loopA = m_loopB = -1;
    }
    emit abLoopChanged();
    return m_loopA < 0 ? QString() : (m_loopB < 0 ? QStringLiteral("a") : QStringLiteral("ab"));
}

void VlcPlayer::clearAbLoop()
{
    if (m_loopA < 0 && m_loopB < 0)
        return;
    m_loopA = m_loopB = -1;
    emit abLoopChanged();
}

// ---- Equalizer ---------------------------------------------------------------------------

QVariantList VlcPlayer::equalizerFrequencies() const
{
    QVariantList out;
    for (unsigned i = 0; i < libvlc_audio_equalizer_get_band_count(); ++i)
        out.append(double(libvlc_audio_equalizer_get_band_frequency(i)));
    return out;
}

QVariantList VlcPlayer::equalizerPresets() const
{
    QVariantList out;
    const unsigned bands = libvlc_audio_equalizer_get_band_count();
    for (unsigned i = 0; i < libvlc_audio_equalizer_get_preset_count(); ++i) {
        libvlc_equalizer_t *eq = libvlc_audio_equalizer_new_from_preset(i);
        if (!eq)
            continue;
        QVariantList amps;
        for (unsigned b = 0; b < bands; ++b)
            amps.append(double(libvlc_audio_equalizer_get_amp_at_index(eq, b)));
        out.append(QVariantMap { { QStringLiteral("index"), int(i) },
                                 { QStringLiteral("name"), QString::fromUtf8(libvlc_audio_equalizer_get_preset_name(i)) },
                                 { QStringLiteral("bands"), amps },
                                 { QStringLiteral("preamp"), double(libvlc_audio_equalizer_get_preamp(eq)) } });
        libvlc_audio_equalizer_release(eq);
    }
    return out;
}

QVariantList VlcPlayer::equalizerBands() const
{
    QVariantList out;
    for (double b : m_eqBands)
        out.append(b);
    return out;
}

void VlcPlayer::setEqualizerEnabled(bool on)
{
    if (on == m_eqEnabled)
        return;
    m_eqEnabled = on;
    applyEqualizer();
    emit equalizerChanged();
}

void VlcPlayer::setEqualizerPreset(int index)
{
    libvlc_equalizer_t *eq = libvlc_audio_equalizer_new_from_preset(unsigned(index));
    if (!eq)
        return;
    for (int b = 0; b < m_eqBands.size(); ++b)
        m_eqBands[b] = libvlc_audio_equalizer_get_amp_at_index(eq, unsigned(b));
    m_eqPreamp = libvlc_audio_equalizer_get_preamp(eq);
    libvlc_audio_equalizer_release(eq);
    m_eqPreset = index;
    m_eqEnabled = true;
    applyEqualizer();
    emit equalizerChanged();
}

void VlcPlayer::setEqualizerBand(int band, double db)
{
    if (band < 0 || band >= m_eqBands.size())
        return;
    m_eqBands[band] = std::clamp(db, -20.0, 20.0);
    m_eqPreset = -1;
    m_eqEnabled = true;
    applyEqualizer();
    emit equalizerChanged();
}

void VlcPlayer::setEqualizerPreamp(double db)
{
    m_eqPreamp = std::clamp(db, -20.0, 20.0);
    m_eqPreset = -1;
    m_eqEnabled = true;
    applyEqualizer();
    emit equalizerChanged();
}

void VlcPlayer::applyEqualizer()
{
    if (!m_player)
        return;
    if (!m_eqEnabled) {
        libvlc_media_player_set_equalizer(m_player, nullptr);
        return;
    }
    libvlc_equalizer_t *eq = libvlc_audio_equalizer_new();
    if (!eq)
        return;
    libvlc_audio_equalizer_set_preamp(eq, float(m_eqPreamp));
    for (int b = 0; b < m_eqBands.size(); ++b)
        libvlc_audio_equalizer_set_amp_at_index(eq, float(m_eqBands.at(b)), unsigned(b));
    libvlc_media_player_set_equalizer(m_player, eq); // the player copies the settings
    libvlc_audio_equalizer_release(eq);
}

// ---- Picture adjustments, deinterlacing ------------------------------------------------------

QVariantMap VlcPlayer::adjust() const
{
    return { { QStringLiteral("enabled"), m_adjustEnabled }, { QStringLiteral("brightness"), m_brightness },
             { QStringLiteral("contrast"), m_contrast }, { QStringLiteral("saturation"), m_saturation },
             { QStringLiteral("hue"), m_hue }, { QStringLiteral("gamma"), m_gamma } };
}

void VlcPlayer::setAdjust(const QString &name, double value)
{
    if (name == QLatin1String("brightness"))
        m_brightness = std::clamp(value, 0.0, 2.0);
    else if (name == QLatin1String("contrast"))
        m_contrast = std::clamp(value, 0.0, 2.0);
    else if (name == QLatin1String("saturation"))
        m_saturation = std::clamp(value, 0.0, 3.0);
    else if (name == QLatin1String("hue"))
        m_hue = std::clamp(value, -180.0, 180.0);
    else if (name == QLatin1String("gamma"))
        m_gamma = std::clamp(value, 0.01, 10.0);
    else
        return;
    m_adjustEnabled = !(qFuzzyCompare(m_brightness, 1.0) && qFuzzyCompare(m_contrast, 1.0)
                        && qFuzzyCompare(m_saturation, 1.0) && qFuzzyIsNull(m_hue) && qFuzzyCompare(m_gamma, 1.0));
    applyAdjust();
    emit adjustChanged();
}

void VlcPlayer::resetAdjust()
{
    m_brightness = m_contrast = m_saturation = m_gamma = 1.0;
    m_hue = 0.0;
    m_adjustEnabled = false;
    applyAdjust();
    emit adjustChanged();
}

void VlcPlayer::applyAdjust()
{
    if (!m_player)
        return;
    libvlc_video_set_adjust_int(m_player, libvlc_adjust_Enable, m_adjustEnabled ? 1 : 0);
    if (!m_adjustEnabled)
        return;
    libvlc_video_set_adjust_float(m_player, libvlc_adjust_Brightness, float(m_brightness));
    libvlc_video_set_adjust_float(m_player, libvlc_adjust_Contrast, float(m_contrast));
    libvlc_video_set_adjust_float(m_player, libvlc_adjust_Saturation, float(m_saturation));
    libvlc_video_set_adjust_float(m_player, libvlc_adjust_Hue, float(m_hue));
    libvlc_video_set_adjust_float(m_player, libvlc_adjust_Gamma, float(m_gamma));
}

QStringList VlcPlayer::deinterlaceModes() const
{
    return { QString(), QStringLiteral("blend"), QStringLiteral("bob"), QStringLiteral("linear"),
             QStringLiteral("x"), QStringLiteral("yadif"), QStringLiteral("yadif2x"), QStringLiteral("phosphor"),
             QStringLiteral("ivtc") };
}

void VlcPlayer::setDeinterlace(const QString &mode)
{
    const QString m = deinterlaceModes().contains(mode) ? mode : QString();
    if (m == m_deinterlace)
        return;
    m_deinterlace = m;
    if (m_player)
        libvlc_video_set_deinterlace(m_player, m_deinterlace.isEmpty() ? nullptr : m_deinterlace.toUtf8().constData());
    emit deinterlaceChanged();
}

// Settings that live on the libVLC player: re-applied after an engine restart and when playback starts.
void VlcPlayer::applyEngineState()
{
    if (!m_player)
        return;
    if (m_rate != 1.0 && hasMedia())
        libvlc_media_player_set_rate(m_player, float(m_rate));
    applyEqualizer();
    applyAdjust();
    if (!m_deinterlace.isEmpty())
        libvlc_video_set_deinterlace(m_player, m_deinterlace.toUtf8().constData());
}

// ---- Media information -------------------------------------------------------------------

QVariantList VlcPlayer::mediaInfo() const
{
    QVariantList out;
    if (!m_player || !hasMedia())
        return out;
    libvlc_media_t *media = libvlc_media_player_get_media(m_player);
    if (!media)
        return out;

    const QString general = tr("General");
    auto meta = [&](libvlc_meta_t key, const QString &label) {
        if (char *v = libvlc_media_get_meta(media, key)) {
            const QString value = QString::fromUtf8(v);
            libvlc_free(v);
            if (!value.isEmpty() && !(key == libvlc_meta_Title && value == title()))
                out.append(entry(general, label, value));
        }
    };
    out.append(entry(general, tr("Title"), title()));
    meta(libvlc_meta_Title, tr("Embedded title"));
    meta(libvlc_meta_Artist, tr("Artist"));
    meta(libvlc_meta_Album, tr("Album"));
    meta(libvlc_meta_Date, tr("Date"));
    meta(libvlc_meta_Genre, tr("Genre"));
    if (m_length > 0)
        out.append(entry(general, tr("Duration"), vlcx::formatTime(m_length)));
    out.append(entry(general, tr("Location"), currentUrl().toDisplayString(QUrl::PreferLocalFile)));

    libvlc_media_track_t **tracks = nullptr;
    const unsigned count = libvlc_media_tracks_get(media, &tracks);
    int videoN = 0, audioN = 0, subN = 0;
    for (unsigned i = 0; i < count; ++i) {
        const libvlc_media_track_t *t = tracks[i];
        QString section;
        switch (t->i_type) {
        case libvlc_track_video: section = tr("Video %1").arg(++videoN); break;
        case libvlc_track_audio: section = tr("Audio %1").arg(++audioN); break;
        case libvlc_track_text: section = tr("Subtitles %1").arg(++subN); break;
        default: continue;
        }
        const char *desc = libvlc_media_get_codec_description(t->i_type, t->i_codec);
        out.append(entry(section, tr("Codec"),
                         QStringLiteral("%1 (%2)").arg(desc ? QString::fromUtf8(desc) : tr("Unknown"), fourcc(t->i_codec))));
        if (t->psz_language)
            out.append(entry(section, tr("Language"), QString::fromUtf8(t->psz_language)));
        if (t->psz_description)
            out.append(entry(section, tr("Description"), QString::fromUtf8(t->psz_description)));
        if (t->i_type == libvlc_track_video && t->video) {
            out.append(entry(section, tr("Resolution"), QStringLiteral("%1 × %2").arg(t->video->i_width).arg(t->video->i_height)));
            if (t->video->i_frame_rate_den)
                out.append(entry(section, tr("Frame rate"),
                                 QStringLiteral("%1 fps").arg(double(t->video->i_frame_rate_num) / t->video->i_frame_rate_den, 0, 'g', 4)));
        } else if (t->i_type == libvlc_track_audio && t->audio) {
            out.append(entry(section, tr("Channels"), QString::number(t->audio->i_channels)));
            out.append(entry(section, tr("Sample rate"), QStringLiteral("%1 Hz").arg(t->audio->i_rate)));
        }
        if (t->i_bitrate > 0)
            out.append(entry(section, tr("Bitrate"), QStringLiteral("%1 kb/s").arg(t->i_bitrate / 1000)));
    }
    if (tracks)
        libvlc_media_tracks_release(tracks, count);
    libvlc_media_release(media);
    return out;
}

// ---- Subtitle style (engine restart) ---------------------------------------------------------

QStringList VlcPlayer::styleArguments(const QVariantMap &style)
{
    QStringList args;
    auto rgb = [](const QVariant &v) { return QString::number(QColor(v.toString()).rgb() & 0xFFFFFF); };

    static const QHash<QString, int> sizes { { "auto", 0 }, { "smaller", 20 }, { "small", 18 },
                                             { "normal", 16 }, { "large", 12 }, { "larger", 6 } };
    const int px = style.value(QStringLiteral("fontSize")).toInt();
    if (px > 0)
        args << QStringLiteral("--freetype-fontsize=%1").arg(std::clamp(px, 6, 400));
    else if (sizes.contains(style.value(QStringLiteral("size")).toString()))
        args << QStringLiteral("--freetype-rel-fontsize=%1").arg(sizes.value(style.value(QStringLiteral("size")).toString()));

    if (QColor(style.value(QStringLiteral("color")).toString()).isValid())
        args << QStringLiteral("--freetype-color=") + rgb(style.value(QStringLiteral("color")));
    if (QColor(style.value(QStringLiteral("outlineColor")).toString()).isValid())
        args << QStringLiteral("--freetype-outline-color=") + rgb(style.value(QStringLiteral("outlineColor")));

    static const QHash<QString, int> outlines { { "none", 0 }, { "thin", 2 }, { "normal", 4 }, { "thick", 6 } };
    if (outlines.contains(style.value(QStringLiteral("outline")).toString()))
        args << QStringLiteral("--freetype-outline-thickness=%1").arg(outlines.value(style.value(QStringLiteral("outline")).toString()));

    const int bg = style.value(QStringLiteral("backgroundOpacity")).toInt();
    if (bg > 0) {
        args << QStringLiteral("--freetype-background-opacity=%1").arg(std::clamp(bg, 0, 255));
        args << QStringLiteral("--freetype-background-color=")
                + (QColor(style.value(QStringLiteral("backgroundColor")).toString()).isValid()
                       ? rgb(style.value(QStringLiteral("backgroundColor"))) : QStringLiteral("0"));
    }
    if (style.value(QStringLiteral("bold")).toBool())
        args << QStringLiteral("--freetype-bold");
    const QString font = style.value(QStringLiteral("font")).toString().trimmed();
    if (!font.isEmpty())
        args << QStringLiteral("--freetype-font=") + font;
    if (style.contains(QStringLiteral("margin")) && style.value(QStringLiteral("margin")).toInt() > 0)
        args << QStringLiteral("--sub-margin=%1").arg(style.value(QStringLiteral("margin")).toInt());
    return args;
}

void VlcPlayer::setSubtitleStyle(const QVariantMap &style)
{
    if (style == m_subStyle)
        return;
    m_subStyle = style;
    emit subtitleStyleChanged();
    restartEngine();
}

// libVLC 3 reads text-rendering options only when the engine starts, so a new style means a new
// engine. Position, tracks, pause state and every sidebar setting carry over.
void VlcPlayer::restartEngine()
{
    const bool hadMedia = hasMedia();
    m_restoreTime = m_time;
    m_restoreAudio = m_audioTrack;
    m_restoreSub = m_subtitleTrack;
    m_restorePaused = hadMedia && !m_playing;

    destroyEngine();
    setPlaying(false);
    createEngine();
    emit engineRestarted(); // VideoSurface re-attaches its callbacks (direct connection)

    if (hadMedia) {
        m_restoring = true;
        m_restoreIndex = m_index;
        playIndex(m_index);
    } else {
        m_restoreAudio = -1;
        m_restoreSub = -2;
    }
}

// ---- Presets ---------------------------------------------------------------------------------

QVariantMap VlcPlayer::captureSettings() const
{
    return {
        { QStringLiteral("rate"), m_rate },
        { QStringLiteral("subtitleDelay"), m_subtitleDelay },
        { QStringLiteral("audioDelay"), m_audioDelay },
        { QStringLiteral("audioLanguage"), m_prefAudioLang },
        { QStringLiteral("subtitleLanguage"), m_prefSubLang },
        { QStringLiteral("stereoMode"), m_stereoMode },
        { QStringLiteral("deinterlace"), m_deinterlace },
        { QStringLiteral("adjust"), adjust() },
        { QStringLiteral("equalizer"), QVariantMap { { QStringLiteral("enabled"), m_eqEnabled },
                                                     { QStringLiteral("preset"), m_eqPreset },
                                                     { QStringLiteral("preamp"), m_eqPreamp },
                                                     { QStringLiteral("bands"), equalizerBands() } } },
        { QStringLiteral("subtitleStyle"), m_subStyle },
    };
}

void VlcPlayer::applySettings(const QVariantMap &s)
{
    if (s.contains(QStringLiteral("rate")))
        setRate(s.value(QStringLiteral("rate")).toDouble());
    if (s.contains(QStringLiteral("subtitleDelay")))
        setSubtitleDelay(s.value(QStringLiteral("subtitleDelay")).toLongLong());
    if (s.contains(QStringLiteral("audioDelay")))
        setAudioDelay(s.value(QStringLiteral("audioDelay")).toLongLong());
    if (s.contains(QStringLiteral("audioLanguage")))
        setPreferredAudioLanguage(s.value(QStringLiteral("audioLanguage")).toString());
    if (s.contains(QStringLiteral("subtitleLanguage")))
        setPreferredSubtitleLanguage(s.value(QStringLiteral("subtitleLanguage")).toString());
    if (s.contains(QStringLiteral("stereoMode")))
        setStereoMode(s.value(QStringLiteral("stereoMode")).toInt());
    if (s.contains(QStringLiteral("deinterlace")))
        setDeinterlace(s.value(QStringLiteral("deinterlace")).toString());

    if (s.contains(QStringLiteral("adjust"))) {
        const QVariantMap a = s.value(QStringLiteral("adjust")).toMap();
        resetAdjust();
        for (const char *key : { "brightness", "contrast", "saturation", "hue", "gamma" })
            if (a.contains(QLatin1String(key)))
                setAdjust(QLatin1String(key), a.value(QLatin1String(key)).toDouble());
    }

    if (s.contains(QStringLiteral("equalizer"))) {
        const QVariantMap e = s.value(QStringLiteral("equalizer")).toMap();
        const QVariantList bands = e.value(QStringLiteral("bands")).toList();
        for (int b = 0; b < m_eqBands.size() && b < bands.size(); ++b)
            m_eqBands[b] = std::clamp(bands.at(b).toDouble(), -20.0, 20.0);
        m_eqPreamp = std::clamp(e.value(QStringLiteral("preamp")).toDouble(), -20.0, 20.0);
        m_eqPreset = e.value(QStringLiteral("preset"), -1).toInt();
        m_eqEnabled = e.value(QStringLiteral("enabled")).toBool();
        applyEqualizer();
        emit equalizerChanged();
    }

    if (s.contains(QStringLiteral("subtitleStyle")))
        setSubtitleStyle(s.value(QStringLiteral("subtitleStyle")).toMap()); // last: may restart the engine
}

// ---- Settings → Extensions ----------------------------------------------------------------------------

QVariantList VlcPlayer::availableModules() const
{
    QVariantList out;
    if (!m_instance)
        return out;
    auto take = [&out](libvlc_module_description_t *list, const QString &kind) {
        for (const libvlc_module_description_t *m = list; m; m = m->p_next)
            out.append(QVariantMap { { QStringLiteral("name"), QString::fromUtf8(m->psz_name) },
                                     { QStringLiteral("label"), QString::fromUtf8(m->psz_shortname ? m->psz_shortname : m->psz_name) },
                                     { QStringLiteral("kind"), kind } });
        if (list)
            libvlc_module_description_list_release(list);
    };
    take(libvlc_audio_filter_list_get(m_instance), QStringLiteral("audio"));
    take(libvlc_video_filter_list_get(m_instance), QStringLiteral("video"));
    return out;
}
