# 2026-11-29 — Install on Linux, the VLCx cone, roadmap to Windows, Android and web (roadmap phase 7)

VLCx now installs like any other desktop app:
- one script builds and installs it;
- it appears in the applications menu with its own icon;
- file managers offer it under *Open with*;
- it uninstalls cleanly.

Its mark is now an original, modernised **orange traffic cone**, in keeping with VLC's identity. It comes in every size and format the next platforms need. The plans for those platforms are written up in `docs/roadmap.md`.

Version 0.9.0.

## Added

- **`INSTALL.md`**:
  - install on Ubuntu/Debian in three commands;
  - what goes where, system-wide or custom prefix, update, uninstall;
  - running without installing;
  - the portable AppImage;
  - package lists for Fedora, Arch and openSUSE (untested);
  - troubleshooting.
- **`tools/install.sh`**:
  - checks the Ubuntu/Debian packages and prints the `apt-get` line for missing ones (never runs it);
  - builds a release in `build-release/`, with tests off;
  - installs to `~/.local` (default, no sudo), `/usr/local` (`--system`) or `--prefix`;
  - refreshes the menu and icon caches;
  - `--uninstall` removes exactly what `install_manifest.txt` lists, keeping settings and library;
  - `--check` runs the package check only.
- **CMake install rules**:
  - the binary;
  - `org.vlcx.VLCx.desktop`;
  - AppStream metainfo;
  - hicolor PNGs 16–512 px, renamed to the app ID;
  - scalable and symbolic SVGs;
  - README and INSTALL in the doc folder.

  `VLCX_BUILD_TESTS` (on by default) lets packages skip the test suites.
- **`packaging/linux/org.vlcx.VLCx.desktop`**:
  - Media Player in AudioVideo/Player, with keywords;
  - common video, audio and playlist file types;
  - `%U`, so links open too;
  - an *Open the library* action.

  It passes `desktop-file-validate`.
- **`packaging/linux/org.vlcx.VLCx.metainfo.xml`**:
  - summary, description, homepage, bug tracker, screenshots from `preview/`, OARS rating, controls and releases 0.7–0.9.

  It passes `appstreamcli validate --pedantic`; the one note is the uppercase ID, the same as VLC's `org.videolan.VLC`.
- **`tools/package-appimage.sh`**:
  - builds with `cmake --install` into an AppDir;
  - bundles VLC's plugins and refreshes their cache;
  - points libVLC at them with an AppRun hook (`VLC_PLUGIN_PATH`);
  - bundles Qt, the QML imports and the plugins' libraries with linuxdeploy and its Qt plugin;
  - adds Wayland platform plugins when the host has them.

  **Not built here:** linuxdeploy isn't installed, and the script doesn't download tools.
- **The VLCx cone** (`tools/make-icons.py` → `resources/branding/`):
  - one geometry, written as SVG and rasterised with Pillow (8× supersampled);
  - an original, flat, two-facet cone with a rounded tip, two reflective bands and a slim dark base;
  - a one-band variant for 16–32 px;
  - a monochrome symbolic SVG.

  Outputs:
  - hicolor PNGs 16–1024 px;
  - `vlcx.ico` for Windows (16–256 px);
  - `vlcx.icns` for macOS;
  - web: `favicon.svg`, `favicon.ico`, `apple-touch-icon.png`, `icon-192.png`, `icon-512.png`, a maskable icon and `site.webmanifest`;
  - Android: an adaptive foreground with safe zone, background and round icon;
  - in-app PNGs for Qt, which has no SVG plugin here.
- **`docs/roadmap.md`**: the plan beyond this phase, each step with its approach, hard parts and "done when":
  - **phase 0, before going public:** licence, CI, a trademark review with VideoLAN, translations, accessibility;
  - **8:** libVLC 4 engine (zero-copy GPU video, recording, native thumbnails), behind an engine seam;
  - **9:** Flatpak and distribution packages;
  - **10: Windows** (VideoLAN's libVLC SDK, windeployqt, a WiX MSI, media keys and taskbar controls, signing), then macOS;
  - **11: Android** (Qt for Android with the official libVLC AAR, a video-surface spike first, gestures, bottom sheets, MediaSession, F-Droid and Play);
  - **12: Web**: project site, **VLCx Remote** (a phone browser controls the desktop app on the local network; off by default; paired with a code), and an in-browser player only as research, since libVLC has no production WebAssembly build.

## Changed

- **Top bar:** the orange "x" tile is now the cone (20 px).
- **About:** shows the cone at 64 px and a subtitle line. The trademark note now says the cone is VideoLAN's trademark and VLCx's cone is its own drawing.
- **The window and taskbar icon** is the cone (`QGuiApplication::setWindowIcon`).
- **README:**
  - the cone at the top and a pointer to INSTALL.md;
  - the status line and a phase-7 summary;
  - the repository layout (`resources/`, `packaging/`, `tools/`);
  - a roadmap table with phases 0 and 8–12, linked to `docs/roadmap.md`.
- **Guardrails:**
  - **03:** a new "App mark" section (geometry, colours, files per platform, generated only).
  - **05:** the layout, and a new "Packaging" section (one app ID, installs only through CMake, validators, scripts never download).
  - **07:** original cone artwork only; ask VideoLAN before any public release, and how to switch if they say no.
- **The UI check** gains section 14: the "⋯" menu, then About with the cone. It now has 79 checks.
- `.gitignore` adds `dist/`.

## Notes

- **Not done here:**
  - **the libVLC 4 port:** Ubuntu ships only libVLC 3.0.20; now phase 8;
  - **Flatpak:** needs libVLC built inside the Flatpak and a licence; now phase 9.
- **Tested here:**
  - an install into a throwaway prefix: the files are as listed, and the installed `vlcx` runs on its own and plays;
  - the desktop file validates after install, and the MIME cache picks up the types;
  - `--uninstall` removes everything it installed.

## Files

`INSTALL.md`, `docs/roadmap.md`, `tools/install.sh`, `tools/package-appimage.sh`, `tools/make-icons.py`, `resources/branding/**`, `packaging/linux/org.vlcx.VLCx.{desktop,metainfo.xml}`, `CMakeLists.txt`, `src/main.cpp`, `qml/controls/TopBar.qml`, `qml/dialogs/AboutDialog.qml`, `tools/ui-check.vxs`, `.gitignore`, `README.md`, `preview/README.md`, `guardrails/03`, `05`, `07`.
