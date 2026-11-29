# 2026-11-29 — Music like a streaming app, and Spotify import rebuilt from your files (roadmap phase 8)

Library → Music now works like a streaming app's library, on your own files: Playlists and Liked tabs, album and artist pages, and a ♥ on every song. Your **Spotify Liked Songs and playlists** can be imported and rebuilt from the music on your computer, in Spotify's order. Songs you don't have are shown **in red**, with ways to play or get them.

Version 0.11.0.

## Added

### Engine

- **`TrackMatcher`** (`src/music/`): pairs a Spotify track with your file. It's pure logic and unit-tested.
  - **Normalising:** case, accents, punctuation and "&" are ignored, as are credits ("feat.", "ft.", "with") and edition words ("Remastered 2011", "Radio Edit", "Single/Album Version", "Deluxe", "Mono"…). "Live", "Acoustic", "Remix", "Instrumental" and "Demo" are different recordings and never count as the same song.
  - **Scoring:** title 60 %, artist 30 % (any credited artist in common; "The" ignored), length 10 % (within 3 s is full marks, beyond 15 s is none), plus a small album bonus. A score of 0.85 or more is *found*, 0.65 or more is *to check*, and anything lower is *missing*.
  - **Untagged files** take their title and artist from the file name ("03 - Artist - Song.mp3").
  - **Speed:** an index by title word keeps matching fast for large collections.
- **Library schema v4** (`LibraryMusic.cpp`), with these tables:
  - `likes`;
  - `spotify_playlists`;
  - `spotify_tracks` (Spotify's order, the matched file, score and state);
  - `spotify_links`: your manual choices, *this file* or *not this one*. They're kept by track ID across re-imports, and apply to the same track in every playlist.

  And these calls and locations:
  - `setLiked` and `isLiked`;
  - `saveSpotifyPlaylist`, `spotifyPlaylists` and `spotifyTracks`;
  - `reconcileSpotify`, `link…`, `confirm…` and `reject…`;
  - `spotifyPlaylistUrls`, the files to play in order;
  - `removeSpotifyPlaylist`;
  - locations `music:liked`, `music:playlists` and `music:spotify:<id>`;
  - every media row now carries `liked`.
- **`SpotifyAccount`** (`src/music/`):
  - **Sign-in:** OAuth 2.0 with **PKCE**. The consent page opens in your browser and comes back to a one-off listener on `http://127.0.0.1:43827/callback`. There is no password and no client secret, and the `state` value is checked.
  - **Scopes:** read-only (`user-library-read`, `playlist-read-private`, `playlist-read-collaborative`).
  - **Token:** the refresh token is kept in `spotify.json` with permissions 0600, and Disconnect deletes it. Access tokens refresh themselves.
  - **Reading:** pages of results are followed, a 401 triggers one token refresh, and a 429 waits as long as `Retry-After` says.
  - **Import:** reads your profile, playlists (with Liked Songs first) and the chosen playlists' tracks, then saves each one into the library, which matches it.
  - **Links for gaps:** the track on open.spotify.com, a YouTube Music search, and searches on Bandcamp, Qobuz, 7digital and Amazon Music.
- **`AppUtils.setClipboardText`**, used for the dialog's *Copy* button.

### UI

- **Music tabs** now read Albums, Artists, Songs, **Playlists**, **Liked**, Genres, Folders.
- **`MusicHeader`**: album, artist and Liked pages get a large cover and a kind label, plus the details the files give:
  - for albums: artist and year;
  - for artists: album count, genres and active years;
  - for all: song count and total time.

  It also has **Play** and **Shuffle**.
- **♥ on songs** in lists, and in rebuilt playlists for songs that were found.
- **`MusicPlaylistsPage`**: Spotify imports as cover tiles ("4 of 5 on this computer", with *n missing* in red), your own playlists, and *Import from Spotify…*. With nothing imported yet, it explains what importing does.
- **`SpotifyPlaylistPage`**: a rebuilt playlist in Spotify's order.
  - Each row shows the number, art (Spotify's, or your file's), title, artist, album and length.
  - Found songs play (double-click or ▶) and can be liked.
  - **Likely matches are amber**, show which file, and offer *That's it* and ✕ (*Not this file*).
  - **Missing songs are red**, with **Spotify**, **YouTube Music**, *Choose the file…* (a file picker; the link is remembered) and *Find it in a store*.
  - The header offers Play, Shuffle, *Match again* (for example after adding a folder) and ⋯ (*Sync with Spotify*, *Open in Spotify*, *Remove this import*). Clicking the red count shows only the gaps.
- **`SpotifyDialog`**, in four steps:
  1. **Connect**: what is read, and the one-time app setup with a dashboard link, the redirect URI with *Copy*, and the Client ID field.
  2. **Choose**: Liked Songs (ticked) and your playlists, with counts.
  3. **Your music**: the library's music folders, with *Add a music folder…*.
  4. **Import**: progress, then found, to check and missing per playlist, and *Open playlists*.
- **Settings → Library → Spotify → "Your Spotify playlists"** opens the dialog, and shows the account you're connected as.
- **Theme:** new `danger` (red) and `warning` (amber) colours, readable on both themes.
- **Icons:** heart, filled heart, external link, store, link, sync.

## Not included

- **Downloading** tracks from Spotify or YouTube (asked for as "Download and import local track"). Their terms forbid it, and it would copy copyrighted music. Instead, *Choose the file…* links music you already own, and *Find it in a store* opens store searches so you can buy it. See guardrails/06 and 07.

## Fixed

- **Two more bindings** in `LibraryView` relied on a bare `library.revision` line that the QML compiler can drop (see the 0.10 changelog). They now use a real condition.
- **Missing values bound into NOT NULL text columns** became SQL NULL, and the row was rejected without an error. Import and reconcile now always bind "". The test that caught it covers both cases.

## Tests

- `tst_units`:
  - the matcher's normalising and matching (remasters, "feat.", same title by two artists, untagged files, live versions, missing songs);
  - PKCE against the RFC 7636 example, and the gap links.
- `tst_library`:
  - **`spotifyReconcileAndLikes`**: real tagged and untagged MP3s; found, likely and missing; manual link and rejection surviving a re-import in a new order; Liked Songs first; local likes and the Liked list;
  - **`spotifyAccountFlow`**: the full sign-in, paged reads and import against `tools/fake-spotify.py`. It also checks the 0600 token file, signing in again from it, and that Disconnect keeps the imports.
  - Its settings now go to a temp folder, so the Client ID never lands in your config.
- **`tools/fake-spotify.py`** (new) stands in for Spotify's accounts and Web API in the same shapes:
  - the consent page redirects straight back, and PKCE is verified;
  - token refresh;
  - paged playlists and Liked Songs;
  - a removed track inside a playlist.
- **`tools/ui-check.sh`** starts it. Section 15 of `ui-check.vxs` clicks through connect, choose and import, then confirms a likely match, plays the rebuilt playlist (4 songs, Spotify's order), likes a song and opens an album page. The check now runs 108 checks. Buttons that open a real browser aren't clicked.

## Second round (same day, branch `feature/vlcx_spotify_integration`): real Spotify, 2026 API

The phase-8 code was written against Spotify's older API, and its tests ran only against VLCx's stand-in server. Checked against Spotify's **February 2026 Web API changes** (enforced for every development-mode app since 9 March 2026), it would have failed on a real account:

- **Playlist songs:** read from `GET /playlists/{id}/items` (max 50 a page) instead of the removed `/tracks`. The song is under `item`; `trackFromItem()` falls back to `track` only when it holds a song (it may now be a plain boolean). Episodes, removed songs and unknown shapes are skipped.
- **Song counts** come from `items.total` (`tracks.total` before). Playlists that only show `-1` have no count.
- **Followed playlists** (not owned, not collaborative) are marked `readable: false` with the reason, and greyed out in the dialog. Spotify answers 403 for them now.
- **One refused playlist no longer stops the import.** Before, a 403 left the dialog stuck on "Importing". Failures are collected in `importProblems` and shown in the summary, and the rest import.
- **Accounts not on the app's User Management list** get *"User not registered in the Developer Dashboard"*. VLCx now explains how to add them, and leaves no half-signed-in state.
- Your Spotify **user ID is stored**, needed to tell your playlists from followed ones after a restart.
- An **unanswered consent page** stops waiting after 5 minutes.
- **`tools/fake-spotify.py`** now speaks the 2026 shapes and adds the hard cases: the old `/tracks` path answers 404; a followed playlist lists no count and refuses with 403; one 401 (expired token, refreshed); one 429 (`Retry-After`); `--unregistered`; a Spotify local file with no ID; a podcast episode; a removed song.
- **Tests** cover `trackFromItem` in every shape, the 429 and 401 recovery, skipping the 403, the unregistered account, and local files. The UI check still passes 108 of 108.
- **Docs:**
  - **`docs/spotify.md`** (new): Spotify's 2026 rules and what they mean for VLCx, the 5-minute setup (Premium owner, redirect URI, Client ID, User Management), a **real-account test checklist**, and how it works;
  - **`docs/roadmap.md`**: corrected limits, and a new section of ideas that would make VLCx better than VLC and Spotify together.

## Files

`src/music/{TrackMatcher,SpotifyAccount}.{h,cpp}` (new), `src/library/LibraryMusic.cpp` (new), `src/library/Library.{h,cpp}`, `src/AppUtils.{h,cpp}`, `src/settings/AppSettings.cpp`, `qml/library/{MusicHeader,MusicPlaylistsPage,SpotifyPlaylistPage}.qml` (new), `qml/music/SpotifyDialog.qml` (new), `qml/library/LibraryView.qml`, `qml/library/MediaRow.qml`, `qml/settings/SettingsWindow.qml`, `qml/Main.qml`, `qml/Theme.qml`, `qml/Icons.qml`, `tools/fake-spotify.py` (new), `tools/ui-check.{sh,vxs}`, `tests/*`, `CMakeLists.txt`, `packaging/linux/org.vlcx.VLCx.metainfo.xml`, `docs/roadmap.md`, `README.md`, `INSTALL.md`, `preview/`, `guardrails/02`, `05`, `06`, `07`.
