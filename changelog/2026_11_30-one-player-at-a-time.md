# 2026-11-30 — One player at a time, a visualisation menu, change-cover button, slimmer now-playing line

Changes from the owner's test of 0.13 (branch `feature/vlcx_spotify_integration`). They reported songs "all overlapping into each other", no way to change a playlist's cover, a "Hide Aurora" button that should be a choice of visualisations, and a now-playing line that was too big.

Version 0.14.0.

## What caused the overlapping songs

- **VLCx plays one song at a time.** Checked on this machine with a copy of the owner's real library (86,000 files, 6 Spotify playlists):
  - playing a rebuilt playlist and skipping a song opened **no second audio stream** from VLCx;
  - the waveform analysis behind the visuals writes a silent WAV file and opens no sound output at all.
- **The overlap came from outside VLCx.** The Spotify app was running alongside it, with its own audio stream. Several things made two players sound at once:
  - *Play in Spotify* and *YouTube Music* started the song elsewhere while VLCx kept playing;
  - Spotify then carried on with its own queue;
  - opening VLCx again started a second, separate player.
- **The menu still opened the old 0.12 copy** from `~/.local`, which shadows the new package. That's why "Hide Aurora" and the missing cover button were still there. INSTALL.md already says to run `tools/install.sh --uninstall` before installing the `.deb`.

## Added

- **One player at a time** (Settings → General → Desktop, on by default; `src/platform/Mpris`, `exclusive`):
  - when VLCx starts playing, every other MPRIS player on the desktop (Spotify, a browser, …) is asked to pause;
  - when one of them starts playing, VLCx pauses and says so ("Paused: Spotify started playing").
- **One window** (`src/platform/SingleInstance`):
  - The first VLCx owns `org.vlcx.VLCx` on the session bus.
  - Opening VLCx again, from the menu, *Open with* or a terminal, hands the files to the open window (`org.vlcx.VLCx.Instance.Open`), which plays them and comes to the front. The new process then exits.
  - `vlcx --new-instance` starts a separate one. UI checks and screenshots never hand over.
- **Visualisation menu** on the now-playing screen: "✦ Aurora ▾" at the top right opens a menu with:
  - *Aurora*, *Another world* and *None, just the cover*, with the current one ticked;
  - *Blue fire on the bar*.

  It replaces the button that cycled through the scenes. The setting is now called *Visualisation*.
- **Change cover in the middle of the cover** (`qml/library/CoverEditOverlay.qml`): pointing at a playlist's cover dims it and shows a round ✎ button.
  - On the playlist page's big cover, the button has a *Change cover* caption.
  - On the tiles in Music → Playlists it is smaller, with a tooltip.
  - Either one opens the cover dialog.

## Changed

- **Slimmer now-playing line** above the bar while music plays in the library:
  - 40 px tall instead of 60, with the cover at 24 px instead of 44;
  - the title, then artist · album, on one line to the right of the cover, lined up with the bar's first button;
  - a hairline that fades at both ends instead of a hard border.
- **Handing a song to Spotify or YouTube Music pauses VLCx first**: *Spotify*, *YouTube Music*, and *Open in Spotify* from the page menu.
- **The "Continue from 01:06?" prompt** now sits above the now-playing line instead of covering it.

## Fixed

- **A UI check step that failed on slow runs:** the 30-second demo clip could reach its end before the subtitle-delay keys, and the next item starts with no delay. The check now rewinds first.

## Checks

- **`tst_mpris`:**
  - `onePlayerAtATime`: a stand-in "Spotify" on its own bus connection is asked to pause when VLCx plays, VLCx pauses when it starts, and nothing happens when the setting is off;
  - `oneWindow`: a second VLCx can't take the name, and handing over a file makes the first one play it.
- **UI check:** 129 of 129 checks pass. New screenshots:
  - `49-visualisation-menu`;
  - `52-tile-change-cover` (clicking it opens the dialog);
  - `56-header-change-cover` (same).

  The rest are renumbered (50 another world, 51 blue fire, 53 tile menu, 54 cover dialog, 55 album).
- **All 6 test suites pass.**

## Files

- New:
  - `src/platform/SingleInstance.{h,cpp}`;
  - `qml/library/CoverEditOverlay.qml`;
  - this changelog.
- Changed:
  - `src/platform/Mpris.{h,cpp}`, `src/main.cpp`, `src/settings/AppSettings.cpp`;
  - `qml/Main.qml`, `qml/controls/{NowPlaying,NowPlayingStrip}.qml`;
  - `qml/library/{SpotifyPlaylistPage,MusicPlaylistsPage}.qml`;
  - `tests/tst_mpris.cpp`, `tests/CMakeLists.txt`;
  - `tools/ui-check.vxs`;
  - `CMakeLists.txt` (0.14.0), the metainfo;
  - `README.md`, `INSTALL.md`, `preview/README.md`;
  - `guardrails/02`, `04`, `05`;
  - `preview/screens/47–56`.
