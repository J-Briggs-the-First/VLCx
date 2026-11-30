<p align="center"><img src="resources/branding/vlcx.svg" width="112" alt="VLCx cone"></p>

# VLCx

**A modern interface for the VLC engine: everything VLC can do, easy to find.**

**Install it:** see [INSTALL.md](INSTALL.md). On Ubuntu 24.04 it's one package command, then `tools/install.sh`, and VLCx is in your applications menu.

VLCx is a new desktop front-end built on **libVLC**, the playback engine inside VLC media player. Because it uses VLC's own engine, it plays exactly what VLC plays. The difference is the interface: VLCx replaces VLC's dense menus and cockpit-style preferences with a quiet, modern UI that keeps VLC's personality (the orange accent, rectangular controls, and the play button on the left).

> VLCx is an independent project. It is **not affiliated with or endorsed by VideoLAN**. "VLC" and the cone logo are VideoLAN trademarks. VLCx's cone is Juxtopposed's redesign of it from her Figma file (see [guardrails/07](guardrails/07-legal-privacy-a11y.md#trademarks)).

## Where the idea comes from

The design follows **Juxtopposed's** video [*"I Redesigned VLC After 25 Years"*](https://www.youtube.com/watch?v=ERFeOgqk324) and her Figma file [**VLC Redesign**](https://www.figma.com/community/file/1691465999134370980), which is licensed [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). VLCx adapts that design. The Figma exports in [`assets/`](assets) are the visual reference, and [`docs/redesign-brief.md`](docs/redesign-brief.md) summarises every point the video makes.

The redesign in brief:

- **A quiet player:** one thin row at the bottom with a **thick seek bar** and a **cone-shaped volume** control. Bars hide while you watch and come back when you move the pointer near them, including in fullscreen.
- **Tracks one click away:** subtitle and audio buttons (with output device) on the right.
- **A sidebar instead of "Adjustments and Effects":** Playback, Video, Audio and Subtitles tabs with sliders, **per-show presets**, default track languages and a **subtitle timeline** for syncing.
- **Queue vs playlists**, and a real **library**: Home with continue watching, Videos, Music, Network, Playlists, Recent and Pins, all reachable without leaving the video.
- **Settings with words, not codes:** 12 categories, basics first and Advanced below, an ⓘ on every setting, an accent colour and Dark/Light/System themes.

### Relation to other attempts

[Hakone](https://github.com/hakone-org/hakone) implements the same design as a **fork of VLC 4**: it rewrites VLC's own Qt module and builds all of VLC with Meson. VLCx takes the other route: it is a **standalone app that links the libVLC your distro already ships**. The codebase stays small, the build uses distro packages only, and it is tracked by the [feature-parity matrix](guardrails/02-feature-parity.md) rather than by merging upstream.

## Status

**v0.15.0: a complete Linux player that installs as an Ubuntu package, with music like a streaming app, Spotify import, desktop media controls and visuals that follow the music. Windows and Android builds have recipes, not yet tried on those systems.** See the [progress preview](preview/README.md) for screenshots and what has been checked. It does:

- Open from the command line, by drag-and-drop, or with Ctrl+O. Several files form a simple queue (N/P).
- Play, pause, stop, seek, jump, volume and mute, with VLC's default hotkeys.
- Fullscreen, auto-hiding top and bottom bars, and Hide UI (Ctrl+\\).
- An on-screen message that names the shortcut you pressed.
- The redesigned control bar from `assets/Player.png`.
- **Track popup** (phase 1): audio, subtitle and video tracks; audio output device; *Add subtitle file…*; subtitle and audio delay. The bar's audio and subtitle buttons open it, and B, V, G/H and J/K work as in VLC.

- **Menus** (phase 2):
  - a right-click menu matching `right-click menu.png`, with speed, loop and shuffle, aspect ratio, crop and fill, stereo mode, snapshots, and track and device lists;
  - a single "⋯" menu that replaces VLC's menu bar.
- **Open media** as separate small dialogs: file, folder (queued in natural order), network stream, capture device, clipboard, recent media. Playlist links (M3U and similar) expand into the queue with their channel names.
- **Convert / save** (MP4 H.264, MKV H.265, MP3, FLAC, Ogg Vorbis) and **Stream to network** (HTTP). Both run in the background, on their own libVLC instance.

- **Media sidebar** (phase 3), opened with the bar's settings button or Ctrl+E:
  - **Playback:** speed slider, A→B loop, repeat and shuffle, sleep timer, media information.
  - **Video:** picture presets with live previews; brightness, contrast, saturation, hue and gamma; rotate and mirror; aspect and crop; deinterlacing.
  - **Audio:** preferred language, delay slider, equalizer (VLC's presets with curve previews, plus 10 bands), channel mode.
  - **Subtitles:** preferred language, delay slider, appearance with relative or precise size, colours, outline, background and position.
- **Presets per show:** save the sidebar's settings as a preset and tie it to a folder. Every episode in that folder, or its season folders, then starts with the right subtitles, delays and picture.

- **Queue and library** (phase 4):
  - **Queue panel:** drag to reorder, drop files, remove, save as playlist.
  - **Media library on SQLite:** add your video and music folders; VLCx scans them in the background. You get thumbnails taken with the VLC engine, folders you browse with an address bar, sort (including unwatched first), grid or list views, and search.
  - **Library pages:** Home with *Continue watching*, Recent, Playlists, saved Network streams, and pinned folders.
  - **Watch progress:** saved as you play, with a “Continue from 12:34?” prompt.
  - **Compact folder panel:** click the show name at the top to see every episode beside the video.

- **Music and network** (phase 4b):
  - **Music tabs:** Albums, Artists, Songs, Genres and Folders, with cover art from the files' tags.
  - **Now playing:** a view with big cover art for audio.
  - **On your network:** UPnP/DLNA media servers, Avahi-announced shares and SAP streams. Browse into them, or type an `smb://`, `sftp://`, `nfs://` or `ftp://` address.
  - **Automatic rescans:** the library rescans by itself when files in its folders change.

- **Settings and shortcuts** (phase 5):
  - **Settings window** (Ctrl+P): VLC's 13 categories in words, basics first and *Advanced options* below, an ⓘ on every setting, search across all pages, and reset per page. Covers Dark/Light/System themes, nine accent colours, jump lengths, the mouse wheel, resume behaviour, buffers, subtitle-file matching, snapshots, a diagnostics log and more.
  - **Privacy:** switch off watch history and recent media; clear history, recents and thumbnails.
  - **Keyboard shortcuts** (F1): every key can be changed. Conflicts are shown, not silently taken, and *Reset all* restores VLC's keys. Menus and tooltips show your keys.

- **Seek bar, bookmarks, chapters and timeline** (phase 6):
  - **Seek-bar pictures:** point at the seek bar to see a picture of that moment, its time and its chapter. Frames are made in the background by a second VLC engine and cached.
  - **Bookmarks:** Ctrl+B adds one instantly. They appear as ticks on the seek bar and in Sidebar → Playback, where you can jump to, rename or remove them.
  - **Chapters:** listed in the sidebar and the right-click menu, shown as gaps in the seek bar; Shift+N / Shift+P move between them (VLC's keys).
  - **Subtitle timeline** (Sidebar → Subtitles): each line of the subtitle file is drawn over the sound's waveform. Drag the strip to shift every line, or press *This line starts now* when you hear one begin.
  - **Sound waveform on the seek bar:** for music or for everything (Settings → Interface, or Sidebar → Playback); off by default.

- **Install and identity** (phase 7):
  - **Installs like any other app** ([INSTALL.md](INSTALL.md)): an applications-menu entry, *Open with* for video and music files, a `vlcx` command and a clean uninstall, without sudo.
  - **The cone:** Juxtopposed's redesigned cone from the Figma file, in VLC orange, made for every size and platform (app icon, favicon, Windows, macOS, Android). In the app it takes the accent colour.
  - **Portable AppImage** recipe (`tools/package-appimage.sh`).
- **One bar on top** (0.10): the top bar is the window's title bar, with minimise, maximise, fullscreen and close, as in `Player.png`. Drag it to move the window; this can be switched off in Settings. The play button and the seek handle are VLC orange.
- **Opening one file queues the rest of its folder** (top level only, natural order), so the next episode or song follows.
- **Keyboard shortcuts window** with groups, keycaps, *Find by key* and a *Changed* view.
- **Title bar:** a folder button; double-click maximises or restores. **↑/↓** change the volume. The pointer hides with the controls. **Screenshots** (Shift+S) of the video only go to Downloads/screenshots.

- **Music, streaming-app style, and Spotify import** (phase 8):
  - **Music tabs:** Albums, Artists, Songs, **Playlists**, **Liked**, Genres and Folders. Album and artist pages have a large cover, details (years, genres, song count, total time), *Play* and *Shuffle*. A ♥ on any song.
  - **Import from Spotify** (Music → Playlists, or Settings → Library): connect once (read only, sign-in in your browser), pick Liked Songs and playlists, and VLCx rebuilds them from **your own files**, in Spotify's order, matching by title, artist and length.
  - **Gaps in red**, each with *Play in Spotify*, *Play in YouTube Music*, *Choose the file…* and *Find it in a store*. Likely matches are amber, for you to confirm. Your choices survive re-syncs.
  - Nothing is downloaded from Spotify or YouTube (see guardrails/07).
- **Music that stays out of the way, and the desktop** (0.12):
  - **Playing music keeps you in the library**, with a now-playing strip. The full screen has an **aurora** that moves with the music, and Esc goes back.
  - **Shuffle** (a real one) and **repeat playlist / album / song** sit beside the play button.
  - **Big playlists are fast:** a 1,500-song import is matched in the background with a progress bar, songs start sooner (300 ms file buffer), and switching songs no longer stalls.
  - **Playlist tiles** can be renamed, given a new cover or reordered. Spotify's cover art is cached, and used for your files that have none.
  - **Desktop media controls (MPRIS):** media keys, the desktop's media panel, the lock screen and `playerctl`. `vlcx --remote play-pause|next|info|…` works from a terminal.
- **Visuals and an Ubuntu package** (0.13):
  - **Aurora**, taller and livelier: curtains reach most of the screen, loud passages stretch and quicken them, and each beat sends a bright pulse running along them.
  - **Playlist covers:** point at a playlist's cover and press the round ✎ *Change cover* in its middle. Choose a picture or one of its songs' album art. **Your VLCx cover and Spotify's are kept apart:** syncing never overwrites yours, and yours is never sent to Spotify.
  - **`.deb` package:** `tools/package-deb.sh`, then `sudo apt install ./dist/vlcx_*.deb` ([INSTALL.md](INSTALL.md)).
- **One at a time** (0.14):
  - **One player at a time:** when VLCx plays, Spotify and other players on the desktop pause; when one of them starts, VLCx pauses (Settings → General → Desktop). *Play in Spotify* and *YouTube Music* pause VLCx first.
  - **One window:** opening VLCx again, or opening a song with it, uses the window that's already open (`vlcx --new-instance` for a second one).
  - **Visualisation menu** on the now-playing screen, with the current one ticked.
  - A slimmer **now-playing line** above the bar: a small cover, then title, artist and album.
- **Flames, a visualisations folder, Windows and Android** (0.15):
  - **Two visualisations: Aurora and Flames.** Flames are blue flames burning up from the bottom of the screen, with smoke curling from their tips and embers rising. They burn behind a see-through control bar and keep burning when it hides. *Another world* and the separate blue fire on the bar are gone; Flames replaces both.
  - **The song steps aside:** with a visualisation, the cover (about a quarter of its old size), title, artist, album and genre sit in a small card at the lower left, just above the play bar.
  - **Add your own visualisations** as QML files in a visualisations folder. *Reload visualisations* in the ✦ menu picks them up without a restart ([docs/visualisations.md](docs/visualisations.md)).
  - **Windows** ([INSTALL_WINDOWS.md](INSTALL_WINDOWS.md)): `tools/package-windows.ps1` builds `vlcx.exe` with Visual Studio and gathers Qt and VLC beside it. Opening a second VLCx uses the open window, through a local pipe.
  - **Android** ([INSTALL_ANDROID.md](INSTALL_ANDROID.md)): an `.apk` built with Qt for Android and VideoLAN's libVLC for Android. It asks for music and video access, accepts *Open with*, reads `content://` files, and scans folders picked in Android's picker.

Recording needs libVLC 4. To play Windows (SMB) shares, also install `vlc-plugin-samba`.

## Tech stack

| Layer | Choice |
|---|---|
| UI | Qt 6 Qt Quick / QML (Controls, Dialogs, Shapes) |
| Logic | C++20 |
| Engine | libVLC 3.0 (distro package). libVLC 4 is planned. |
| Build | CMake ≥ 3.22 + Ninja |
| Tests | QtTest + CTest (offscreen) |

**Why this stack?**

- **QML** lets controls float over the video with GPU composition on both X11 and Wayland. It maps one-to-one onto the Figma design tokens, and it is the same technology VLC 4's own new interface uses.
- **C++** calls libVLC's C API directly, with no bindings layer.
- **libVLC** guarantees the same formats, protocols and filters as VLC.
- Everything comes from **Ubuntu 24.04 packages**, so there is nothing to vendor or build from source.

Video frames are decoded by libVLC into a buffer and drawn as a texture in the Qt Quick scene ([`src/engine/VideoSurface.cpp`](src/engine/VideoSurface.cpp)). With libVLC 4, this becomes a zero-copy GPU path behind the same QML API.

## Build and run (Linux)

To *use* VLCx, follow [INSTALL.md](INSTALL.md). This section is for working on it.

Tested on **Ubuntu 24.04** (Qt 6.4.2, libVLC 3.0.20) on X11.

### 1. Install dependencies

```bash
sudo apt-get install -y build-essential cmake ninja-build pkg-config ffmpeg qt6-base-dev libqt6sql6-sqlite qt6-declarative-dev qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-layouts qml6-module-qtquick-window qml6-module-qtquick-templates qml6-module-qtqml-workerscript qml6-module-qtquick-dialogs qml6-module-qtquick-shapes libvlc-dev vlc-plugin-base vlc-plugin-video-output
```

`vlc-plugin-video-output` is required, not optional. Without it, hardware-decoded video can't reach VLCx and you get audio only (see [troubleshooting](#troubleshooting)). A Snap or Flatpak install of VLC does **not** provide these system libraries.

### 2. Build

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
```

```bash
cmake --build build
```

### 3. Test

```bash
ctest --test-dir build --output-on-failure
```

This runs three tests:

- a unit test for time formatting;
- a smoke test that starts the app offscreen and fails on any QML warning;
- unit tests for picture geometry (aspect, crop, fill, anamorphic video), link detection and conversion settings;
- an integration test that drives the real libVLC through generated clips. It covers:
  - tracks, external subtitles and delays;
  - speed steps, loop and shuffle;
  - folder open and M3U expansion;
  - recent media;
  - real MP4 and MP3 conversions, checked with `ffprobe`;
  - a live HTTP stream, read back over a socket;
  - preferred languages, A→B loop, sleep timer, equalizer, picture adjustments, deinterlacing and media information;
  - a subtitle-style engine restart that keeps position, tracks, delay and EQ;
  - preset capture and apply.
- a library test that builds a media tree with ffmpeg. It covers scanning and rescans; browsing with natural order, breadcrumbs, filter and sort; folders outside the library; progress and resume through real playback; watched state; playlists, streams and pins; real thumbnails (a 320×240 JPEG) and music tags; Albums, Artists, Genres and Songs in track order; embedded cover art and now-playing tags; folder watching (files added and removed with no manual rescan); network browsing and discovery services; and queue editing.

  It is skipped if `ffmpeg` is missing.

### UI check (real input, screenshots)

```bash
tools/ui-check.sh
```

This builds a demo library, drives the app with real keyboard and mouse input (on a virtual X display when `xvfb` is installed, otherwise offscreen), and checks its state after each step. It writes screenshots to [`preview/screens`](preview/). The steps live in [`tools/ui-check.vxs`](tools/ui-check.vxs); any build can run its own script with `vlcx --ui-script <file>`.

### 4. Run

```bash
./build/vlcx path/to/video.mkv
```

You can pass several files to queue them, or run `./build/vlcx` alone and drop files on the window. To install it to `~/.local/bin`: `cmake --install build --prefix ~/.local`.

To make a test clip (needs `ffmpeg`):

```bash
ffmpeg -f lavfi -i testsrc2=size=1280x720:rate=30 -f lavfi -i sine=frequency=440 -t 20 -c:v libx264 -pix_fmt yuv420p -c:a aac build/test.mp4
```

### Keyboard

VLC's defaults are kept ([full table](guardrails/04-interaction-and-controls.md#hotkeys-vlc-defaults-are-the-contract)). Change any of them in the Keyboard shortcuts dialog (F1); these are the defaults:

| Key | Action |
|---|---|
| Space | Play / pause |
| S | Stop |
| N / P | Next / previous |
| F, double-click | Fullscreen (Esc to leave) |
| ← / → | Jump 10 s |
| Shift / Alt / Ctrl / Ctrl+Alt + ← → | Jump 3 s / 10 s / 1 min / 5 min |
| ↑ / ↓, Ctrl+↑ / Ctrl+↓, mouse wheel | Volume |
| M | Mute |
| B / V | Next audio / subtitle track |
| G / H | Subtitle delay −/+ 50 ms |
| J / K | Audio delay −/+ 50 ms |
| + / - / = | Faster / slower / normal speed |
| A / C | Next aspect ratio / crop |
| Shift+S | Screenshot of the video only (saved to Downloads/screenshots) |
| Ctrl+B | Add a bookmark (VLCx: VLC opens its bookmarks window) |
| Shift+N / Shift+P | Next / previous chapter |
| L / R | Loop mode / shuffle |
| Menu key, Shift+F10, right-click | Right-click menu |
| Ctrl+\\ | Hide or show the interface |
| Ctrl+O / Ctrl+F | Open files / folder |
| Ctrl+N / Ctrl+C / Ctrl+V | Network stream / capture device / open from clipboard |
| Ctrl+R / Ctrl+S | Convert / stream |
| Ctrl+E | Media sidebar (VLC's Adjustments and Effects) |
| Ctrl+L | Library |
| Ctrl+P | Settings (VLC's Preferences) |
| F1 | Keyboard shortcuts |
| Ctrl+Q | Quit |
| Media keys, `vlcx --remote …` | Play/pause, next, previous, stop, volume… from the desktop or a terminal |

### Developer options

| Option | Purpose |
|---|---|
| `--grab shot.png --grab-after 3000` | Save a screenshot of the window, then quit. With `QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software` this works without a display. |
| `--paused` | Pause as soon as playback starts. |
| `--add-to-library <folder>` (with `--music` for music) | Add a folder to the library and scan it. |
| `--ui-script <file>` (`--ui-out`, `--ui-demo`, `--ui-format`) | Drive the UI from a script of input steps and checks (see `tools/ui-check.vxs`). |
| `--panel <name>` | Open a surface after start, for screenshots: `audio`, `subtitles`, `video` (track popup), `context`, `more` (menus), `network`, `capture`, `convert`, `stream`, `about` (dialogs), `sidebar-playback`, `sidebar-video`, `sidebar-audio`, `sidebar-subtitles`, `queue`, `folder`, `library`, `library:<location>` (`videos`, `music`, `recent`, `playlists`, `network` or a folder path), or `snapshot`. |
| `--quit-after <ms>` | Quit after a delay. The exit code is 1 if QML logged warnings. |
| `VLCX_VLC_ARGS="--verbose=2"` | Extra libVLC options, for debugging. |
| `VLCX_MEDIA_OPTS=":option=value"` | Extra per-media libVLC options. |

### Troubleshooting

- **Audio but no picture; the log says "Failed to adapt decoder format to display":** install `vlc-plugin-video-output`. Ubuntu's libVLC decodes through VAAPI, and the converter that copies frames back to RAM is in that package.
- **"The VLC engine (libVLC) could not start":** install `vlc-plugin-base`. If plugins were installed by hand, run `sudo /usr/lib/x86_64-linux-gnu/vlc/vlc-cache-gen /usr/lib/x86_64-linux-gnu/vlc/plugins`.
- **Wayland:** this should work (the renderer does not depend on the windowing system) but has not been tested yet. To compare, force X11 with `QT_QPA_PLATFORM=xcb`.

## Repository layout

```
src/engine/   libVLC adapters: VlcPlayer (playback, queue, events, tags, chapters), VideoSurface (frames → Qt Quick),
              MediaConverter (convert / stream), NetworkBrowser (discovery, browsing), Waveform (sound peaks)
src/          main.cpp, AppUtils (clipboard, capture devices, paths)
src/presets/  PresetStore (presets.json, folder links)
src/settings/ AppSettings (schema, values, libVLC options), Hotkeys (remappable keys)
src/library/  Library (SQLite: folders, media, history, playlists, streams, pins, bookmarks), Thumbnailer (libVLC frame
              grabs), SeekPreview (seek-bar pictures)
src/models/   QueueModel, SubtitleCues (subtitle file timing for the timeline)
src/music/    TrackMatcher (local file ↔ Spotify track), SpotifyAccount (PKCE sign-in, read-only import)
src/visual/   Aurora, BlueFlames (the built-in visualisations), Visualisations (built-ins + the visualisations folder)
src/platform/ Mpris (D-Bus: MPRIS 2 and org.vlcx.VLCx), SingleInstance (one window), AndroidSupport
src/util/     small pure helpers (unit-tested)
qml/          Main.qml, Theme.qml (design tokens), Icons.qml, controls/, menus/, dialogs/, sidebar/, library/, queue/, settings/
tests/        QtTest suites run by ctest
guardrails/   the rules every change must follow
docs/         redesign brief, roadmap (docs/roadmap.md), visualisations.md (+ examples/) and design notes
resources/    branding/: the VLCx cone (SVG, PNG sizes, .ico, .icns, favicons, Android) from tools/make-icons.py
packaging/    linux/: desktop entry and AppStream metainfo; windows/: icon and version; android/: manifest and icons
tools/        install.sh, package-deb.sh, package-appimage.sh, package-windows.ps1, fetch-libvlc-android.sh,
              make-icons.py, ui-check.sh (+ .vxs)
changelog/    dated change logs
assets/       Figma reference exports (CC BY 4.0), not shipped
```

## Roadmap

The full plan, with approach, risks and "done when" for each phase, is in [docs/roadmap.md](docs/roadmap.md).

| Phase | Scope | Brief |
|---|---|---|
| 1 ✓ | Subtitle and audio track popups, audio output device | §3 |
| 2 ✓ | Right-click menu, "⋯" menu, Open/Convert/Stream dialogs | §3, §7 |
| 3 ✓ | Media sidebar (Playback, Video, Audio, Subtitles) and per-show presets | §5 |
| 4 ✓ | Queue panel, library (SQLite), Home and continue watching | §6 |
| 4b ✓ | Music by album / artist / genre, network discovery (UPnP, SMB), library file watching | §6 |
| 5 ✓ | Settings window (13 categories), keyboard-shortcuts dialog, accent and theme, privacy switches | §9 |
| 6 ✓ | Seek thumbnails, subtitle timeline, waveform, bookmarks and chapters | §2, §5, §8 |
| 7 ✓ | Install on Linux (menu entry, icons, uninstall), VLCx cone icon set, AppImage recipe | — |
| 0 | Before going public: licence, CI, trademark review with VideoLAN, translations | — |
| 8 ✓ | Music, Spotify-style (playlists, artwork, album and artist pages, liked songs) and Spotify import reconciled with local files | §6 |
| 9 | libVLC 4 engine: zero-copy GPU video, recording, native thumbnails | §2, §3 |
| 10 | Flatpak (Flathub) and distribution packages (.deb, COPR, AUR) | — |
| 11 | Windows (MSI, media keys, taskbar controls), then macOS | — |
| 12 | Android: Qt for Android + libVLC, touch gestures, bottom sheets, MediaSession | §10 |
| 13 | Web: project site, VLCx Remote (phone browser controls the desktop app); in-browser player as research | — |
| later | Onboarding, layout editor and profiles, OpenSubtitles (opt-in), disc menus | §4, §10 |

## Contributing

1. Read the [guardrails](guardrails/). They keep VLCx modern *and* still VLC:
   [principles](guardrails/01-product-principles.md) ·
   [feature parity](guardrails/02-feature-parity.md) ·
   [design system](guardrails/03-design-system.md) ·
   [interaction](guardrails/04-interaction-and-controls.md) ·
   [architecture](guardrails/05-architecture.md) ·
   [new-feature gate](guardrails/06-new-features-gate.md) ·
   [legal, privacy, a11y](guardrails/07-legal-privacy-a11y.md)
2. Run the tests before you send a change.
3. Record the change in [`changelog/`](changelog/), using `YYYY_MM_DD-brief-description.md`. Append to that day's file when the topic is similar ([rules](guardrails/05-architecture.md#changelog)).

## Credits and licence

- Design: "VLC Redesign" by **Juxtopposed**, CC BY 4.0, adapted.
- Engine: [libVLC](https://www.videolan.org/vlc/libvlc.html) by VideoLAN (LGPL-2.1-or-later), dynamically linked.
- UI toolkit: [Qt 6](https://www.qt.io/) (LGPL-3.0).
- VLCx's own licence has **not been chosen yet** (see [guardrails/07](guardrails/07-legal-privacy-a11y.md)).
