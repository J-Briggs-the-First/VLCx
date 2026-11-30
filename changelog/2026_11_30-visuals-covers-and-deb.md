# 2026-11-30 — Visuals that follow the music, independent playlist covers, Ubuntu package

The owner's second round on branch `feature/vlcx_spotify_integration`, after desktop media controls (MPRIS) checked out well. Requests: a better aurora (reach and response to the music), a hyper-realistic blue fire on the bottom bar as an option, a full-screen "other world" scene, an installable Ubuntu package, editing playlist covers from the cover itself, and VLCx's and Spotify's covers kept independent.

Version 0.13.0.

## Added

- **Another world** (`src/visual/OtherWorld`): a full-screen now-playing scene.
  - What's in it:
    - a violet sky with a teal glow at the horizon, a drifting nebula and 420 twinkling stars;
    - a huge ringed gas giant with a lit side and a night side, and two small moons crossing the sky;
    - three ranges of alien spires drifting past at different speeds (parallax, as if travelling slowly);
    - luminous plants along the nearest ridge, and spores of light rising from the ground.
  - It follows the music: loudness raises the glow, the plants and the spores, and beats release bursts of spores and now and then a shooting star.
  - The cover and title move to the bottom-left, smaller.
  - The sky, nebula, ridges and planet are drawn once per size; each frame only composites them (about 2 ms a frame).
- **Now-playing scene** setting (Settings → Interface → *Now-playing scene*): *Aurora* (default), *Another world* or *Cover only*. The button on the now-playing screen cycles them.
- **Blue fire** (`src/visual/BlueFire`), in Settings → Interface, off by default.
  - Gas-blue flames burn along the bottom bar while music plays, behind a bar that turns see-through.
  - Realism comes from rising, domain-warped turbulence, which makes the curling, licking motion. It's shaped into separate pointed tongues whose heights wander, and coloured like a gas flame: a thin blue-white core at the root, electric blue and cyan in the body, deep blue at the fringes.
  - Loudness raises the flames and beats flare them. It is drawn at 360 × 72 and scaled up, and runs only while visible and playing.
- **Edit a playlist's cover from the cover.** Point at the cover in a playlist's header, or at a tile in Music → Playlists, and press *Edit cover*. The cover dialog shows:
  - **the VLCx cover** (yours): *Choose a picture…*, or one of the album covers of the playlist's songs (up to 24);
  - **the Spotify cover**, read-only, with a note that it's separate.

  *Use Spotify's cover* or *Remove the cover* takes yours away. It works for Spotify playlists and your own.
- **Ubuntu package:** `tools/package-deb.sh` builds `dist/vlcx_<version>_amd64.deb` with CPack.
  - It installs to `/usr`.
  - **Depends:** the libraries found by `dpkg-shlibdeps`, plus the run-time pieces it can't see: `vlc-plugin-base`, `vlc-plugin-video-output`, `libqt6sql6-sqlite` and the Qt Quick QML modules.
  - **Recommends:** `vlc-plugin-samba` and `vlc-plugin-access-extra`.
  - Install with `sudo apt install ./dist/vlcx_*_amd64.deb`; INSTALL.md has a new *Install the .deb (recommended)* section.
  - The maintainer line is a CMake option (`VLCX_MAINTAINER`).

## Changed

- **Aurora, taller and livelier:**
  - The curtains hang lower and their rays reach most of the screen; the aurora now covers 92 % of the now-playing screen.
  - It's drawn at 320 × 200, up from 240 × 110.
  - Loud passages stretch the rays higher, widen the sway and speed the drift.
  - **Each beat sends a bright pulse** running outwards along the curtains, as real auroras ripple. A beat is a sudden rise above the recent average, with a short rest between beats.
  - The glow is calmer at rest and doesn't wash out when loud.
- **Spotify and VLCx covers are independent:**
  - A Spotify playlist keeps two covers: Spotify's, refreshed on every sync, and yours.
  - Syncing never replaces yours, and nothing is ever sent to Spotify.
  - Lists and pages show yours when set, otherwise Spotify's, otherwise the first song's art.
- **Cover files:**
  - Each chosen picture is copied to `~/.local/share/VLCx/covers/` under a unique name, so a new cover is never shown from a stale cache.
  - The file it replaces is deleted, including when the new cover is a web address.
- **Settings:** `interface_aurora` (on/off) became `interface_scene` (aurora / world / none), plus `interface_blueFire`. Anyone who turned the aurora off in 0.12 gets *Cover only*.

## Fixed

- **A flaky UI check step** (subtitle delay after H H) waited only 300 ms; it now waits 700 ms.

## Checks

- **Unit tests** (`tst_units`):
  - `blueFireFrames` and `otherWorldFrames`: frames are drawn, react to loudness, and stay fast;
  - `auroraFrames`, updated for the new sizes;
  - `settingsSceneFromOldAurora`.
- **Library test** (`tst_library`): `playlistCovers` covers:
  - the two covers being independent;
  - a re-sync keeping yours;
  - unique file names, with old files removed (also for web art);
  - reset, and your own playlists.
- **UI check:** 124 of 124. New shots:
  - `49-now-playing-other-world`;
  - `50-blue-fire-bar` (with checks that the fire shows only when switched on);
  - `52-cover-dialog`.

  The later shots are renumbered (51 tile menu, 53 album).
- **The `.deb`:**
  - built;
  - `dpkg-deb --info` lists the dependencies;
  - `apt-get install --simulate` resolves them on Ubuntu 24.04;
  - the packaged binary runs;
  - the desktop file validates.

  A real `sudo apt install` is left to the owner.

## Files

- New:
  - `src/visual/BlueFire.{h,cpp}`, `src/visual/OtherWorld.{h,cpp}`;
  - `qml/dialogs/CoverDialog.qml`;
  - `tools/package-deb.sh`;
  - this changelog.
- Changed:
  - `src/visual/Aurora.{h,cpp}`;
  - `src/library/LibraryMusic.cpp`, `Library.h`;
  - `src/settings/AppSettings.cpp`;
  - `qml/Main.qml`, `qml/controls/{NowPlaying,ControlBar}.qml`;
  - `qml/library/{SpotifyPlaylistPage,MusicPlaylistsPage}.qml`;
  - `CMakeLists.txt` (0.13.0, CPack);
  - `packaging/linux/org.vlcx.VLCx.metainfo.xml`;
  - `tests/{tst_units,tst_library}.cpp`, `tests/CMakeLists.txt`;
  - `tools/ui-check.vxs`;
  - `INSTALL.md`, `README.md`, `docs/roadmap.md`, `preview/README.md`;
  - `guardrails/02`, `04`, `05`, `07`;
  - `preview/screens/47–53`.
