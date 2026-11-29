# 2026-11-30 — Music polish, big-playlist speed, aurora, playlist editing, desktop media controls

Changes from the owner's first real-Spotify test (branch `feature/vlcx_spotify_integration`). Playlists and covers came through from Spotify. Playing songs froze the window, music trapped you in a screen, and there were requests for proper shuffle and repeat, a visualisation, wheel behaviour, playlist editing and D-Bus control.

Version 0.12.0.

## Fixed

- **"VLCx is not responding" with big playlists.** Measured with 1,500 Spotify songs against 1,500 local files, using a new `VLCX_UI_TIMING=1` option that makes the UI check print each step's time and the longest event-loop stall:
  - **Import:** the window was blocked for **20.5 s**. Matching scored every local song that shared a common title word ("song", "love", "the"), about 2 million detailed comparisons on the GUI thread. Now:
    - candidates are ranked by how many title words they share, weighted towards rare words, and only the best 40 are fully scored; exact title matches always qualify;
    - matching runs on a **worker thread** over a snapshot, while the database stays on the GUI thread;
    - a **progress line** shows "Reading 'Liked Songs': 350 of 1,500 songs" and "Matching with your music… 64 %".

    The longest stall is now 32 ms.
  - **Starting a song** blocked for **210 ms**, and each next song for **113 ms**. Now 46 ms and 32 ms:
    - **The main culprit:** the hidden compact folder panel re-read the playing song's folder (1,500 files) on every song change and history update. It, and the library list, now only query while visible.
    - **SQLite** `synchronous=NORMAL` with WAL: no disk sync on every history or progress write.
    - **The Spotify pages** bind to `musicRevision` rather than `revision`, so playing a song doesn't re-read a 1,500-row playlist. Liked flags come from one SQL join instead of a query per row, and `spotifyPlaylist(id)` reads one playlist instead of computing every playlist's totals.
    - **Audio files** skip the scan for subtitle files beside them.
- **Songs start sooner:** local files now use a 300 ms read-ahead (`:file-caching=300`, Settings → Performance) instead of VLC's 1000 ms. VLC's default made every song start about a second late.
- **Music no longer traps you:**
  - Playing songs from the library keeps the library open, with a **now-playing strip** above the bar (cover, title, artist · album, ♥, and a button to open the full view).
  - The full screen has **"‹ Back to library"**, and **Esc** goes back too.
  - Video still takes the window.
  - A one-time `keepLibraryOnce` flag tells the "new media closes the library" rule that a play came from inside the library.
- **Mouse wheel:** it changes the volume only over the video and the top and bottom bars. Over the library, lists and side panels it scrolls. Before, a list at its end passed the wheel on to the video's click area.
- **Stopped is reported as stopped:** a new `VlcPlayer.stopped` flag tells the desktop's media controls after Stop, instead of "Paused".

## Added

- **Shuffle and repeat:**
  - **True shuffle:** a Fisher–Yates order of the queue. Every item plays once before any repeats, and **Previous walks back** through what played. With repeat on, the next order never starts with the song that just played.
  - **Repeat** off / playlist / **album** / song. Album repeat goes back to the playing song's album start within the queue. Albums come from the library when a list is played (`setQueueAlbums`), or from the song's tags.
  - **Shuffle and repeat buttons** sit beside the play controls when music plays. Repeat shows an "A" or "1" badge, and cycles like L.
- **Aurora** (`src/visual/Aurora`): a northern-lights glow below the top bar of the now-playing screen.
  - Three curtains with sharp, bright lower edges, rays rising and fading, and folds that drift, coloured as real auroras are (green core, green-white edge, a pink fringe below, violet high up).
  - Drawn on the CPU at 240 × 110 and scaled up smoothly, at about 30 fps, only while visible and playing.
  - It **follows the music**: the song's loudness comes from the waveform analysis at the playing position, about 20 times a second, with the position estimated between libVLC's time reports. Loud passages brighten and quicken it, and sudden rises flare the rays.
  - It can be switched off in Settings → Interface → *Aurora while music plays*, or with the toggle on the now-playing screen.
- **Playlist editing** (Music → Playlists, ⋯ or right-click on a tile):
  - *Rename…*: an import keeps your name through syncs, and an empty name restores Spotify's;
  - *Change cover…*: the picture is copied into the app data; *Use Spotify's cover* or *Remove the cover* undoes it;
  - *Move earlier*, *Move later*, *Move to the start*;
  - *Remove this import*.

  Section headings are larger. Schema v5 adds `custom_name`, `custom_image`, `playlists.image` and `playlists.pos`.
- **Spotify cover art everywhere:**
  - after an import, playlist and album pictures are downloaded into the cache (`spotify-art/`, four at a time) and shown from there;
  - a song file without its own cover shows its matched Spotify album art in the now-playing screen, the strip, and the desktop's media controls;
  - *Clear thumbnails* clears these too.
- **Desktop media controls (D-Bus, `src/platform/Mpris`):**
  - **MPRIS 2**, service `org.mpris.MediaPlayer2.vlcx` at `/org/mpris/MediaPlayer2`:
    - play, pause, play/pause, stop, next and previous; Seek, with the Seeked signal; SetPosition;
    - Position; Volume, Rate, Shuffle and LoopStatus, all settable;
    - Metadata: title, artist, album, genre, length, URL, cover;
    - OpenUri, Raise, Quit and Fullscreen;
    - changes are announced with PropertiesChanged.

    GNOME and KDE media panels, the lock screen, media keys and `playerctl` use this.
  - **`org.vlcx.VLCx`:** VolumeUp, VolumeDown, ToggleMute, Jump(seconds), Bookmark, ToggleFullscreen, Screenshot, and Info() (title, artist, album, kind, status, time, length, volume, queue, repeat, shuffle).
  - **`vlcx --remote <command>`** controls the running VLCx from a terminal, and `info` prints what's playing.
  - A second VLCx registers as `…vlcx.instance<pid>`. Settings → General → *Media keys and desktop controls* turns it all off.

## Tests

- `tst_mpris` (new) runs under `dbus-run-session`. Over a real session bus it covers:
  - OpenUri and PlaybackStatus, including PropertiesChanged;
  - metadata from ID3 tags;
  - pause and play, Seek with Seeked, and SetPosition and Position;
  - setting Volume, LoopStatus and Shuffle;
  - the VLCx commands and Info;
  - Raise, and Stop reporting "Stopped";
  - switching it off removes the service from the bus.
- `tst_vlcplayer shuffleAndRepeat`:
  - six items, all visited once and walked back with Previous;
  - the reshuffle never repeats the last song first;
  - album repeat wraps and Previous wraps;
  - L cycles all four modes.
- `tst_units`: aurora frames (a calm sky in silence, brighter when loud, deterministic, moving, mostly green); `VLCX_AURORA_PNG` saves a strip of frames to look at.
- `tst_library` waits for background matching. `settingsEngineMapping` covers the 300 ms file buffer.
- `tools/ui-check.sh` runs on its own private D-Bus. Section 15 checks music staying in the library, the strip, shuffle and repeat, the aurora screen and Esc back, MPRIS, and renaming and moving a playlist. The check now runs 118 checks.
- `tools/fake-spotify.py --big N` serves N Liked Songs, for load testing.

## Files

`src/library/LibraryMusic.cpp`, `src/library/Library.{h,cpp}`, `src/music/TrackMatcher.cpp`, `src/music/SpotifyAccount.{h,cpp}`, `src/engine/VlcPlayer.{h,cpp}`, `src/engine/VlcPlayerMarks.cpp`, `src/visual/Aurora.{h,cpp}` (new), `src/platform/Mpris.{h,cpp}` (new), `src/main.cpp`, `src/dev/UiScript.{h,cpp}`, `src/settings/AppSettings.cpp`, `qml/Main.qml`, `qml/controls/{ControlBar,TopBar,NowPlaying,NowPlayingStrip,ProgressLine}.qml`, `qml/dialogs/RenameDialog.qml` (new), `qml/library/{LibraryView,FolderPanel,MusicPlaylistsPage,SpotifyPlaylistPage}.qml`, `qml/menus/PlayerContextMenu.qml`, `qml/sidebar/PlaybackPage.qml`, `qml/music/SpotifyDialog.qml`, `tests/tst_mpris.cpp` (new), `tests/*`, `tools/{ui-check.sh,ui-check.vxs,fake-spotify.py}`, `CMakeLists.txt`, docs, guardrails 02, 04, 05, 07, metainfo.
