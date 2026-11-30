# VLCx roadmap

Phases 1–7 made VLCx a complete Linux player that installs like any other app. The next phases take it to new engines and new platforms. Each phase lists:
- what it delivers;
- how it fits the rules in [`guardrails/`](../guardrails/);
- what's known to be hard;
- how we know it's done.

Effort is given in "rounds", each about the size of one phase so far.

| Phase | Scope | Brief | Effort | Status |
|---|---|---|---|---|
| 1–6 | Player, menus, sidebar, queue and library, settings, seek bar and timeline | §2–§9 | — | ✅ 0.2–0.8 |
| 7 | Install on Linux; VLCx cone icon set; AppImage recipe | — | 1 | ✅ 0.9 |
| **0** | **Before going public:** licence, CI, trademark review, translations | — | 1 | next |
| **8** | **Music, Spotify-style:** playlists, artwork, album and artist pages, liked songs; **Spotify import** (Liked Songs, playlists) reconciled with local files; gaps in red with Play in Spotify / YouTube Music / choose a file / find in a store | §6 | 2 | ✅ 0.11 (real-account check by the owner pending) |
| 9 | libVLC 4 engine: GPU video, recording, native thumbnails | §2, §3 | 2 | planned |
| 10 | Flatpak (Flathub) and distribution packages | — | 1 | planned |
| 11 | **Windows** (then macOS) | — | 2 (+1) | started: build recipe 0.15 ([INSTALL_WINDOWS.md](../INSTALL_WINDOWS.md)), not yet built on Windows |
| 12 | **Android** (phones, tablets; TV later) | §10 | 3–4 | started: first port 0.15 ([INSTALL_ANDROID.md](../INSTALL_ANDROID.md)), not yet built or run on a device |
| 13 | **Web**: project site and VLCx Remote; in-browser player as research | — | 1–2 | planned |
| later | Onboarding, layout editor, profiles; OpenSubtitles (opt-in) | §4, §10 | 2 | planned |

---

## Phase 7 (done): install on Linux

- **`tools/install.sh`** builds a release and installs per user (`~/.local`, no sudo) or system-wide. It refreshes menu and icon caches and can uninstall. See [`INSTALL.md`](../INSTALL.md).
- **CMake install rules:**
  - the binary (QML compiled in);
  - `org.vlcx.VLCx.desktop`, with file types, *Open with* and an *Open the library* action;
  - AppStream metainfo;
  - hicolor icons from 16 to 512 px, plus scalable and symbolic SVGs.
- **The VLCx cone:** an original, flat, two-facet traffic cone (`tools/make-icons.py` → `resources/branding/`), used for the app icon, top bar, About, the window icon, Windows `.ico`, macOS `.icns`, web favicons and the Android adaptive icon.
- **`tools/package-appimage.sh`:** a portable AppImage with Qt, libVLC and VLC's plugins bundled. The recipe is written; it needs `linuxdeploy` to be built.
- **Not in this phase:**
  - the **libVLC 4 port** moves to phase 9, because no distribution ships libVLC 4 yet;
  - **Flatpak** moves to phase 10, because it needs libVLC built inside the Flatpak and a licence (phase 0).

---

## Phase 0: before going public

These block Flathub, the Microsoft Store, Google Play and F-Droid, so they come first.

1. **Choose VLCx's licence** (guardrails/07). Without one, stores and Flathub won't accept the app, and contributors can't know their rights.
   - **GPL-3.0-or-later** matches VLC's world and keeps forks open.
   - **MPL-2.0** or **Apache-2.0** if you want companies to be able to embed it.
   - Either works with the LGPL libVLC and Qt (dynamic linking).
2. **Trademark review.** "VLC" and the cone are VideoLAN trademarks. Before publishing builds:
   - write to VideoLAN (they run a public trademark page) about the name *VLCx* and the cone icon;
   - be ready to rename, or to switch to a non-cone mark. The icon generator makes the switch one script, and the app has one mark (`resources/branding/vlcx-64.png`) to replace.
3. **Continuous integration** (GitHub Actions, Ubuntu 24.04):
   - build;
   - `ctest`;
   - `tools/ui-check.sh` under Xvfb, keeping the screenshots as artefacts;
   - `appstreamcli validate` and `desktop-file-validate`.
4. **Translations:** every string already goes through `qsTr`.
   - Add `qt_add_translations`, a `.ts` file per language and a language setting.
   - Start with the languages VLC users ask for most (es, fr, de, pt-BR, ru, zh-CN, ja).
5. **Accessibility pass:** screen reader (Orca) through every surface, focus order, the Light theme's contrast for every accent (guardrails/07).

**Done when:** a `LICENSE` file exists, CI is green on every push, VideoLAN's answer is recorded in guardrails/07, and two translations ship.

---

## Phase 8: Music, Spotify-style, and Spotify import

**Goal:** Library → Music works like a streaming app's library, but on your own files, and your Spotify Liked Songs and playlists can be rebuilt from them.

**Music section:**
- a **Playlists** tab with artwork (a cover grid built from the songs' art);
- **Liked songs**: a ♥ on any song, plus its own list;
- **album pages** with a large cover, artist, year, song count and total length, *Play* and *Shuffle*;
- **artist pages** with what the files tell us: albums, songs, genres, years active, total time;
- playback uses the same queue, resume and presets as video.

**Spotify import** (Settings → Music → Spotify, or Music → Playlists → *Import from Spotify*):

1. **Connect.** A guided dialog explains what is read: your name, Liked Songs and playlists, **read only**, and that nothing else is sent. It then walks through Spotify's requirement that every app is registered:
   - create a free app at developer.spotify.com;
   - add the redirect URI `http://127.0.0.1:43827/callback` (shown with a copy button);
   - paste the app's *Client ID*.

   *Connect* opens Spotify's consent page in your browser (OAuth 2.0 with PKCE: no password, and no client secret, ever reaches VLCx). Spotify sends you back to VLCx's one-off local listener.
2. **Choose what to import:** Liked Songs and any of your playlists (with track counts).
3. **Choose where your music is:** the library's music folders, with *Add a music folder…*.
4. **Reconcile.** Each Spotify track is matched against the library's songs:
   - matching is by title, artist and duration (±3 s), tolerant of "feat.", "Remastered 2011", "- Live", accents and punctuation;
   - each track comes out *Found*, *Check* (a likely match you can confirm or reject) or *Missing*.
5. **The rebuilt playlist** keeps Spotify's order. **Missing tracks are shown in red**, each with:
   - **Play in Spotify** (opens the track in the Spotify app or web player);
   - **Play in YouTube Music** (opens a search for "artist – title");
   - **Choose the file…** (link a local file by hand; remembered);
   - **Find it in a store** (Bandcamp, Qobuz, 7digital or Amazon Music search links).

   Playing the playlist queues the found tracks in order. *Sync again* re-reads Spotify and re-matches, keeping your manual links.

**Not included: downloading** tracks from Spotify or YouTube. Their terms forbid it and it would copy copyrighted music. Use *Choose the file…* for music you own, or *Find it in a store* to buy it.

**Privacy (guardrails/07):**
- off until you connect;
- read-only scopes (`user-library-read`, `playlist-read-private`, `playlist-read-collaborative`);
- the refresh token is kept in `~/.local/share/VLCx/VLCx/spotify.json`, readable only by you (`0600`);
- *Disconnect* deletes it.
- Later: the system keyring via QtKeychain (`qtkeychain-qt6-dev`) when installed.

**Limits:**
- **Spotify's February 2026 Web API changes** (enforced 9 March 2026):
  - a development-mode app's owner needs Premium;
  - new apps have up to 5 users, each added under User Management;
  - playlist songs come from `/playlists/{id}/items`;
  - **only playlists you own or collaborate on can be read** (followed ones answer 403).

  VLCx handles all of this; see [`docs/spotify.md`](spotify.md). Bring-your-own Client ID keeps the 5-user cap per person, not per VLCx.
- Spotify's own "local files" in playlists carry no ID; they're matched by name like the rest.

**Done when:**
- a fake-Spotify end-to-end test (sign-in, import, reconcile) and the matcher's unit tests pass;
- the UI check covers connect, import, a red gap and its actions;
- a real account imports Liked Songs and a playlist (checked by the owner).

## Phase 9: libVLC 4 engine

libVLC 4 (VLC 4.0) brings what libVLC 3 can't do:

| libVLC 4 | Unlocks | Brief |
|---|---|---|
| `libvlc_video_set_output_callbacks` (OpenGL, Direct3D 11) | **Zero-copy GPU video:** 4K/HDR without a CPU copy per frame; lower power | §2 |
| `libvlc_media_player_record` | **Record** (the greyed-out item in the right-click menu) | §3 |
| `libvlc_media_thumbnail_request_by_time` | Faster, native seek-bar pictures and library thumbnails | §2, §6 |
| Track list API (`libvlc_media_player_get_tracklist`) | Simpler, event-driven track handling | §3 |
| Subtitle speed and duration while playing | The two disabled sliders in Sidebar → Subtitles | §5 |

**Approach** (guardrails/05 rule 1: only `src/engine/` sees libVLC):
1. **An engine seam.** Split `VlcPlayer.cpp` into API-neutral logic (queue, presets, OSD texts) and a small backend:
   - `VlcBackend3.cpp` for today's engine;
   - `VlcBackend4.cpp` for the new one;
   - chosen at configure time with `-DVLCX_LIBVLC=3|4`.
   `VideoSurface` gets a second path that hands libVLC an OpenGL context through Qt's RHI (`QSGRendererInterface`), keeping the CPU path as a fallback.
2. **A VLC 4 build** in a container (`packaging/vlc4/Containerfile`), because distributions don't ship it yet. CI runs every test against both engines.
3. **Feature flags in QML** (`player.canRecord`, `player.gpuVideo`) instead of version checks, so the UI greys out what the engine can't do.

**Hard parts:**
- VLC 4's API is still moving before 4.0 final;
- RHI on Vulkan or Metal needs a texture hand-off, not a shared GL context (start with OpenGL);
- HDR tone-mapping in the scene graph.

**Done when:**
- both engines pass `ctest` and the UI check;
- 4K 60 fps H.265 plays with less than half the CPU of the libVLC 3 path;
- *Record* works.

---

## Phase 10: Flatpak and distribution packages

- **Flathub** (`packaging/flatpak/org.vlcx.VLCx.yml`):
  - built on the `org.kde.Platform` 6.x runtime (it ships Qt 6 with QML);
  - **libVLC built inside the manifest** (VLC's own Flatpak shows the module list: ffmpeg, libass, libdvdnav, …);
  - permissions: `--filesystem=xdg-videos:ro`, `xdg-music:ro` and `xdg-pictures` (snapshots), plus the file chooser portal for anything else;
  - network for streams;
  - PulseAudio or PipeWire, and Wayland with X11 fallback.
  The library's folder watching works through the portal's document store.
- **Debian/Ubuntu `.deb`** via CPack: **done (0.13.0)**. `tools/package-deb.sh` → `dist/vlcx_<version>_amd64.deb`, dependencies from `dpkg-shlibdeps` plus the QML and VLC plugin packages. Next: a **PPA** (or GitHub release assets) so people don't have to build it.
- **Fedora** COPR spec, **Arch** AUR `PKGBUILD`.
- Needs phase 0's licence first.

**Done when:** `flatpak install flathub org.vlcx.VLCx` works, and the AppImage is built in CI on every release.

---

## Phase 11: Windows (then macOS)

**Stack:**
- Qt 6.5+ (MSVC 2022, 64-bit), via the Qt online installer or `aqtinstall` in CI;
- **libVLC from VideoLAN's official Windows build** (the `vlc-3.0.x-win64.7z` archive contains `sdk/include`, `sdk/lib`, `libvlc.dll`, `libvlccore.dll` and `plugins/`).

The code is already portable: Qt, standard C++, and the RV32 frame-callback renderer.

**Done in 0.15** (see [INSTALL_WINDOWS.md](../INSTALL_WINDOWS.md)):
- CMake finds libVLC through `VLC_SDK_DIR`; MSVC flags and the `ssize_t` gap are handled (`src/engine/LibVlc.h`).
- D-Bus is optional (`VLCX_DBUS`); one window works through a local pipe.
- The `.rc` file carries the icon and version details.
- Capture uses DirectShow.
- `tools/package-windows.ps1` builds, runs `windeployqt`, adds VLC's DLLs and plugins, and zips the folder.

What's left is below.

| Work | Detail |
|---|---|
| Build | CMake finds libVLC with `-DVLCX_LIBVLC_DIR=…` where there is no pkg-config. Fix GCC-only flags; `-Wall` becomes `/W4`. |
| Paths | `QStandardPaths` already maps to `%APPDATA%\VLCx` and `%LOCALAPPDATA%\VLCx`. Check every hard-coded `/` path (folder scan, snapshots, the default convert folder). |
| Package | `windeployqt --qmldir qml vlcx.exe`, plus VLC's DLLs and `plugins/`, then run `vlc-cache-gen` on them. |
| Installer | **WiX v4 MSI** (IT-friendly) or **Inno Setup**: Start-menu entry, *Open with*, optional file associations (opt-in, never hijacking), clean uninstall. Plus a portable ZIP. Later: `winget` manifest and the Microsoft Store (MSIX). |
| Windows touches | Media keys and the volume flyout through **System Media Transport Controls**; taskbar thumbnail buttons (⏮ ⏯ ⏭); dark title bar (`DwmSetWindowAttribute`); jump list for recent media; per-monitor high-DPI. |
| Icon | `resources/branding/vlcx.ico` (16–256 px) is ready; embed it with an `.rc` file. |
| Signing | An unsigned installer triggers SmartScreen warnings. Budget for a code-signing certificate, or use SignPath's free open-source programme. |
| CI | GitHub Actions `windows-2022`: build, `ctest`, and the UI check with the offscreen platform. |

**macOS** (one more round): libVLC from VLC.app (`Contents/MacOS/lib` and `plugins`), `macdeployqt`, the ready `vlcx.icns`, Universal (arm64 + x86_64), notarisation (Apple developer account), and media keys through `MPRemoteCommandCenter`.

**Done when:** a signed MSI installs, plays the demo library and passes the UI check on Windows 11.

---

## Phase 12: Android

**Done in 0.15** (see [INSTALL_ANDROID.md](../INSTALL_ANDROID.md)), with Qt for Android and the native `libvlc.so` from `libvlc-all` 3.7.x (`tools/fetch-libvlc-android.sh`):
- the manifest: permissions, *Open with*, `singleTask`, adaptive icon;
- libVLC loaded through Java first;
- runtime media permissions;
- `content://` files passed to libVLC as `fd://`;
- folders from the system picker mapped to real paths;
- OpenSL ES sound;
- video through the existing CPU frame path, as a first step.

Not done yet: the native video surface, MediaSession, touch layout and bottom sheets.

**Recommended approach: Qt for Android + libVLC's C API.** This reuses VLCx's C++ engine layer, models and much of the QML, rather than rewriting in Kotlin. A Kotlin app on top of VLC-Android's `libvlc-all` would duplicate the official VLC for Android, so it's the fallback only.

| Area | Plan |
|---|---|
| Engine | Link the native `libvlc.so` from the official **`org.videolan.android:libvlc-all`** AAR (Maven Central). The C API is the same; pass the Android context with `libvlc_media_player_set_android_context`. |
| Video | The CPU frame path is too slow on phones. Render into an Android `Surface` (libVLC's `AWindow`) placed behind a transparent Qt Quick window, or use a `SurfaceTexture` imported into the scene graph. **Start with a two-week spike** to choose between them; it decides feasibility. |
| UI | Same design language, touch-first:<br>• the bar's hit targets grow to 48 dp;<br>• right-click becomes long-press;<br>• the sidebar and menus become **bottom sheets**;<br>• swipe left or right to seek (with the seek-bar picture);<br>• swipe up or down on the right for volume, on the left for brightness (as VLC for Android does);<br>• double-tap a side to jump ±10 s;<br>• Back closes panels. |
| Platform | **MediaSession** (lock screen, notification, Bluetooth buttons); **picture-in-picture**; background audio service; the Storage Access Framework for library folders (scoped storage); share-to-VLCx intent. |
| Icon | `resources/branding/android/` has the adaptive foreground (108 dp with safe zone) and background. |
| Later | Android TV (D-pad focus: the keyboard work already helps), Chromecast (libVLC renderer discovery). |
| Stores | **F-Droid** (needs the FOSS licence from phase 0 and reproducible builds) and **Google Play** (needs a privacy policy, which is easy with no telemetry). |

**Hard parts:**
- video surface integration (the spike);
- the Qt for Android APK size (around 25 MB) plus libVLC (around 30 MB per ABI): ship ABI splits;
- the storage permissions model.

**Done when:** a phone plays local files and a network stream with gestures, keeps playing with the screen off, and shows lock-screen controls.

---

## Phase 13: Web

libVLC doesn't run in browsers in production. VLC.js, VideoLAN's WebAssembly port, is still experimental. So "VLCx on the web" is three different things, in this order:

1. **Project website** (small): a static page on GitHub Pages with screenshots from `preview/`, INSTALL instructions and downloads. The favicons, touch icon and web manifest are already in `resources/branding/web/`.
2. **VLCx Remote** (the useful one): desktop VLCx serves a small web app on the local network, so a phone browser can:
   - play, pause and seek (with the seek-bar pictures);
   - set volume, tracks and delays;
   - browse the library and queue things.

   It's built with Qt HttpServer and WebSockets, plus a small HTML/JS client in the same design. It follows guardrails/07:
   - **off by default**;
   - local network only;
   - paired with a one-time code shown on the TV;
   - no cloud.
3. **In-browser player (research):** a Qt for WebAssembly build of the QML UI with VLC.js, or with the browser's own media stack (HTML5 video and hls.js) for a cut-down "VLCx Lite". Worth a spike only once VLC.js matures. The browser route can't play everything VLC does (codecs, discs, SMB), which goes against the brief's promise, so it would ship clearly labelled as a preview.

**Done when (1 and 2):** the site is live, and a phone on the same Wi-Fi can pair with and control VLCx in under 30 seconds.

---

## Ideas: better than VLC and Spotify together

These are candidates after phase 8, each to pass the new-feature gate (guardrails/06). ★ marks what neither VLC nor Spotify does today.

**Music playback (libVLC strengths Spotify lacks):**
- ★ **Synced lyrics** from `.lrc` files and embedded tags, shown karaoke-style. This reuses the subtitle timeline (`SubtitleCues`) and lets you drag lines into sync.
- **Gapless playback and crossfade**: pre-roll the next song on a second libVLC player and fade between them, with album-aware "no crossfade inside an album".
- **ReplayGain** (track or album mode, `--audio-replay-gain-mode`) next to "Even out loud and quiet parts". An **EQ per genre or playlist**, reusing presets.
- **Lossless and hi-res** badges (FLAC/ALAC/WAV/DSD, bit depth and sample rate in Now playing), and output device per playlist (headphones or DAC).
- **Visualisations** in Now playing (VLC's spectrum and projectM modules).
- **Internet radio** directories (Icecast/SHOUTcast through VLC's discovery) and **podcasts** by RSS, with chapters, bookmarks and resume, which already work for long audio.
- **Cast** music to Chromecast and UPnP renderers (libVLC renderer discovery).

**Library intelligence (local, private):**
- ★ **Smart playlists**: rules on genre, year, rating, play count, last played and recently added, kept up to date.
- ★ **"Your year"** stats built from local history, never uploaded.
- **Library health**: duplicates (the matcher finds them), missing covers or tags, and an optional opt-in MusicBrainz/AcoustID lookup to fix tags.
- **Ratings and play counts**, with opt-in **scrobbling** to ListenBrainz or Last.fm.

**Spotify, within its rules:**
- ★ **Hybrid queue**: a rebuilt playlist plays your files through VLCx, and for each red gap **Spotify Connect** plays that one song on your Spotify app, then hands back. It needs Premium and the `user-modify-playback-state` scope. One playlist, no gaps, nothing downloaded.
- **Two-way likes:** ♥ in VLCx likes it on Spotify too (`user-library-modify`, opt-in).
- **Export:** push a VLCx playlist to Spotify as a new playlist (`playlist-modify-private`, opt-in), with local-only songs listed in the description.
- **Auto-sync** on start when a playlist's `snapshot_id` changed, with a "what changed" note (added and removed songs).
- **Artist pages:** Spotify's artist image when connected (opt-in), the files' tags otherwise.

**Out of bounds:** downloading or ripping from Spotify, YouTube or any service (terms and copyright), and recommendation features built on endpoints Spotify removed in 2024.

## Later: brief §10 and §4 leftovers

- **Onboarding:** first start offers the theme, accent and five key shortcuts, and can be skipped.
- **Layout editor:** drag buttons in and out of the control bar; **profiles** (Simple, VLC classic, Pro).
- **Subtitles from OpenSubtitles:** opt-in, with an explanation of what is sent. Plus folder-wide auto-match per episode (remembered).
- **DVD/Blu-ray menus and titles:** "⋯ → Open disc", and title navigation next to chapters.
