#pragma once

// AndroidSupport - what VLCx needs from Android itself (INSTALL_ANDROID.md). On other systems these do
// nothing (or pass addresses through unchanged), so callers need no #ifdefs.
//
// - prepare(): loads libVLC through Java's System.loadLibrary, so its JNI_OnLoad runs (VLC's Android
//   parts find the Java VM that way), and asks for access to music and videos (Android 13+: the two
//   media permissions; older: storage).
// - launchUrls(): the file or address VLCx was opened with ("Open with" / "Share" from another app).
// - mrl(): an address libVLC can open. Android's file pickers hand out content:// addresses, which
//   libVLC 3 can't read; they are opened here and passed on as fd://<descriptor>.
// - folderPath(): a folder chosen in Android's picker (content://com.android.externalstorage.documents/
//   tree/primary%3AMusic) as the path the library can walk (/storage/emulated/0/Music). With the media
//   permissions, Android lets apps read music and videos there directly. Pure text, so it works (and is
//   tested) everywhere; other addresses come back as they are.

#include <QByteArray>
#include <QList>
#include <QUrl>

namespace AndroidSupport {
void prepare();
QList<QUrl> launchUrls();
QByteArray mrl(const QUrl &url);
QString folderPath(const QUrl &url);
}
