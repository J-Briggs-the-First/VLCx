# 07 — Legal, privacy and accessibility

## Licences and attribution

- **Design:** "VLC Redesign" by **Juxtopposed**, <https://www.figma.com/community/file/1691465999134370980>, licensed **CC BY 4.0**. Keep this credit in `README.md`, in the About dialog (when it exists) and in [`assets/README.md`](../assets/README.md). Say that VLCx *adapts* the design.
- **libVLC** is LGPL-2.1-or-later and **Qt** is LGPL-3.0. Link both **dynamically**, ship their licence texts in packages, and let users replace the libraries. Do not static-link either into a closed binary.
- VLCx's own licence still needs to be chosen by the project owner. Until a `LICENSE` file exists, treat the code as "all rights reserved, intended to be open source".
- Never commit the Figma ZIP or third-party media. `.gitignore` covers `assets/*.zip` and `build/`.

## Trademarks

- "VLC" and the **VLC cone logo** are trademarks of **VideoLAN**. VLCx:
  - must not use VideoLAN's cone **artwork** (their icon files or a trace of them). VLCx's icon is **Juxtopposed's redesigned cone** from the CC BY 4.0 Figma file, redrawn as vectors in `tools/make-icons.py` (guardrails/03 "App mark"). Credit her for it wherever the design is credited.
  - Because the cone *idea* is part of VideoLAN's trademark, **ask VideoLAN before any public release** (stores, Flathub, a website with downloads) whether the name *VLCx* and the cone mark are acceptable ([roadmap](../docs/roadmap.md) phase 0). Record the answer here. If they say no, switch the mark in `tools/make-icons.py` (one script) and the name in `CMakeLists.txt`, `packaging/` and `src/main.cpp`.
  - says in the README and About: *"VLCx is an independent project and is not affiliated with or endorsed by VideoLAN."*
  - may say "uses libVLC" or "powered by the VLC engine" to describe what it does.
- If VLCx is distributed publicly, review the name with VideoLAN's trademark policy first.

## Privacy

- **No telemetry, analytics or crash upload.** Crash logs stay local (Settings → General → Diagnostics).
- Online features (OpenSubtitles search, artwork lookup, update check) are **off until the user enables them**. Each explains what it sends.
- **Spotify import** (phase 8) follows the same rule:
  - nothing happens until you connect;
  - it reads only your name, Liked Songs and playlists (scopes `user-library-read`, `playlist-read-private`, `playlist-read-collaborative`);
  - sign-in is OAuth with PKCE in your browser: VLCx never sees your password, and there is no client secret;
  - the refresh token lives in `~/.local/share/VLCx/VLCx/spotify.json` with permissions 0600, and *Disconnect* deletes it;
  - track and cover pictures load from Spotify's servers only for imported playlists;
  - covers you choose stay on your computer (`~/.local/share/VLCx/covers`); VLCx never uploads anything to Spotify.
- **Desktop controls (MPRIS)** are on the session bus only, so only programs of the same user on this computer see them: what's playing and the controls. Turn them off in Settings → General → Desktop.
- **No downloading or ripping** of Spotify, YouTube or any other service's audio, ever. It breaks their terms and copies copyrighted music. For gaps, VLCx offers: play it there, link a file you own, or search a store.
- Watch history, recents and progress stay on this computer. They can be cleared (Settings → Privacy, Library → Recent → ⋯ → Clear history, and ⋯ → Recent media → Clear) and turned off in Settings → Privacy. Thumbnails, seek-bar pictures and waveforms can be cleared there too (Clear thumbnails), and seek-bar pictures switched off. Bookmarks stay until you remove them. With history off, nothing new is written: no progress, no "continue watching".
- The library only reads the folders you add. It never moves, renames or deletes media files.
- Network discovery looks only at the local network, only while Library → Network is open, and can be turned off in Settings → Network. Album art comes from the files' own tags; nothing is fetched from the internet.

## Accessibility

- Full keyboard operation with a visible focus ring (accent colour, 2 px).
- Text contrast of at least **4.5:1** against its background (`text #B8B8B8` on `base #0E0E0E` is about 9.7:1). Check the Light theme and every accent.
- Every icon-only button has `Accessible.name` and a tooltip with its shortcut.
- Don't rely on colour alone. For example, watched progress also shows as a bar length.
- Respect the system font scale. Layouts must survive 150 % text.
- All strings go through `qsTr()` and are ready for translation.

## Check before merge

- [ ] No new network call without an opt-in setting.
- [ ] Icon buttons have accessible names and tooltips.
- [ ] No VideoLAN artwork was added.
- [ ] Attribution is intact.
