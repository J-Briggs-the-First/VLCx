# Installing VLCx

VLCx installs as an ordinary desktop app. It gets an entry in your applications menu with its cone icon, a `vlcx` command, and a place under *Open with* in your file manager. It doesn't touch an existing VLC installation; the two can live side by side.

| Platform | How | Status |
|---|---|---|
| **Ubuntu 24.04+** | [Build a `.deb` package and install it with apt](#install-the-deb-recommended) | ✅ tested (built, dependencies checked, installed in a dry run) |
| **Ubuntu 24.04+, Debian 13+** | [Install from source for your user](#1-install-on-ubuntu-or-debian) with `tools/install.sh` | ✅ tested |
| Fedora, Arch, openSUSE | [Same steps, other package names](#other-linux-distributions) | ⚠️ untested |
| Any recent Linux, no install | [Portable AppImage](#portable-appimage) you build once | ⚠️ recipe ready, not built here yet |
| **Windows 10/11** | [Build with Visual Studio](INSTALL_WINDOWS.md): `tools/package-windows.ps1` | ⚠️ recipe ready, not built on Windows yet |
| **Android 8+** | [Build an .apk with Qt for Android](INSTALL_ANDROID.md) | ⚠️ first port, not built or run on a device yet |
| Flatpak, macOS, web | Not yet; see the [roadmap](docs/roadmap.md) | 🗓️ planned |

---

## Install the .deb (recommended)

This builds VLCx into an ordinary Ubuntu package. apt then installs it **for everyone on the computer**, pulls in the VLC engine and Qt packages it needs, and can remove it cleanly. It appears in your applications menu as **VLCx**, with the cone icon.

**1. Install the build packages** (once): the `apt-get` line in [step 1 below](#step-1-install-the-packages-it-builds-against-and-runs-with), plus `dpkg-dev`:

```bash
sudo apt-get install -y dpkg-dev
```

**2. Get the code** ([step 2 below](#step-2-get-the-code)), then build the package:

```bash
tools/package-deb.sh
```

It builds a release version in `build-deb/` and writes `dist/vlcx_<version>_amd64.deb`.

**3. Install it:**

```bash
sudo apt install ./dist/vlcx_*_amd64.deb
```

(The `./` matters: it tells apt this is a file, not a package name.)

- **Update:** `git pull`, run `tools/package-deb.sh` again, and install the new `.deb` the same way.
- **Remove:** `sudo apt remove vlcx`. Your settings and library stay in your home folder.
- **Already installed with `tools/install.sh`?** Remove that copy first with `tools/install.sh --uninstall`, so the menu doesn't show VLCx twice.
- **Which Ubuntu:** build on the release you'll install on. A package built on 24.04 works on 24.04 and later.
- The package **depends** on `vlc-plugin-base`, `vlc-plugin-video-output`, the Qt 6 QML modules and `libqt6sql6-sqlite`. It **recommends** `vlc-plugin-samba` and `vlc-plugin-access-extra` (Windows shares and more network sources); apt installs those too unless you turn recommends off.

---

## 1. Install on Ubuntu or Debian

**What you need:** about 400 MB for the packages below and 2–3 minutes to build.

### Step 1: install the packages it builds against and runs with

```bash
sudo apt-get install -y build-essential cmake ninja-build pkg-config git qt6-base-dev libqt6sql6-sqlite qt6-declarative-dev qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-layouts qml6-module-qtquick-window qml6-module-qtquick-templates qml6-module-qtqml-workerscript qml6-module-qtquick-dialogs qml6-module-qtquick-shapes libvlc-dev vlc-plugin-base vlc-plugin-video-output
```

> **The VLC from the Snap Store or Flathub is not enough.** VLCx needs the system's libVLC (`libvlc-dev`, `vlc-plugin-base`). `vlc-plugin-video-output` is required too: without it you get sound but no picture.

### Step 2: get the code

```bash
git clone https://github.com/J-Briggs-the-First/VLCx.git
```

```bash
cd VLCx
```

### Step 3: build and install

```bash
tools/install.sh
```

This checks the packages (and prints the `apt-get` line for any that are missing), builds a release version in `build-release/`, and installs it **for your user only**. No `sudo` is needed. When it finishes, open **VLCx** from your applications menu.

### Run it

- **Menu:** search for "VLCx". The entry also has *Open the library* in its right-click menu.
- **Terminal:** `vlcx`, or `vlcx film.mkv` to play a file (several files form a queue; links work too: `vlcx https://…/stream.m3u8`).
- **File manager:** right-click a video or song → *Open with* → VLCx.
- **Already open?** Opening VLCx again, or opening a file with it, goes to the window that's already open (`vlcx --new-instance` starts a second one).

To make VLCx the default player for common formats:

```bash
xdg-mime default org.vlcx.VLCx.desktop video/mp4 video/x-matroska video/webm video/quicktime video/x-msvideo audio/mpeg audio/flac audio/ogg audio/mp4
```

(To go back, run the same command with `vlc.desktop` or your previous player's desktop file.)

### What gets installed, and where

With the default per-user install (`~/.local`):

| File | Purpose |
|---|---|
| `~/.local/bin/vlcx` | The app: one file, with the interface compiled in |
| `~/.local/share/applications/org.vlcx.VLCx.desktop` | Menu entry, *Open with*, file types |
| `~/.local/share/icons/hicolor/*/apps/org.vlcx.VLCx.*` | The cone icon, 16 px to 512 px, plus scalable and symbolic SVGs |
| `~/.local/share/metainfo/org.vlcx.VLCx.metainfo.xml` | Description for software centres |
| `~/.local/share/doc/VLCx/` | README and this guide |

What VLCx creates as you use it (kept when you uninstall or update):

| Folder | Contents |
|---|---|
| `~/.config/VLCx/` | Settings, keyboard shortcuts, recent media, window size |
| `~/.local/share/VLCx/VLCx/` | Library database (folders, watch history, playlists, bookmarks, liked songs, Spotify imports) and presets |
| `~/.local/share/VLCx/VLCx/spotify.json` | Only if you connect Spotify: your sign-in (refresh token), readable only by you. *Disconnect* deletes it |
| `~/.cache/VLCx/VLCx/` | Thumbnails, seek-bar pictures, waveforms (safe to delete; Settings → Privacy → Clear thumbnails) |
| `~/Downloads/screenshots/` | Screenshots (Shift+S): the video picture only. Change the folder in Settings → Video → Screenshots |

> If `vlcx` isn't found in a terminal, `~/.local/bin` isn't on your `PATH` yet. Log out and back in (Ubuntu adds it automatically once the folder exists), or run `~/.local/bin/vlcx`.

### Install for everyone on the computer

```bash
tools/install.sh --system
```

This installs to `/usr/local` and asks for your password for the copy step. `--prefix /opt/vlcx` installs anywhere else.

### Update

```bash
git pull && tools/install.sh
```

### Uninstall

```bash
tools/install.sh --uninstall
```

Add `--system` if you installed with `--system`. This removes exactly the files the install created; your settings and library stay. To remove those as well, delete `~/.config/VLCx`, `~/.local/share/VLCx` and `~/.cache/VLCx`.

---

## 2. Run without installing

For trying out a change, build and run from the source folder (also see the README's *Build and run*):

```bash
cmake -S . -B build -G Ninja && cmake --build build
```

```bash
./build/vlcx
```

---

## Portable AppImage

An AppImage is one file that runs on most Linux distributions without installing anything. It contains VLCx, Qt and the VLC engine with its plugins. It's handy for a USB stick or for a computer where you can't install packages.

**Build it** on Ubuntu 24.04, after step 1 above. You need two helper tools; download them from their official GitHub release pages and put them on your `PATH` (for example in `~/.local/bin`, then `chmod +x`):

- `linuxdeploy-x86_64.AppImage` from <https://github.com/linuxdeploy/linuxdeploy/releases> (*continuous*)
- `linuxdeploy-plugin-qt-x86_64.AppImage` from <https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases> (*continuous*)

```bash
tools/package-appimage.sh
```

The result is `dist/VLCx-<version>-x86_64.AppImage`. Run it with:

```bash
chmod +x dist/VLCx-*-x86_64.AppImage && ./dist/VLCx-*-x86_64.AppImage
```

Notes:
- The AppImage runs on distributions **as new as or newer than** the one it was built on (glibc). Built on Ubuntu 24.04, it needs a 2024-or-later distribution.
- It uses its own VLC plugins, never the computer's, so the VLC version is always the one it was tested with.
- To add it to your menu, use a tool such as *Gear Lever* or *AppImageLauncher*.
- **Status:** the recipe is written but has not been built on this project's machine yet (the helper tools weren't installed). Please report any library it misses.

---

## Other Linux distributions

The steps are the same (`tools/install.sh` skips its package check outside Debian/Ubuntu); only the package names differ. These lists are a starting point and **untested**:

| Distribution | Packages |
|---|---|
| **Fedora 40+** (VLC from [RPM Fusion](https://rpmfusion.org)) | `sudo dnf install gcc-c++ cmake ninja-build pkgconf qt6-qtbase-devel qt6-qtdeclarative-devel qt6-qtbase-sql vlc-devel vlc-plugins-base vlc-plugin-ffmpeg` |
| **Arch, Manjaro** | `sudo pacman -S --needed base-devel cmake ninja qt6-base qt6-declarative vlc` |
| **openSUSE Tumbleweed** (VLC from Packman) | `sudo zypper install gcc-c++ cmake ninja qt6-base-devel qt6-declarative-devel qt6-sql-sqlite vlc-devel` |

VLCx needs **Qt 6.4 or newer** and **libVLC 3.0**. libVLC 4 isn't supported yet ([roadmap](docs/roadmap.md), phase 9).

---

## Control VLCx from the desktop or a terminal

While VLCx runs, it appears in your desktop's media controls (GNOME's top bar, KDE's media widget, the lock screen), and media keys and headset buttons work. Under the hood this is the standard MPRIS 2 interface on D-Bus. It can be turned off in Settings → General → Desktop.

From a terminal:

```bash
vlcx --remote play-pause
```

The commands are `play`, `pause`, `play-pause`, `stop`, `next`, `previous`, `volume-up`, `volume-down`, `mute`, `jump <seconds>`, `bookmark`, `fullscreen`, `screenshot`, `raise`, `quit` and `info`. `info` prints the title, artist, album, position, volume and queue.

`playerctl` works too (`playerctl -p vlcx play-pause`), as does any MPRIS tool. The raw interface is `org.mpris.MediaPlayer2.vlcx` at `/org/mpris/MediaPlayer2`, plus `org.vlcx.VLCx` for VLCx's own commands:

```bash
busctl --user call org.mpris.MediaPlayer2.vlcx /org/mpris/MediaPlayer2 org.vlcx.VLCx Info
```

## Troubleshooting

| Problem | Fix |
|---|---|
| Sound but no picture; the log says *"Failed to adapt decoder format to display"* | `sudo apt-get install vlc-plugin-video-output` |
| *"The VLC engine (libVLC) could not start"* | `sudo apt-get install vlc-plugin-base`. If plugins were installed by hand, rebuild VLC's plugin cache: `sudo /usr/lib/x86_64-linux-gnu/vlc/vlc-cache-gen /usr/lib/x86_64-linux-gnu/vlc/plugins` |
| A grey window, or *"module QtQuick.… is not installed"* | One of the `qml6-module-…` packages is missing: run `tools/install.sh --check` |
| VLCx isn't in the menu right after installing | Some desktops refresh menus only at login. Log out and back in, or run `update-desktop-database ~/.local/share/applications` |
| The icon shows as a generic one | `gtk-update-icon-cache -f -t ~/.local/share/icons/hicolor`, then reopen the menu |
| Something else | Settings → General → Diagnostics → *Save a log*, try again, and attach the log to an issue |
