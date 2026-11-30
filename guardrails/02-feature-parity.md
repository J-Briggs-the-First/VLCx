# 02 — Feature parity matrix

This table tracks every VLC 3 user-facing feature and where it lives in VLCx. **Adding, moving or dropping a feature means editing this table in the same change.** Dropping a feature needs a written reason and an alternative route.

Status values: `done`, `partial`, `planned`, `n/a` (with reason).
"Brief" refers to sections of [`docs/redesign-brief.md`](../docs/redesign-brief.md).

## Playback core

| VLC feature | VLCx home | Brief | Status |
|---|---|---|---|
| Open file(s) from CLI or a drag-drop | Main window, drop anywhere | — | done |
| Open file dialog (Ctrl+O) | "⋯" menu → Open file; Ctrl+O | §7 | done |
| Open folder / network / capture / clipboard / recent | "⋯" and right-click → Open media; Ctrl+F/N/C/V | §7 | done |
| Open disc (DVD, Blu-ray, audio CD) | "⋯" → Open media → Disc | §7 | planned |
| Play/Pause, Stop, Prev/Next | Control bar (left), right-click menu, hotkeys | §2 | done |
| Seek bar with time and length | Thick seek bar in the bottom row; pictures, chapter names and bookmarks on hover; optional sound waveform | §2 | done (pictures and waveform 0.8.0) |
| Jumps (3 s / 10 s / 1 min / 5 min) | Hotkeys | §2 | done |
| Volume and mute | Cone volume, Ctrl+↑/↓, M | §2 | done |
| Fullscreen | Top bar, right (as in `Player.png`), F, double-click | §2 | done |
| Playback speed, faster/slower | Sidebar → Playback (slider and presets); right-click → Playback → Speed; `+` `-` `=` | §5 | done |
| Frame by frame (E) | Hotkey, right-click → Playback | §3 | planned |
| Loop / random | Repeat off / playlist / **album** / song and a true shuffle (every item once): bar buttons for music, queue panel, right-click → Playlist, sidebar; L / R | §6 | done (album repeat and Fisher-Yates shuffle 0.12.0) |
| Audio visualisations | Visualisation menu on the now-playing screen: Aurora, Flames, any QML scene from the visualisations folder (*Reload visualisations*), none. Follow loudness and beats from the waveform analysis | — | done (0.13.0; Flames and the folder 0.15.0); VLC's spectrum/goom/projectM visualisers are not offered |
| One instance (VLC: "Allow only one instance") | Always one window: a second launch or *Open with* hands its files to it (`org.vlcx.VLCx` on D-Bus; a local pipe on Windows; Android's `singleTask`); `--new-instance` for another. Plus *One player at a time* with other desktop players (Settings → General → Desktop) | — | done (0.14.0) |
| D-Bus / MPRIS control, remote | MPRIS 2 (media keys, desktop media panel, lock screen, `playerctl`) and `org.vlcx.VLCx`; `vlcx --remote <command>` | — | done (0.12.0) |
| A→B loop | Sidebar → Playback → Repeat | §5 | done |
| Reverse playback | Sidebar → Playback (shown disabled) | §5 | blocked: libVLC 3 cannot play most formats backwards |
| Sleep timer (minutes or end of item) | Sidebar → Playback | §5 | done |
| Snapshot (Shift+S) | Right-click → Video → Take snapshot; saved to Pictures/VLCx | §3 | done |
| Record (Shift+R) | Right-click menu (shown, disabled) | §3 | blocked: libVLC 3 has no record API; arrives with libVLC 4 |
| Resume where you left off | “Continue from 12:34?” right above the play button (15 s); Home → Continue watching | §6 | done |

## Tracks, subtitles, audio, video

| VLC feature | VLCx home | Brief | Status |
|---|---|---|---|
| Subtitle track select / cycle (V) | Subtitle button → track popup; V | §3 | done |
| Add subtitle file | Track popup → Add subtitle file… (folder/playlist scope and OpenSubtitles later) | §4 | partial (this file only) |
| Subtitle delay, speed, duration | Sidebar → Subtitles (±10 s slider + exact value, **timeline** to drag lines over the sound, "This line starts now"), track popup, G/H | §5 | partial: speed and duration factor can't be changed during playback in libVLC 3; the timeline needs a subtitle file |
| Subtitle font, size (relative or precise px), colours, outline, bold, background, position | Sidebar → Subtitles → Appearance (Apply restarts the engine in place) | §5 | done |
| Default subtitle / audio language | Sidebar → Subtitles / Audio → Preferred language; saved in presets | §5 | done |
| Presets per show | Sidebar → preset bar; tied to a folder and its sub-folders | §5 | done |
| Audio track select / cycle (B) | Audio button → track popup; B | §3 | done |
| Audio output device | Track popup → Audio → Output device | §3 | done |
| Audio delay (J/K) | Sidebar → Audio (±10 s slider), track popup, J/K | §5 | done |
| Stereo mode (stereo, reverse, left, right, Dolby) | Right-click → Audio → Stereo mode | §3 | done |
| Equaliser (VLC's presets with curve previews, preamp, 10 bands) | Sidebar → Audio | §5 | done |
| Compressor, spatialiser, normaliser | Sidebar → Audio → Advanced | §5 | planned (engine options) |
| Video track select | Track popup → Video tab | §3 | done |
| Picture adjust (brightness, contrast, saturation, hue, gamma) with preview presets | Sidebar → Video | §5 | done |
| Rotate, mirror | Sidebar → Video → Geometry | §5 | done |
| Deinterlace | Sidebar → Video → Deinterlacing | §5 | done |
| Other video filters (sharpen, denoise, logo…) | Sidebar → Video → Advanced | §5 | planned |
| Aspect ratio (A), crop (C), fill window | Right-click → Video; A / C | §3 | done |
| Zoom levels (Z) | Sidebar → Video | §5 | planned |

## Navigation and library

| VLC feature | VLCx home | Brief | Status |
|---|---|---|---|
| Playlist (play queue) | Queue panel (bar, right): drag to reorder, remove, add files, drop files, save as playlist; Play next / Add to queue everywhere | §6 | done |
| Open playlist files and URLs (.m3u/.m3u8/.pls/.xspf) | Any open route; entries replace the item in the queue, with their titles | §6 | done |
| Saved playlists | Library → Playlists (create, rename, delete, add from anywhere, remove items) | §6 | done |
| Media library | Library (Ctrl+L): Home, Videos, Music, Network, Playlists, Recent, Pins; thumbnails, progress, sort, views, search | §6 | done |
| (VLCx) Music like a streaming app | Music → Albums, Artists, Songs, **Playlists, Liked**, Genres, Folders; album and artist pages with Play/Shuffle; ♥ on songs | §6 | done (0.11.0) |
| (VLCx) Spotify import | Music → Playlists → Import from Spotify: Liked Songs and playlists rebuilt from local files; gaps in red with Play in Spotify / YouTube Music / choose a file / find in a store | — | done (0.11.0); real-account check by the owner pending |
| (VLCx) Playlist covers | Hover a cover → *Edit cover*: a picture, a song's album art, or Spotify's. VLCx's cover and Spotify's are independent; sync never replaces yours | — | done (0.13.0) |
| Music by album / artist / genre / song | Library → Music tabs: Albums (default), Artists, Songs, Genres, Folders; cover art; track order | §6 | done |
| Now playing for audio | Big cover art, title, artist, album; radio “now playing” song | §6 | done |
| Compact library beside the video | Click the show/folder name at the top | §6 | done |
| Saved network streams (incl. M3U channel lists) | Library → Network | §6 | done |
| Network discovery (UPnP/DLNA, Avahi/mDNS, SAP) and browsing | Library → Network → On your network; address box for smb:// sftp:// nfs:// ftp:// | §6 | done (SMB playback needs the optional `vlc-plugin-samba`) |
| Library follows changes on disk | Watches library folders, rescans after changes | §6 | done |
| Bookmarks (Ctrl+B dialog) | Ctrl+B adds one instantly; Sidebar → Playback → Bookmarks and chapters (jump, rename, remove); right-click → Playback → Bookmarks; ticks on the seek bar | §8 | done (0.8.0) |
| Chapters / titles | Chapters: Sidebar → Playback, right-click → Playback → Chapter, Shift+N / Shift+P, gaps on the seek bar. Titles (DVD) later | §8 | chapters done (0.8.0); titles planned |
| Media information / codec info | Sidebar → Playback → Media information | §5 | done |

## System

| VLC feature | VLCx home | Brief | Status |
|---|---|---|---|
| Preferences (simple + all) | Settings window (Ctrl+P): 13 categories, basics then Advanced, search | §9 | done (0.7.0) |
| Hotkeys editor | Own dialog (F1), "⋯" → Keyboard shortcuts, Settings → Controls | §9 | done (0.7.0) |
| Convert / Save | "⋯" → Convert / save (own dialog, 5 profiles); Ctrl+R | §7 | done |
| Stream | "⋯" → Stream to network (HTTP, MPEG-TS); Ctrl+S | §7 | done |
| Cast to Chromecast / renderers | "⋯" → Stream → device list | §7 | planned |
| Extensions, add-ons, skins | Settings → Extensions (lists the VLC modules; add-ons and Lua extensions planned) | §9 | in-progress |
| Interface customisation | Drag-and-drop layout editor, profiles | §10 | planned |
| Messages / log | Settings → General → Diagnostics (log file, level of detail) | §9 | done (0.7.0) |
| Minimal view / hide UI | Ctrl+\\ (VLCx), right-click → Hide UI | §3 | done |
| Recent media | "⋯" → Recent media (15, stored locally, clearable) | §6 | done |
| Menu bar (Media, Playback, Audio, Video, Subtitle, Tools, View, Help) | Replaced by "⋯" + right-click menu (brief §3) | §3 | done |
| OSD messages | Toast that shows the action and its shortcut | §8 | done |
