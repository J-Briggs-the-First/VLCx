# 06 — New-feature gate

VLCx may add features VLC lacks, but each one has to pass this gate. The aim is to modernise without turning VLCx into a different product.

## Gate: all must be "yes"

1. **Real pain.** It fixes a problem named in [`docs/redesign-brief.md`](../docs/redesign-brief.md) or in a tracked issue with user reports.
2. **Fits VLC.** It is about playing, organising or adjusting media. It does not add social features, accounts, streaming-service logins, ads, or "AI" features unrelated to playback.
3. **Built on libVLC.** It uses existing libVLC capability or thin app logic around it ([`05`](05-architecture.md) rule 4).
4. **Quiet by default.** Pro features start hidden or off. Do **not** add a control-bar icon unless most users need it in most sessions.
5. **Reversible.** It can be turned off in Settings. Turning it off restores VLC-like behaviour.
6. **Offline first.** Anything that touches the network is **opt-in**, says what it sends, and degrades gracefully when offline.

## Approved backlog (from the brief, ranked)

| # | Feature | Brief | Notes |
|---|---|---|---|
| 1 | Subtitle and audio track popups (with output device) | §3 | **Done (0.2.0).** Highest everyday value |
| 2 | Right-click menu and "⋯" menu (replacing the top menu bar) | §3 | **Done (0.3.0).** Parity-critical |
| 3 | Media sidebar (Playback, Video, Audio, Subtitles) with sliders | §5 | **Done (0.4.0).** Replaces "Adjustments and Effects" |
| 4 | Per-show / per-folder **presets** (subs, audio, default tracks, delays) | §5 | **Done (0.4.0).** JSON in the app data folder; moves to SQLite with the library |
| 5 | **Queue** panel distinct from **Playlists**, with drag-to-queue | §6 | **Done (0.5.0).** |
| 6 | Library: Home with continue watching, breadcrumbs, sort (watched/unwatched first), views, search, pins | §6 | **Done (0.5.0, music and network in 0.6.0).** |
| 7 | Folder-scope subtitle add and **episode auto-match** (remembered) | §4 | Local first; OpenSubtitles opt-in |
| 8 | Quick bookmarks (Ctrl+B) and a chapters list in the sidebar | §8 | **Done (0.8.0)**, plus chapter keys and seek-bar marks. |
| 9 | OSD that shows the triggering shortcut | §8 | Done in the skeleton |
| 10 | Seek-bar **thumbnails** | §2 | **Done (0.8.0):** frames from a second libVLC instance, cached; on by default, can be switched off. |
| 11 | Subtitle **timeline** for drag-to-sync | §5 | **Done (0.8.0)** for subtitle files; embedded tracks need libVLC 4. |
| 12 | Audio **waveform** seek bar (music) | §5 | **Done (0.8.0)**, off by default (pro feature): Settings → Interface or Sidebar → Playback. |
| 13 | Sleep timer, reverse playback | §5 | Sleep timer **done**. Reverse is shown disabled: libVLC 3 can't do it for most formats. |
| 14 | Settings rebuild (12 categories, basics then Advanced, ⓘ on everything, accent picker) | §9 | **Done (0.7.0)**, with a remappable shortcuts dialog. |
| 15 | Separate Open, Convert and Stream dialogs | §7 | **Done (0.3.0).** |
| 16 | Onboarding (theme and shortcuts), drag-and-drop layout editor, profiles | §10 | Last: lowest demand |
| 17 | Music like a streaming app; **Spotify import** reconciled with local files | §6 (owner request) | **Done (0.11.0).** Passes the gate: it fixes the real pain of "my playlists live in Spotify, my files don't know them". Online and opt-in (off until you connect), read-only. **No downloading** from Spotify or YouTube: gaps offer play-there, a file you own, or a store. |

Features not on this list need a short proposal in `docs/` that answers the six gate questions, before anyone writes code.
