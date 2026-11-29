# 2026-11-29 — Music views, network discovery, folder watching (roadmap phase 4b)

This finishes brief §6.

- **Music tabs:** Library → Music now opens on **Albums**, with **Artists**, **Songs**, **Genres** and **Folders** alongside. Cover art and tags come from the files themselves.
- **Now playing:** audio shows a large cover with title, artist and album, plus the current song for internet radio.
- **On your network:** Library → Network finds UPnP/DLNA media servers, Avahi-announced shares and SAP streams, and you can browse into them, or into any `smb://`, `sftp://`, `nfs://` or `ftp://` address.
- **Folder watching:** the library notices files added, changed or removed in its folders and rescans by itself.

Version 0.6.0.

## Added

### Engine

- **Library schema v2:** a migration adds album artist, genre, track, year and a "tags read" flag.
  - After each scan, a **background tag sweep** reads every unread song, so Albums, Artists and Genres are complete without opening each song first. The views refresh once when it finishes.
  - `browse()` understands the music locations `music` (Albums), `music:albums|artists|songs|genres|folders` and `music:album:<artist>⇥<album>`, `music:artist:<name>`, `music:genre:<name>`.
  - Albums group by album artist (falling back to artist) and carry cover, song count and year. An artist page shows their albums when there are several, then their songs. Song lists follow album then track order, so "1/12" is understood. Untagged songs fall under "Unknown album/artist/genre".
  - Music breadcrumbs (Music › Albums › Night Drive) and *Play all* work on albums, artists and genres.
- **Folder watching:** `QFileSystemWatcher` covers the library folders and every folder with media in it (capped at 4,000 watches). Changes are debounced into one rescan after 2 s, and a change during a scan queues another.
- **`Thumbnailer`:** also reads album artist, genre, track number and year.
- **`VlcPlayer.metadata`:** the current item's title, artist, album, genre, year, radio "now playing" and local cover art. It follows libVLC's `MediaMetaChanged` for the playing item.
- **`NetworkBrowser`** (new):
  - lists the LAN discovery services available: on Ubuntu, Zeroconf (Avahi), Universal Plug'n'Play and SAP network streams;
  - runs them while the Network page is open, keeping a live server list;
  - `browse(url)` asks libVLC to parse any location over the network and returns its folders and playable items, with a timeout and readable errors. Ordinary folders work the same way, which keeps it testable offline.

### UI

- **Library music tabs:**
  - a tab row (Albums, Artists, Songs, Genres, Folders);
  - album tiles with cover, artist and year; artist tiles with album and song counts; genre tiles;
  - song lists default to list view, showing "Track N";
  - item menus offer Play all, Play next, Add to queue and Add to playlist on albums, artists and genres.
- **`NowPlaying`:** big cover (or a music glyph), title, "artist — album", radio song, genre and year. It replaces the small audio placeholder.
- **Network page:**
  - **On your network:** discovered servers (service shown) and an address box for `smb://`, `sftp://`, `nfs://` and `ftp://`;
  - **Browsing:** a trail you can click back through, folders before files, Play all, and add to queue;
  - saved streams stay below.

### Tests

`tst_library` grows from 8 to 12 cases:

- **Music views:** four songs including an untagged one. Checks Albums, Artists and Genres with "Unknown" groups, track order including "1/12", year, the artist page layout, breadcrumbs, *Play all* order and filtering.
- **Cover art and now playing:** an MP3 with an embedded front cover. Checks the library's album art and the player's artist, album, title and cover file.
- **Folder watching:** a file copied in, then one deleted, are both picked up with no manual rescan.
- **Network browsing:** UPnP is listed among the discovery services; browsing a folder through libVLC returns a sub-folder and the video but not a `.txt`; an invalid address returns an error; discovery starts and stops cleanly.

## Fixed

- **Tags were never saved for songs missing any tag.** A missing tag was bound as SQL NULL, so the new NOT NULL columns refused the whole row; this hit even fully tagged songs that had no album-artist tag. Missing tags are now bound as empty strings, and storage errors are logged. The new untagged-song test found it.
- **History titles:** recording a title now has the same NULL guard.
- **Music tab row:** it no longer runs past the window's right edge.

## Notes

- **Verified:**
  - `ctest` passes 5/5; the library suite runs 12 cases in about 8 s;
  - no QML warnings;
  - screenshots from the demo library: Albums with real cover art, Artists, an album page in track order, the now-playing view for a song with embedded art, and the Network page.
- **Not verified:**
  - discovering or browsing a real UPnP server or SMB share (none on this network during the run);
  - playing SMB shares, which needs `vlc-plugin-samba` (not installed);
  - choosing music tabs and server tiles with real input.
- **inotify limit:** watches are capped at 4,000. Bigger libraries rely on rescans at start-up and on ⋯ → Rescan.

## Files

- **Engine:**
  - `src/library/{Library,Thumbnailer}.{h,cpp}`;
  - `src/engine/NetworkBrowser.{h,cpp}` (new);
  - `src/engine/VlcPlayer.{h,cpp}`.
- **QML:**
  - `qml/controls/NowPlaying.qml` (new);
  - `qml/library/{LibraryView,NetworkPage,BrowsePage,ItemMenu,MediaTile,MediaRow,Thumb}.qml`;
  - `qml/Main.qml`.
- **Build and tests:** `CMakeLists.txt`, `tests/CMakeLists.txt`, `tests/tst_library.cpp`
- **Docs:** `README.md`, `guardrails/02,06,07`
