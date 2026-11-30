# 2026-11-30 — Flames, a visualisations folder, the song card, Windows and Android

The owner's requests after 0.14 (branch `feature/vlcx_spotify_integration`):
1. make the playing music at the bottom left smaller, spaced to the right, sitting gracefully above the play bar, with the art about 50 % smaller;
2. remove *Another world* and make the blue fire the second visualisation, *Flames*: ultra-realistic blue flames that burn and smoke upwards, even when the controls hide; leave room for more visualisations in a common folder that can be reloaded from the player;
3. an Android implementation with its own INSTALL_ANDROID.md;
4. a Windows implementation with its own INSTALL_WINDOWS.md.

Version 0.15.0.

## Added

- **Flames** (`src/visual/BlueFlames`, replacing `BlueFire`): a full-screen visualisation on the now-playing screen.
  - **Flames:** blue gas flames burning up from the window's bottom edge, in two sizes of tongue (big slow ones, small quick ones between) with a blue-white root.
  - **Smoke:** it rises from the tips in billows and thin curling wisps, lit blue from below and turning grey as it thins towards the top.
  - **Embers:** they fly up and cool on loud passages and beats.
  - **Glow:** a faint blue glow on the ground.
  - **It follows the music:** loudness raises the flames and thickens the smoke; a beat sends a flare and a burst of embers.
  - **Behind the bar:** the flames burn behind the control bar, which turns see-through over them, and keep burning when it hides.
  - **Cost:** drawn at 320 px wide and scaled up, about 5 ms a frame, the smoke at half resolution.
- **Visualisations folder** (`src/visual/Visualisations`, [docs/visualisations.md](../docs/visualisations.md)):
  - **What goes in it:** `Name.qml`, or a folder `Name/` with `main.qml`, plus an optional `.json` with a shown name and description. VLCx sets `level`, `playing`, `title`, `artist`, `album` and `art` when the scene declares them.
  - **Where it is:**
    - Linux: `~/.local/share/VLCx/VLCx/visualisations`, plus `/usr/share/vlcx/visualisations`;
    - Windows: `%APPDATA%\VLCx\VLCx\visualisations`, plus `visualisations\` beside `vlcx.exe`.
  - **In the ✦ menu:** they're listed after Aurora and Flames. *Reload visualisations* rescans the folders and loads fresh copies without a restart; *Open visualisations folder* creates the folder with a README.
  - **An example**, `docs/visualisations/examples/Starfield.qml`.
- **Windows build** ([INSTALL_WINDOWS.md](../INSTALL_WINDOWS.md)):
  - **CMake:** libVLC comes from VLC's own `sdk` folder (`VLC_SDK_DIR`), with MSVC options.
  - **`src/engine/LibVlc.h`**, the single way into `<vlc/vlc.h>`, supplies the `ssize_t` MSVC lacks.
  - **`packaging/windows/vlcx.rc`** gives the cone icon and version details.
  - **Capture** uses the default DirectShow camera.
  - **`tools/package-windows.ps1`** builds with Visual Studio, runs `windeployqt`, adds VLC's DLLs and plugins, and zips the folder.
- **Android build** ([INSTALL_ANDROID.md](../INSTALL_ANDROID.md)):
  - **`tools/fetch-libvlc-android.sh`** gets `libvlc.so` from VideoLAN's `libvlc-all` 3.7.8 `.aar` and adds the libVLC 3 headers.
  - **`packaging/android/`** holds the manifest (media and network permissions, *Open with* for audio, video and playlists, `singleTask`) and the adaptive cone icon.
  - **`src/platform/AndroidSupport`:**
    - loads libVLC through `System.loadLibrary` first;
    - asks for the media permissions;
    - takes the file VLCx was opened with;
    - passes `content://` files to libVLC as `fd://`;
    - maps folders from Android's picker (`…/tree/primary:Music`) to their real path for the library.
  - Sound goes through OpenSL ES.
- **One window without D-Bus:** on Windows (and Linux built with `-DVLCX_DBUS=OFF`), `SingleInstance` uses a per-user local socket (a named pipe on Windows): the first VLCx listens, and a second one hands over its files and exits. Android keeps one VLCx itself.

## Changed

- **The song steps aside for the scene.** With a visualisation, the now-playing screen shows the song as a small card at the lower left, just above the play bar:
  - the cover, about 96 px, a quarter of the old centred 360 px;
  - spaced to its right: the title, artist · album, and genre · year;
  - on a soft dark plate, so it reads over any scene.

  With *None, just the cover*, the cover stays large in the middle.
- **The now-playing screen reaches the window's bottom edge**, behind the control bar, so a scene can show there; the card keeps clear of the bar.
- **The ✦ menu:** Aurora, Flames, any from the folder, *None, just the cover*, then *Reload visualisations* and *Open visualisations folder*.
- **Settings → Interface → Visualisation:** *Aurora*, *Flames* or *None*. The separate *Blue fire on the bottom bar* switch is gone.
- **Settings carried over, once:** if the blue fire was on, the visualisation becomes Flames; *Another world* becomes Aurora. The old key is removed, so a later choice sticks.
- **D-Bus is optional** (CMake `VLCX_DBUS`, on for Linux). Elsewhere, `Mpris` still exists for QML but does nothing; *Media keys and desktop controls* and *One player at a time* are hidden; `--remote` explains it needs Linux.
- **CMake:** a shared `vlcx_platform` target for the app and tests. The `mpris` test is built only with D-Bus. Tests are off by default for Android.

## Removed

- **Another world** (`src/visual/OtherWorld`) and the blue fire on the bar.

## Fixed

- **A crash when quitting right after start, in Debug builds.** The library's background folder walk kept running while the app shut down. Quitting now stops the walk and waits for it. Found because `qml_smoke` quits after 1.5 s while scanning a real 86,000-file library.
- **The UI check showed no QML warnings in its log.** They were counted but filtered out; lines with `.qml:` are now shown.

## Checks

- **`tst_units`:**
  - `flamesFrames`:
    - louder means taller flames and thicker smoke;
    - blue, not orange;
    - the smoke thins out before the top;
    - it moves, and sparks show;
    - about 5 ms a frame.
  - `visualisationsFolder`:
    - single files and folders are found, and names come from `.json` or the file name;
    - the user's copy wins over the shared one;
    - reload finds new ones;
    - `ext:` ids can be saved as the setting, but not paths.
  - `settingsSceneFromOldAurora`: the one-time blue fire → Flames and Another world → Aurora moves.
  - `oneWindowLocalSocket` (runs in the no-D-Bus build): the second VLCx can't claim, hands over a file that the first queues, and the next one takes over once the first is gone.
  - `androidFolderPaths`: the picker's tree addresses for internal storage and SD cards become real paths; other addresses are left alone.
- **All 6 suites pass** in the normal build.
- **A Linux build with `-DVLCX_DBUS=OFF`** (the Windows code path) compiles and passes its 5 suites. `library` failed once in one run and passed on 5 reruns, so one of its timing-based checks is flaky.
- **UI check: 135 of 135, no QML warnings.** New screenshots:
  - `50-now-playing-flames`, with the see-through bar;
  - `51-flames-controls-hidden`;
  - `52-now-playing-from-folder` (the Star field example, loaded after a reload).

  `48` shows the new card. The later shots are renumbered (53–57).
- **Not checked:** nothing was compiled for Windows or Android (no MSVC, Qt for Windows or Android, SDK or NDK on this machine). The manifest and Android resources are well-formed XML. Both guides say so.

## Files

- New:
  - `src/visual/Visualisations.{h,cpp}`, `src/platform/AndroidSupport.{h,cpp}`, `src/engine/LibVlc.h`;
  - `packaging/windows/` (`vlcx.rc`, `vlcx.ico`), `packaging/android/` (manifest, `res/`);
  - `tools/package-windows.ps1`, `tools/fetch-libvlc-android.sh`;
  - `INSTALL_WINDOWS.md`, `INSTALL_ANDROID.md`;
  - `docs/visualisations.md`, `docs/visualisations/examples/Starfield.{qml,json}`;
  - this changelog.
- Renamed: `src/visual/BlueFire.*` → `BlueFlames.*` (rewritten).
- Removed: `src/visual/OtherWorld.*`.
- Changed:
  - `CMakeLists.txt` (0.15.0, platforms), `tests/CMakeLists.txt`, `tests/tst_units.cpp`;
  - `src/main.cpp`, `src/platform/{Mpris,SingleInstance}.*`, `src/settings/AppSettings.cpp`, `src/AppUtils.cpp`;
  - `src/library/Library.{h,cpp}`, `src/engine/*.cpp` and `src/library/Thumbnailer.cpp` (now including `LibVlc.h`);
  - `qml/Main.qml`, `qml/controls/NowPlaying.qml`, `qml/dialogs/CaptureDialog.qml`;
  - `tools/ui-check.{sh,vxs}`;
  - `README.md`, `INSTALL.md`, `docs/roadmap.md`, `preview/README.md`, `guardrails/02`, `04`, `05`, the metainfo, `.gitignore`;
  - `preview/screens/23`, `47–57`.
