# 2026-11-29 — Queue and library (roadmap phase 4)

VLCx now has a real **queue** and a **media library** (brief §6).

- **Queue:** the queue is the play order, separate from saved playlists. It has its own panel where you drag to reorder.
- **Library:** your video and music folders are stored in SQLite and shown with thumbnails taken by the VLC engine. Browsing works like `Player-2.png`: an address bar, sort (including unwatched first), grid or list views, and search.
- **Library pages:** Home with *Continue watching*, Recent, Playlists, saved Network streams, and pins.
- **Watch progress:** saved as you play. A "Continue from 12:34?" prompt sits right above the play button.
- **Compact library:** clicking the show/folder name at the top opens it beside the video.
- **Binging:** playing an episode queues the rest of its season, which fixes the video's "why doesn't the next episode play?" complaint.

Version 0.5.0.

## Added

### Engine

- **`Library`** (new, `src/library/`), an SQLite facade for QML:
  - **Storage:** schema migrations through `PRAGMA user_version`; tables for folders (roots), media, history, playlists, playlist items, streams and pins.
  - **Scanning:** runs on a worker thread and handles added, changed and removed files.
  - **Browsing:** sections, sub-folders with item and watched counts, and media items; six sort orders with natural name order; a filter, plus library-wide search across names and music tags.
  - **Folders outside the library:** browsed straight from disk, with their history.
  - **Single-folder sections:** a section with one folder shows that folder's contents directly, so there is no "Videos › Videos".
  - **Progress tracking:** follows the player and saves every 5 s, on pause and on item change. An item is watched at 92 % or when it ends. Resume is offered between 30 s and 92 %, and opening something for a moment changes nothing.
  - **Lists:** continue watching, recently added, history (clearable), and every file under a folder for *Play all*.
  - **Playlists:** create, add, remove with renumbering, rename, delete.
  - **Other:** streams (upsert by URL), pins (folder, playlist, stream), and thumbnails, generated on demand and cached by path and modification time.
- **`Thumbnailer`** (new). It has its own libVLC instance with no audio, no subtitles and no on-screen text.
  - Video: it parses for duration and the real aspect ratio, opens a quarter of the way in, grabs one frame through vmem scaled to 320 px, and writes a JPEG.
  - Audio: it reads cover art, title, artist and album.
  - It runs one job at a time with a 10 s timeout, and failures are remembered so they aren't retried endlessly.
- **`QueueModel`** (new, `src/models/`): a list model over the queue. Moves and removals are reported as row operations, so dragging isn't interrupted.
- **`VlcPlayer`:**
  - `playList(urls, start)`, `playNext()`, `moveQueueItem()`, `removeQueueItem()` (never the playing item), `clearQueue()` (keeps the playing item) and `queueItems()`;
  - `mediaKind()`;
  - a new `navigationChanged` signal for `queueIndex`, `canNext` and `canPrevious`, so queue edits no longer look like "a new item started".
- **`AppUtils`:** `folderOf()`, `standardFolder()` (~/Videos, ~/Music), `timeAgo()`.

### UI

- **Library** (`qml/library/`):
  - `LibraryView`: navigation with pins and Add folder, plus a header with back/forward (mouse buttons too), a clickable address bar, count, sort, grid/list toggle, filter or search, and a ⋯ menu (play all, add all to queue, pin, add, rescan or remove folders, clear history);
  - pages: `HomePage` (first run offers ~/Videos and ~/Music), `BrowsePage`, `PlaylistsPage`, `NetworkPage`;
  - items: `MediaTile` and `MediaRow`, built on `Thumb` (lazy picture, orange progress line, duration badge, watched items dimmed);
  - `ItemMenu`: play, play next, add to queue, add to playlist, mark watched, pin;
  - `FolderPanel`: the compact library beside the video;
  - `NewPlaylistDialog`.
- **Queue panel** (`qml/queue/QueuePanel.qml`):
  - drag ≡ to reorder; drop files to add; remove items;
  - loop and shuffle;
  - add files, save as playlist, clear.
- **Resume prompt** (`controls/ResumePrompt.qml`): shown above the play button with a 15-second countdown, offering *Resume* or *Start over*.
- **Main window:**
  - **Right panel:** one right-hand panel slot, shared by the sidebar, queue and folder panel.
  - **Library view:** sits between the bars, with the video shrinking to a mini player that you click to return.
  - **Start-up:** opens on the library's Home when nothing is playing.
  - **Keyboard:** Ctrl+L opens the library; Esc steps back through library → panel → fullscreen.
- **Bars:**
  - **Top bar:** a library button; the show/folder title is now clickable.
  - **Control bar:** the queue button is no longer a placeholder.
- **Icons:** 14 new ones (library, home, music, pin, grid, list, sort, search, back, forward, drag, add-to-queue, play-next, watched).
- **Command line:** `--add-to-library <folder>` (with `--music`). `--panel` gains `queue`, `folder`, `library` and `library:<location>`.

### Tests

New `tst_library` (8 cases, building a media tree with ffmpeg):

- scan, browse and natural order;
- breadcrumbs with one and with two video folders;
- filter and search;
- rescan add and remove;
- folder pins removed with their root;
- folders outside the library;
- progress through real playback (resume at about 40 s of a 60 s film; continue watching; watched at the end; watched counts; unwatched-first sort; setWatched; clear history);
- playlists, streams and pins;
- real thumbnails (320×240 JPEG) and music tags via search;
- queue editing (move the playing item, protected removal, play next, clear).

## Changed

- **Guardrails:**
  - `02`: the queue, saved playlists, media library, compact library, saved streams and resume rows are done. Music views and network discovery have their own planned rows.
  - `04`: Ctrl+L added, plus a "Library, queue and resume" section.
  - `05`: rule 7 now describes the real database, migrations and threading.
  - `06`: backlog items 5 and 6 are done.
  - `07`: where history lives, how to clear it, and that the library never modifies media files.
- **README:** status, features, `libqt6sql6-sqlite` in the dependency line, keyboard, options, tests, layout, and a roadmap that marks phase 4 done and adds 4b.

## Fixed

- **Thumbnail shape:** thumbnails came out 320×258 instead of 320×240, because the format callback sees the decoder's padded size. The thumbnailer now takes the aspect ratio from the parsed track.
- **Tile alignment:** library tiles with one text line sat lower than tiles with two.

## Notes

- **Verified:**
  - `ctest` passes 5/5: timeformat, QML smoke, 20 player cases, 17 unit cases and 8 library cases;
  - no QML warnings;
  - a real end-to-end run on a demo library (8 episodes, a film and 3 tagged songs, in isolated XDG folders): three episodes played to the end were recorded as watched; the film and E04 resumed at about 43 s;
  - screenshots of Home, an S01 grid matching `Player-2.png`, Recent, the queue panel with the resume prompt, the compact folder panel and the mini player.
- **Not verified with real input:** dragging rows in the queue, dropping files onto it, right-click item menus, the folder pickers, and the mouse back/forward buttons.
- **Phase 4b:**
  - music views by album, artist and genre (the tags are already collected);
  - network discovery (UPnP, SMB, mDNS);
  - automatic rescans when files change (today: at start-up and with ⋯ → Rescan).

## Files

- **Engine:**
  - `src/library/{Library,Thumbnailer}.{h,cpp}` (new);
  - `src/models/QueueModel.{h,cpp}` (new);
  - `src/engine/VlcPlayer.{h,cpp}`, `src/AppUtils.{h,cpp}`, `src/main.cpp`.
- **QML:**
  - `qml/library/*.qml` (new), `qml/queue/QueuePanel.qml` (new);
  - `qml/controls/{ResumePrompt,ControlBar,TopBar}.qml`, `qml/dialogs/NewPlaylistDialog.qml`;
  - `qml/Main.qml`, `qml/Icons.qml`.
- **Build and tests:** `CMakeLists.txt`, `tests/CMakeLists.txt`, `tests/tst_library.cpp` (new)
- **Docs:** `README.md`, `guardrails/02,04,05,06,07`
