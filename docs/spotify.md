# Spotify import: setup, real-account test, and how it works

This guide covers VLCx's Spotify import (roadmap phase 8, branch `feature/vlcx_spotify_integration`):
- how to set it up with a real account;
- what to check;
- what Spotify allows apps to do since its **February 2026 Web API changes** (enforced for all development-mode apps from 9 March 2026).

## What Spotify requires (2026)

| Rule | Effect on VLCx |
|---|---|
| Every app must be registered at developer.spotify.com and is in **development mode** until Spotify grants more | You create a free app once and paste its **Client ID** into VLCx. There's no secret: VLCx signs in with PKCE. |
| A development-mode app's **owner needs Spotify Premium** | Without it, Spotify refuses the app (403). |
| **Up to 5 users** per new app, each added by hand | Under your app → **User Management**, add every account that will use VLCx: name and the e-mail of its Spotify account. Others get *"User not registered in the Developer Dashboard"*, which VLCx explains. |
| Redirect URIs: `localhost` is not allowed; loopback must be an explicit IP; plain `http` only for loopback | Register **exactly** `http://127.0.0.1:43827/callback`. VLCx listens only there, only while you connect. |
| Playlist songs come from `GET /playlists/{id}/items` (max 50 a page). The song is under `item`; `track` is deprecated | VLCx uses `/items` and reads `item`, falling back to `track` only when it holds a song. |
| **Only playlists you own or collaborate on** can be read. Followed ones (Spotify's editorial lists, friends' playlists) answer 403 and list no song count | VLCx shows them greyed out with the reason, and skips them if chosen anyway. The rest still import. To bring one over, copy it into a playlist of your own in Spotify (⋯ → *Add to other playlist* → *New playlist*). |
| `GET /me/tracks` (Liked Songs) is unchanged: max 50 a page | Imported as "Liked Songs", always listed first. |
| Song `popularity`, `available_markets` and similar fields were removed; `external_ids` (ISRC) was restored | VLCx doesn't need them. The ISRC is stored when present. |

Sources:
- [Feb 2026 migration guide](https://developer.spotify.com/documentation/web-api/tutorials/february-2026-migration-guide)
- [Feb 2026 changelog](https://developer.spotify.com/documentation/web-api/references/changes/february-2026)
- [Get Playlist Items](https://developer.spotify.com/documentation/web-api/reference/get-playlists-items)
- [Redirect URIs](https://developer.spotify.com/documentation/web-api/concepts/redirect_uri)

## Set up (once, about 5 minutes)

1. Sign in at <https://developer.spotify.com/dashboard> with the Spotify account that will own the app. It needs **Premium**.
2. **Create app**:
   - Name: anything, e.g. "My VLCx".
   - Redirect URI: `http://127.0.0.1:43827/callback` (the Spotify dialog in VLCx has a Copy button).
   - APIs used: **Web API**.
   - Accept Spotify's terms and save.
3. Copy the app's **Client ID**. There's no need for the secret.
4. **User Management:** add yourself, and anyone else who'll use this VLCx app (5 at most), with the e-mail of each Spotify account.
5. In VLCx, go to **Library → Music → Playlists → *Import from Spotify…*** (or Settings → Library → Spotify). Paste the Client ID and press **Connect to Spotify**. Your browser opens Spotify's page: approve it, then go back to VLCx.

## Real-account test checklist

Tick these on your own account and record the results in the pull request:

- [ ] **Connect:** the browser opens Spotify's permission page, listing *read your library* and *read your private playlists*. After approving, the tab says *"VLCx is connected to Spotify"* and VLCx shows **Connected as \<your name\>**.
- [ ] **Liked Songs** shows the right song count. Each of your playlists shows its count. Followed playlists are greyed out with the explanation.
- [ ] **Import** Liked Songs and two of your playlists (one over 50 songs, so paging is exercised). The summary shows found / to check / missing for each.
- [ ] **Order:** a rebuilt playlist lists the songs in the same order as Spotify.
- [ ] **Matching:** spot-check 10 *found* songs (are they the right files?) and every *to check* song. *That's it* and ✕ work and survive **Match again**.
- [ ] **Missing (red):**
  - *Spotify* opens the song in the Spotify app or open.spotify.com;
  - *YouTube Music* opens a search;
  - *Choose the file…* links a file, which turns green and stays after *Sync with Spotify*;
  - the store menu opens searches.
- [ ] **Play / Shuffle** queue only the songs you have, in order.
- [ ] **Restart VLCx:** it's still connected without signing in again. `~/.local/share/VLCx/VLCx/spotify.json` has permissions `-rw-------`.
- [ ] **Disconnect** (Settings → Library → Spotify): the file is gone, and imported playlists stay.
- [ ] **Edge cases:**
  - Deny on Spotify's page: VLCx says nothing was imported.
  - Close the tab without answering: VLCx stops waiting after 5 minutes (or press Cancel).
  - Connect with an account *not* in User Management: VLCx tells you to add it there.

Problems? Turn on Settings → General → Diagnostics → *Save a log*, reproduce, and attach the log. It has no tokens in it.

## How it works (for contributors)

| Piece | Where |
|---|---|
| Sign-in (PKCE, loopback listener, token refresh), API reads (paging, 401 refresh, 429 `Retry-After`, per-playlist failures) | `src/music/SpotifyAccount.{h,cpp}` |
| Matching songs to files (title, artist, length; remasters and "feat." ignored; live versions distinct) | `src/music/TrackMatcher.{h,cpp}` |
| Storage, reconcile, manual links and rejections (kept across re-imports), play order | `src/library/LibraryMusic.cpp`, schema v4 |
| Dialog, playlist page (red gaps), tiles | `qml/music/SpotifyDialog.qml`, `qml/library/SpotifyPlaylistPage.qml`, `MusicPlaylistsPage.qml` |
| A stand-in Spotify with the 2026 shapes and the awkward cases (403 followed playlist, 401 expired token, 429, unregistered user, local files, episodes, removed songs) | `tools/fake-spotify.py`, used by `tst_library` and `tools/ui-check.sh`. Tests never reach the real service. |

Performance: a large import (tested with 1,500 songs against 1,500 local files) reads page by page with a progress line. Matching runs on a worker thread, ranking candidate files by shared title words and fully scoring only the best 40, and finishes in seconds without freezing the window. Cover art is downloaded once into the cache (`spotify-art/`) and shown from there.

Privacy (guardrails/07):
- off until you connect;
- read-only scopes;
- the refresh token is kept at 0600 and Disconnect deletes it;
- nothing is downloaded from Spotify or YouTube.
