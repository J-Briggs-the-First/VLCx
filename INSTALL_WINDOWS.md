# Installing VLCx on Windows

VLCx runs on Windows 10 and 11 (64-bit) from the same code as on Linux. You build it once with Visual Studio. One script then puts `vlcx.exe` in a folder with everything it needs: Qt, the VLC engine and its plugins. Run it from that folder, or zip it and copy it to another PC. It doesn't touch an installed VLC; the two can live side by side.

> **Status: ⚠️ recipe ready, not yet built on Windows.** The code builds and its tests pass on Linux in the configuration Windows uses (no D-Bus; one window through a local socket instead). Nobody has run these steps on a Windows PC yet. If a step fails, the [troubleshooting](#troubleshooting) section covers the likely causes; please report anything else.

| | |
|---|---|
| **You need** | Windows 10 or 11, 64-bit; about 12 GB free for the tools, and 15 minutes to build |
| **You get** | `dist\VLCx-<version>-win64\vlcx.exe` and a `.zip` of that folder (about 200 MB) |

---

## 1. Install the tools (once)

1. **Visual Studio 2022 Community** (free) from [visualstudio.microsoft.com](https://visualstudio.microsoft.com/vs/community/), or just its *Build Tools*. In the installer, tick **Desktop development with C++**. That includes the compiler and CMake.
2. **Qt 6** from the [Qt online installer](https://www.qt.io/download-qt-installer-oss) (a free Qt account is needed). Under *Qt → Qt 6.8 (LTS)*, tick **MSVC 2022 64-bit**; nothing else is needed. It lands in a folder like `C:\Qt\6.8.3\msvc2022_64`. VLCx is developed on Qt 6.4; later 6.x releases should work.
3. **VLC 3 for Windows, 64-bit, as a .7z or .zip** (not the installer): from [download.videolan.org/pub/videolan/vlc/last/win64/](https://download.videolan.org/pub/videolan/vlc/last/win64/), take `vlc-3.0.<n>-win64.7z`. Unpack it, for example to `C:\vlc-3.0.21`. That folder holds:
   - `libvlc.dll` and `libvlccore.dll`, the engine;
   - `plugins\`, the codecs, formats and outputs;
   - `sdk\`, the headers and `libvlc.lib` that VLCx builds against.
4. **Git** from [git-scm.com](https://git-scm.com/download/win), to get the code.

## 2. Get the code

In **PowerShell**:

```powershell
git clone https://github.com/J-Briggs-the-First/VLCx.git
cd VLCx
```

## 3. Build it

Still in PowerShell, in the `VLCx` folder, with your two folders from step 1:

```powershell
powershell -ExecutionPolicy Bypass -File tools\package-windows.ps1 -Qt C:\Qt\6.8.3\msvc2022_64 -Vlc C:\vlc-3.0.21
```

The script ([tools/package-windows.ps1](tools/package-windows.ps1)) does four things:

1. Configures and builds a release `vlcx.exe` in `build-win\` with Visual Studio.
2. Copies it to `dist\VLCx-<version>-win64\`.
3. Runs Qt's `windeployqt`, which adds the Qt DLLs and the QML modules VLCx uses.
4. Adds `libvlc.dll`, `libvlccore.dll` and VLC's `plugins\` folder, then zips the lot.

## 4. Run it

Open `dist\VLCx-<version>-win64\` and double-click **vlcx.exe**. The window and taskbar show the VLCx cone.

- **A Start menu entry:** right-click `vlcx.exe` → *Show more options* → *Pin to Start*. Or put the folder somewhere permanent first, such as `C:\Program Files\VLCx`.
- **Open files with it:** right-click a song or video → *Open with* → *Choose another app* → *More apps* → *Look for another app on this PC* → pick `vlcx.exe`.
- **Another PC:** copy the `.zip`, unpack it anywhere, and run `vlcx.exe`. Nothing needs installing.
- **Update:** `git pull`, then run the script again.
- **Remove:** delete the folder. What VLCx keeps about you stays, in case you come back:
  - your library, presets and visualisations in `%APPDATA%\VLCx\VLCx`;
  - thumbnails and waveforms in `%LOCALAPPDATA%\VLCx\VLCx\cache`;
  - settings in the registry, under `HKEY_CURRENT_USER\Software\VLCx\VLCx`.

  Delete those too for a clean slate.

## What's different on Windows

| Feature | Windows |
|---|---|
| Playback, library, music, Spotify import, sidebar, settings, visualisations | Same as Linux |
| **One window** (opening a file while VLCx is open plays it there) | ✅ through a local pipe instead of D-Bus |
| **Capture device** | The default camera (DirectShow, with its microphone), instead of a list of Video4Linux devices |
| Desktop media controls, *One player at a time*, `vlcx --remote` | ❌ Not yet. They use Linux's D-Bus (MPRIS); the Windows equivalent (System Media Transport Controls) is on the [roadmap](docs/roadmap.md). The settings are hidden. |
| Visualisations folder | `%APPDATA%\VLCx\VLCx\visualisations`, plus `visualisations\` beside `vlcx.exe` ([docs/visualisations.md](docs/visualisations.md)) |

## Building by hand

If you'd rather not use the script, from a *Developer PowerShell for VS 2022*:

```powershell
cmake -S . -B build-win -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH=C:\Qt\6.8.3\msvc2022_64 -DVLC_SDK_DIR=C:\vlc-3.0.21\sdk
cmake --build build-win --config Release
```

```powershell
C:\Qt\6.8.3\msvc2022_64\bin\windeployqt.exe --release --qmldir qml build-win\Release\vlcx.exe
```

Then copy `libvlc.dll`, `libvlccore.dll` and `plugins\` from the VLC folder next to `build-win\Release\vlcx.exe`.

- **Tests:** leave out `-DVLCX_BUILD_TESTS=OFF` and run `ctest --test-dir build-win -C Release`. The tests make media with `ffmpeg`, which must be on your `PATH`, and Qt's and VLC's DLLs must be on it too.
- **MinGW instead of Visual Studio:** use Qt's *MinGW 64-bit* kit and `-G Ninja`. `VLC_SDK_DIR` then finds `libvlc.dll.a` instead of `libvlc.lib`.

## Troubleshooting

- **"No sdk\include\vlc\vlc.h"**: you unpacked the VLC *installer* or a 32-bit build. Get the `win64` `.7z` or `.zip`.
- **VLCx opens but nothing plays ("The VLC engine could not start")**: `plugins\` is missing next to `vlcx.exe`, or comes from a different VLC version than `libvlc.dll`. Copy both from the same VLC folder.
- **"The code execution cannot proceed because Qt6Core.dll was not found"**: `windeployqt` didn't run, or ran on another copy of `vlcx.exe`. Run it on the copy in the folder you start.
- **"module QtQuick.Shapes is not installed"** (or another QML module): run `windeployqt` with `--qmldir qml` from the VLCx source folder, so it sees every `import`.
- **Sound but no picture**: install the latest graphics driver. VLCx draws video through Qt Quick, which needs Direct3D 11. Setting the `QSG_RHI_BACKEND=opengl` environment variable is a fallback.
- **Windows SmartScreen warns about an unknown app**: `vlcx.exe` you built yourself isn't signed. Choose *More info → Run anyway*.
