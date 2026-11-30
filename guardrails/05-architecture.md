# 05 — Architecture and engineering

## Stack (Linux first)

| Layer | Choice | Why |
|---|---|---|
| UI | **Qt 6 QML / Qt Quick** (+ Controls, Dialogs) | GPU-composited, so controls can float over the video. Declarative, so the design system maps directly to it. Same family as VLC 4's own new UI, and it runs on X11 and Wayland. |
| App logic | **C++20** | Talks to the libVLC C API with no FFI layer, and has first-class Qt integration. |
| Engine | **libVLC 3.0.x** (Ubuntu `libvlc-dev` + `vlc-plugin-base` + `vlc-plugin-video-output`) | The real VLC engine, so VLCx plays exactly what VLC plays. |
| Build | **CMake ≥ 3.22 + Ninja**, `qt_add_qml_module` | Standard Qt 6 tooling, and every dependency comes from distro packages. |
| Tests | **QtTest + CTest** (offscreen platform) | Runs in CI without a display. |
| Packaging (later) | Flatpak (primary), AppImage | Bundles libVLC 3 or 4 and Qt for distros other than Ubuntu. |

## Layering rules

1. **Only `src/engine/` may include `<vlc/vlc.h>`.** QML and other C++ code use the `VlcPlayer` and `VideoSurface` adapters, which expose Qt properties, signals and invokables. This keeps a libVLC 4 port (which has a different API and GPU output callbacks) in one folder.
2. **libVLC events are cross-thread.** Callbacks run on VLC threads. Forward them with `QMetaObject::invokeMethod(…, Qt::QueuedConnection)` and never touch QObjects or QML directly from a VLC thread.
3. **Video rendering (libVLC 3):** `libvlc_video_set_format_callbacks` with `RV32` decodes into a CPU buffer under a mutex, then into a `QSGImageNode` texture. This works the same on X11 and Wayland and lets QML draw over the video. Upgrade path: libVLC 4 `libvlc_video_set_output_callbacks` (zero-copy OpenGL/Vulkan) behind the same `VideoSurface` API.
4. **No re-implementation** of decoding, demuxing, protocols, subtitle rendering, filters, the equaliser or discovery. If libVLC can do it, use libVLC. Where libVLC 3 has no API, VLCx uses VLC itself on a second instance: frames for thumbnails and seek-bar pictures (`Thumbnailer`), and stream output to WAV for waveforms (`Waveform`). The one exception is reading subtitle *timing* for the timeline (`SubtitleCues`: SRT, WebVTT, ASS), because libVLC 3 can't list subtitle lines. VLC still renders them.
5. **QML is presentation only.** Business state (queue, presets, library DB) lives in C++ models, `QAbstractListModel` subclasses, which are exposed to QML.
6. **Settings** go through one C++ facade, `AppSettings` (`src/settings/`, QSettings in `~/.config/VLCx/`). A new setting is one schema entry with a label, an ⓘ description in plain words, a default, its *advanced* flag and when it applies (`now`, `nextItem`, `restart`, `start`); the Settings window draws it from the schema. Settings that need libVLC instance options map in `engineArguments()` (a change restarts the engine in place), and per-item options in `mediaOptions()`. Everything else is a live binding to `AppSettings.values.<key>`. Never write to VLC's own `vlcrc`.
7. **Persistence:** the library, watch history and progress, playlists, streams and pins live in SQLite through `QtSql` (`~/.local/share/VLCx/VLCx/library.sqlite`). The schema is versioned with `PRAGMA user_version`, and migrations are the ordered `kMigrations` list in `src/library/Library.cpp`: append, never edit. Bookmarks are a table in the same database (schema v3). Presets are JSON (`presets.json`), recent media is in QSettings, and thumbnails are cached in `~/.cache/VLCx/VLCx/thumbnails/`, seek-bar pictures in `seek-previews/` and waveforms in `waveforms/` beside it. Only the GUI thread touches the database. The folder scan runs on a worker thread and hands its results back.
8. **Hardware decoding on libVLC 3.** Ubuntu's libVLC 3.0.20 decodes H.264/HEVC through ffmpeg's VAAPI path, even with `--avcodec-hw=none`. The copy-back converter (`vaapi/libvaapi_filters_plugin.so`) lives in **`vlc-plugin-video-output`**. Without that package, the frame-callback renderer fails with *"Failed to adapt decoder format to display"* and you get audio only. That package is therefore a hard runtime dependency.
9. **Debug hooks.** `VLCX_VLC_ARGS` passes extra libVLC options (for example `--verbose=2`). `VLCX_MEDIA_OPTS` adds per-media options (for example `:avcodec-hw=none`). These are for diagnosis only, never for shipping defaults.
10. **No vendored dependencies.** Ubuntu 24.04 packages are the baseline (Qt 6.4, libVLC 3.0.20). Do not use Qt features newer than 6.4 without a guard.
11. **One code base for Linux, Windows and Android** (INSTALL_WINDOWS.md, INSTALL_ANDROID.md).
    - libVLC comes in through the `VLCx::libvlc` target in `CMakeLists.txt`: pkg-config on Linux, `VLC_SDK_DIR` on Windows, `VLC_ANDROID_DIR` on Android.
    - Include it through `src/engine/LibVlc.h`, which supplies the `ssize_t` MSVC lacks.
    - D-Bus code sits behind `VLCX_HAVE_DBUS` (CMake option `VLCX_DBUS`, on for Linux). QML elements stay the same everywhere: `Mpris` exists on every platform and does nothing without a bus.
    - Android-only code lives in `src/platform/AndroidSupport`, with no-op versions elsewhere, so callers need no `#ifdef`.
    - **Before merging,** build Linux once with `-DVLCX_DBUS=OFF` (the Windows code path, including the local-socket single window that `tst_units` checks) as well as normally.

## Code style

- C++: `clang-format` (WebKit-based, 4 spaces, 120 columns). Use RAII wrappers for libVLC handles, and no raw `new` without an owning parent.
- QML: one component per file. Use `required property` for inputs, and no JavaScript business logic beyond small view helpers.
- User-visible strings: `qsTr()` / `tr()`.

## Repository layout

```
src/engine/      libVLC adapters (VlcPlayer, VideoSurface, MediaConverter, NetworkBrowser, Waveform)
src/             app entry, AppUtils; library/, settings/, models/, presets/, music/ (matcher, Spotify), visual/ (aurora, flames, the visualisations folder), platform/ (D-Bus, one window, Android), dev/ (UI scripts)
qml/             Main.qml, Theme.qml, controls/, menus/, dialogs/, sidebar/, library/, queue/, settings/
qml/Icons.qml    original icon path data (no image assets needed)
resources/       branding/: the VLCx cone, generated by tools/make-icons.py (never hand-edited)
packaging/       linux/: desktop entry, AppStream metainfo; windows/: icon and version resource; android/: manifest and launcher icons
tools/           install.sh, package-deb.sh, package-appimage.sh, make-icons.py, ui-check.sh/.vxs, fake-spotify.py (test stand-in)
tests/           QtTest suites (run by ctest)
guardrails/      these rules
docs/            redesign brief, roadmap and design notes
changelog/       dated change logs
assets/          Figma reference exports (CC BY 4.0), not shipped
```

## Packaging

- **One app ID everywhere:** `org.vlcx.VLCx`. It's in `src/main.cpp` (`setDesktopFileName`, which is also the Wayland app ID), `CMakeLists.txt` (`VLCX_APP_ID`), `packaging/linux/*` and, later, the Flatpak, Windows and Android manifests. Changing it means changing all of them in one commit.
- **Installs come from CMake** (`cmake --install`). Scripts (`tools/install.sh`, `tools/package-deb.sh` through CPack, `tools/package-appimage.sh`) wrap it and never copy files by themselves, so every package has the same layout.
- `packaging/linux/*.desktop` must pass `desktop-file-validate`, and the metainfo `appstreamcli validate`. Add a `<release>` entry for every version.
- Packaging scripts **never download** tools or libraries. They check for them and say where to get them (INSTALL.md).
- **The `.deb`'s dependencies:** `dpkg-shlibdeps` finds the libraries; QML modules, the SQLite driver and VLC plugins are loaded at run time, so they're listed by hand in `CMakeLists.txt` (CPack section). Adding a QML import or a needed VLC plugin means adding its package there.
- **Visuals** (`src/visual/`) are `QQuickItem`s drawn on the CPU at a small size (a few hundred pixels wide) into a `QSGImageNode` with linear filtering, at about 30 fps, **only while visible and playing**. A frame must stay well under 10 ms (`tst_units` checks each one). Static layers are drawn once per size, not per frame. They get loudness from the waveform analysis; nothing taps the audio output.
- **Heavy work never runs on the GUI thread.** Matching Spotify songs to files runs on a worker thread over a snapshot, and the database stays on the GUI thread. QML lists bind to the narrowest revision they need (`musicRevision`, not `revision`) and only query while visible: a hidden panel re-reading a 1,500-file folder on every song change froze the window. `VLCX_UI_TIMING=1` makes the UI check print each step's time and the longest stall.
- **One window** (`src/platform/SingleInstance`): the first VLCx owns `org.vlcx.VLCx` on the session bus; later launches call `org.vlcx.VLCx.Instance.Open(uris)` and exit. Checks and screenshots (`--ui-script`, `--grab`, `--quit-after`) never hand over. **One player at a time** lives in `Mpris` (`exclusive`): it pauses other `org.mpris.MediaPlayer2.*` names when VLCx plays and watches their `PropertiesChanged` to pause VLCx; it works even with MPRIS publishing switched off.
- **Desktop integration on Linux** is MPRIS 2 over D-Bus (`src/platform/Mpris`), on by default (Settings → General → Desktop). Tests and the UI check run it on a private bus (`dbus-run-session`), never on the user's.
- **Online services** (Spotify, later OpenSubtitles) live in `src/music/` and similar: one class per service, endpoints overridable by environment variable for tests, and a stand-in server in `tools/` that the tests and UI check use. No test, and no UI check, ever reaches a real service.
- Runtime files VLCx writes stay under the user's XDG folders (`~/.config/VLCx`, `~/.local/share/VLCx`, `~/.cache/VLCx`); uninstalling never deletes them.

## Changelog

- One file per **day and topic**: `changelog/YYYY_MM_DD-brief-description.md`, kebab-case, at most 5 words.
- Before you create a file, **append to an existing file from the same day if the topic is similar**. Fewer, fuller files beat many tiny ones.
- Each file uses this format:

  ```markdown
  # YYYY-MM-DD — Title

  One-paragraph summary of what changed and why.

  ## Added
  ## Changed
  ## Fixed            (only when relevant)
  ## Notes            (decisions, follow-ups, known issues)
  ## Files
  ```

## Check before merge

- [ ] `cmake --build build && ctest --test-dir build` passes.
- [ ] No `<vlc/vlc.h>` include outside `src/engine/` (use `engine/LibVlc.h`).
- [ ] Builds and passes `ctest` with `-DVLCX_DBUS=OFF` too.
- [ ] No QObject is touched from a libVLC callback thread.
- [ ] A changelog entry is added or appended.
