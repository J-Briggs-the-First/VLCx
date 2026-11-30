# Installing VLCx on Android

VLCx for Android is the same app as on the desktop, built with Qt for Android and VideoLAN's libVLC for Android. It plays music and videos from the device, network streams, and files you open with it from other apps. You build an `.apk` on a Linux computer (Ubuntu 24.04 here) and install it on a phone or tablet over USB.

> **Status: ⚠️ first port. The recipe is ready, but it hasn't been built or run on a device yet.**
> - **Checked here:** the code builds and its tests pass on Linux; the Android project files are valid XML.
> - **Not checked here:** this machine has no Android SDK, NDK or Qt for Android, so nothing Android-specific has been compiled or run.
> - **The layout is the desktop one.** It works best on a **tablet or a phone held sideways**. A phone layout is on the [roadmap](docs/roadmap.md).
>
> Please report what happens on your device.

| | |
|---|---|
| **You need** | A Linux computer with about 15 GB free; an Android 8.0 or later device (ARM 64-bit, which is nearly every phone since 2017) and a USB cable |
| **You get** | An `.apk` you install with `adb`, which also shows up as *VLCx* in the app drawer |

---

## 1. Install the tools (once)

### Java, the Android SDK and the NDK

1. **Java 17:**

   ```bash
   sudo apt-get install -y openjdk-17-jdk unzip curl
   ```
2. **Android Studio** from [developer.android.com/studio](https://developer.android.com/studio). Unpack it and run `bin/studio.sh`. Then open *More actions → SDK Manager*:
   - **SDK Platforms:** tick *Android 14 (API 34)*.
   - **SDK Tools:** tick *Android SDK Build-Tools*, *NDK (Side by side)* **26.1.10909125**, *Android SDK Command-line Tools* and *Android SDK Platform-Tools*. Tick *Show Package Details* to choose the NDK version.

   The SDK lands in `~/Android/Sdk`.

   Qt names the NDK it needs. For Qt 6.8 that's r26b, which is 26.1.10909125.

### Qt for Android

3. **Qt 6.8 (LTS)** from the [Qt online installer](https://www.qt.io/download-qt-installer-oss) (a free Qt account is needed). Under *Qt → Qt 6.8.x*, tick both of these, from the same 6.8.x:
   - **Android** (with *Android ARM64-v8a*);
   - **Desktop gcc 64-bit**: Qt for Android uses its build tools.

   They land in `~/Qt/6.8.3/android_arm64_v8a` and `~/Qt/6.8.3/gcc_64`.

### libVLC's headers

4. **The libVLC 3 headers.** They're the same on every system, so the desktop package provides them:

   ```bash
   sudo apt-get install -y libvlc-dev
   ```

## 2. Get the code and libVLC for Android

```bash
git clone https://github.com/J-Briggs-the-First/VLCx.git
cd VLCx
```

```bash
tools/fetch-libvlc-android.sh
```

The script ([tools/fetch-libvlc-android.sh](tools/fetch-libvlc-android.sh)) downloads VideoLAN's **libvlc-all 3.7.8** `.aar` from Maven Central (about 80 MB, LGPL 2.1). It keeps the engine (`jni/<abi>/libvlc.so`), adds the headers from step 4, and puts the result in `third_party/libvlc-android/`. That folder isn't kept in Git. To use another 3.x release, set `LIBVLC_ANDROID_VERSION=3.x.y` before running it. The 4.0 "eap" releases are VLC 4, which VLCx doesn't use yet.

## 3. Build the .apk

Use your own Qt, SDK and NDK paths:

```bash
~/Qt/6.8.3/android_arm64_v8a/bin/qt-cmake -S . -B build-android -G Ninja -DCMAKE_BUILD_TYPE=Release -DQT_HOST_PATH=$HOME/Qt/6.8.3/gcc_64 -DANDROID_SDK_ROOT=$HOME/Android/Sdk -DANDROID_NDK_ROOT=$HOME/Android/Sdk/ndk/26.1.10909125 -DVLC_ANDROID_DIR=$PWD/third_party/libvlc-android
```

```bash
cmake --build build-android --target apk
```

The `.apk` is `build-android/android-build/build/outputs/apk/debug/android-build-debug.apk` (it is signed with a debug key, which is fine for your own devices).

What the build does:

- Builds VLCx as `libvlcx_arm64-v8a.so`. The QML is compiled in, as on the desktop. Tests are off by default for Android; they run on the build computer.
- Puts `libvlc.so` into the `.apk` beside it.
- Uses [packaging/android/AndroidManifest.xml](packaging/android/AndroidManifest.xml) for:
  - the permissions: music and videos, plus network;
  - *Open with VLCx* for audio, video and playlists;
  - the cone icon.

## 4. Install it on your device

1. On the device, turn on **Developer options** (*Settings → About phone*, tap *Build number* seven times), then **USB debugging** in *Settings → System → Developer options*.
2. Connect it by USB and accept the "Allow USB debugging?" prompt.
3. Install:

   ```bash
   ~/Android/Sdk/platform-tools/adb install -r build-android/android-build/build/outputs/apk/debug/android-build-debug.apk
   ```

Open **VLCx** from the app drawer. The first time, Android asks whether VLCx may see your **music and audio** and your **photos and videos**. Allow both, so the library can find your files.

- **Update:** `git pull`, build again, and install with the same `adb install -r` line. Your library and settings stay.
- **Remove:** long-press the icon → *Uninstall*, or run `adb uninstall org.vlcx.VLCx`.
- **Logs** (for reporting a problem): `adb logcat -s VLCx:* libvlc:* Qt:*`.

## What's different on Android

| Feature | Android |
|---|---|
| Playback, library, music, playlists, sidebar, settings, visualisations | Same as on the desktop |
| **Opening files** | *Open file* uses Android's picker. VLCx reads what it returns (`content://` addresses) and passes it to libVLC as `fd://`. *Open with → VLCx* from a file manager works the same way. |
| **Sound** | OpenSL ES. Decoding is done in software, not by the phone's hardware decoders yet, so long 4K videos may stutter or use more battery. |
| **Adding folders to the library** | *Add folder* opens Android's folder picker. VLCx turns your choice into its real path (for example *Music* → `/storage/emulated/0/Music`, or an SD card's `/storage/<card>/…`) and scans it there. |
| **One window** | Android keeps a single VLCx itself (`singleTask`) |
| Desktop media controls, *One player at a time*, `--remote`, capture devices | ❌ Not on Android. A media notification and lock-screen controls are on the [roadmap](docs/roadmap.md). |
| Spotify import | Untested on Android. Signing in opens the browser and comes back to VLCx on a local address, which some browsers may block. |
| Visualisations folder | It's inside VLCx's private storage, where other apps can't put files, so for now only the built-in Aurora and Flames are available. |

## Troubleshooting

- **"Set VLC_ANDROID_DIR to a folder with include/vlc/vlc.h and jni/arm64-v8a/libvlc.so"**: run `tools/fetch-libvlc-android.sh` first, and pass its folder as shown in step 3.
- **"Could not find Qt6HostInfo" or "QT_HOST_PATH"**: install *Desktop gcc 64-bit* from the same Qt 6.8.x as *Android*, and pass it as `QT_HOST_PATH`.
- **"Android NDK … not supported"**: install the NDK version your Qt release names (Qt 6.8 → r26b, 26.1.10909125) and pass it as `ANDROID_NDK_ROOT`.
- **VLCx opens but says "The VLC engine could not start"**: `libvlc.so` didn't make it into the `.apk`. Check with `unzip -l <apk> | grep libvlc`; it should be under `lib/arm64-v8a/`.
- **Sound but no picture, or the app closes when a video starts**: send the output of `adb logcat` from that moment. Video goes through VLCx's own surface (the same path as on the desktop), which is the part most likely to need work on Android.
- **The library stays empty**: VLCx was denied the media permissions. Allow them in *Settings → Apps → VLCx → Permissions*, then reopen VLCx.
