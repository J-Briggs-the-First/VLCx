# 04 — Interaction and controls

## Player layout (brief §2, `assets/Player.png`)

```
┌ top bar ─────────────────────────────────────────────────────────────┐
│ [cone] [⋯]          Show / folder title (click → library)  [PiP][⛶] │   auto-hide
├──────────────────────────────────────────────────────────────────────┤
│                                video                                 │
├ bottom bar ──────────────────────────────────────────────────────────┤
│ [⏮][ ▶ ][⏭] 00:02:10 [████████ thick seek ─────────] 00:25:40       │
│                                  [cone vol] [audio][subs][⚙][queue] │   auto-hide
└──────────────────────────────────────────────────────────────────────┘
```

- **Left:** previous, **play** (wider rounded rectangle), next.
- **Middle:** current time, a **thick** seek bar, total length. Pointing at the bar shows a card with a picture of that moment, its time and its chapter (or the bookmark under the pointer). Chapters are small gaps in the bar and bookmarks are accent ticks above it. With the sound waveform on (Settings → Interface → Seek bar; for music or for everything), the bar grows from 12 to 22 px.
- **Right:** cone volume, then audio, subtitles, settings, queue. Fullscreen stays reachable from the top-right and from F or a double-click.
- Do not add an icon to the bar unless most users need it. Everything else goes in the right-click menu, the "⋯" menu or the sidebar ([`06`](06-new-features-gate.md)).

## Title bar (VLCx's own window frame)

The top bar **is** the window's title bar (`Player.png`): cone, ⋯, library, **folder** (the compact library beside the video), "folder › title", then minimise, maximise, fullscreen and close. There is one bar, not a desktop title bar with VLCx's bar beneath it.
- The title is plain text, not a button. Drag anywhere on the bar except the buttons to move the window, which the window manager carries out (snapping and workspaces work). Double-click anywhere on it, title included, to maximise, or to restore when it's already maximised.
- Resize from the window edges. A hairline border gives the frameless window an edge.
- Close turns red on hover, like every desktop's close button.
- Like the bottom bar, it hides during playback and returns when the pointer comes near (brief §2), including in fullscreen, where the window buttons give way to the exit-fullscreen button.
- **Settings → Interface → Window → "Use VLCx's title bar"** (on by default) switches back to the desktop's own title bar for anyone who prefers it, or for desktops without move and resize support.

## Music (phase 8)

- **Music never takes the window away.** Playing a song from the library (a list, an album, a playlist) keeps you where you are. A slim now-playing line above the bar (40 px, in line with the bar) shows a small cover (24 px), then the title, artist and album on one line, with ♥. The strip, or ⤢, opens the full now-playing screen, and **Esc or "‹ Back to library"** goes back. Video still takes the window.
- **Shuffle and repeat** sit beside the play controls when music plays. Shuffle is a real shuffle: every item once before any repeats, and Previous walks back through what played. Repeat cycles off → playlist → album → song.
- **The mouse wheel** changes the volume only over the video and the top and bottom bars. Over the library, lists and side panels it scrolls, even when the list is at its end.
- **Visualisation** (Settings → Interface → *Visualisation*, or the "✦ Aurora ▾" menu at the top right of the now-playing screen): *Aurora* (default), *Flames*, any from the visualisations folder, or *None, just the cover*.
  - A visual choice is always a menu with the current one ticked, never a button that cycles.
  - Scenes follow the music's loudness and beats, and run only while visible and playing.
  - With a scene, the song is a **small card at the lower left, just above the play bar**: cover about 96 px (72–112), then title, artist · album, genre · year, on a soft dark plate so it reads over any scene. With none, the cover stays large in the middle.
  - **Flames burn from the window's bottom edge, behind the control bar**, which turns see-through over them; they keep burning when the bar hides. Never on video.
  - New visualisations go in the **visualisations folder** as QML (docs/visualisations.md), not into the C++ unless they need it; *Reload visualisations* must pick up changes without a restart.
- **One song at a time.** VLCx never plays over another player: with *One player at a time* (on by default) it pauses other MPRIS players when it plays and pauses when one starts; handing a song to Spotify or YouTube Music pauses VLCx first. Opening VLCx again goes to the open window.
- **Playlist covers:** pointing at a playlist's cover (page header or tile) dims it and shows a round ✎ **Change cover** button in its middle (`CoverEditOverlay`), which opens the cover dialog. Keyboard focus shows it too. A Spotify playlist has **two independent covers**: VLCx's (yours, local) and Spotify's (refreshed on sync, read-only here). Syncing never replaces yours; *Use Spotify's cover* removes yours.

## Show and hide

- **The pointer hides with the controls** (over the video, whenever the bars have hidden during playback) and comes back on the next mouse move.

- Both bars are visible while paused, while the pointer is over a bar, and for **2 s** after the mouse moves.
- While playing with no movement, both hide. The cursor hides in fullscreen.
- Moving the pointer into the top or bottom 15 % of the window shows that bar right away. In fullscreen the title is therefore reachable.
- **Ctrl+\\** (Hide UI) keeps bars hidden until it is toggled again. The OSD still shows.

## Hotkeys: VLC defaults are the contract

VLC 3's default bindings must work unchanged. Check them against VLC with `vlc -H` (or Tools → Preferences → Hotkeys) before changing anything.

**Remapping (0.7.0).** Users can change any key in the Keyboard shortcuts dialog (F1). The defaults below are what *Reset all to VLC's keys* restores, and they live in one place: `kActions` in `src/settings/Hotkeys.cpp`. Rules:

- QML never hard-codes a remappable key: `Shortcut { sequence: Hotkeys.keys.<id> }`, and menus and tooltips show `Hotkeys.labels.<id>`. Only Esc and Menu/Shift+F10 are fixed.
- A key that is already used is never taken silently: the dialog names the action that has it and asks.
- A new action gets a `kActions` row (id, group, label, VLC default or empty).

| Action | Key | Skeleton |
|---|---|---|
| Play / pause | Space | ✓ |
| Stop | S | ✓ |
| Previous / next item | P / N | ✓ |
| Fullscreen / leave fullscreen | F / Esc (also double-click) | ✓ |
| Very short jump ±3 s | Shift+← / Shift+→ | ✓ |
| Short jump ±10 s | Alt+← / Alt+→ | ✓ |
| Medium jump ±1 min | Ctrl+← / Ctrl+→ | ✓ |
| Long jump ±5 min | Ctrl+Alt+← / Ctrl+Alt+→ | ✓ |
| Volume up / down | Ctrl+↑ / Ctrl+↓, mouse wheel on video | ✓ |
| Mute | M | ✓ |
| Faster / slower / normal speed | `+` / `-` / `=` | ✓ |
| Subtitle delay − / + (50 ms) | G / H | ✓ |
| Audio delay − / + (50 ms) | J / K | ✓ |
| Cycle audio / subtitle track | B / V (audio skips "Off") | ✓ |
| Aspect ratio / crop | A / C | ✓ |
| Zoom | Z | planned |
| Next frame | E | planned |
| Screenshot (VLC: snapshot): the video picture only, full size, no pointer or controls; Downloads/screenshots | Shift+S | ✓ |
| Next / previous chapter | Shift+N / Shift+P | ✓ |
| Record | Shift+R | blocked (libVLC 4) |
| Repeat mode / shuffle | L / R (L: off → playlist → **album** → song) | ✓ |
| Open file / folder / network / capture / clipboard | Ctrl+O / Ctrl+F / Ctrl+N / Ctrl+C / Ctrl+V | ✓ |
| Convert / stream | Ctrl+R / Ctrl+S | ✓ |
| Right-click menu from the keyboard | Menu key, Shift+F10 | ✓ |
| Media sidebar (Adjustments and Effects) | Ctrl+E | ✓ |
| Library (VLC: Media Library / Playlist) | Ctrl+L | ✓ |
| Settings (VLC: Preferences) | Ctrl+P | ✓ |
| Keyboard shortcuts | F1 | ✓ (VLC: Help) |
| Quit | Ctrl+Q | ✓ |

**VLCx additions.** Each one is justified in the brief and must not shadow a VLC default:

| Action | Key | Why |
|---|---|---|
| Short jump ±10 s | ← / → (no modifier, outside DVD menus) | Expected by modern-player users. It does not replace Alt+←/→. |
| Hide UI | Ctrl+\\ | Brief §3 and `right-click menu.png` |
| Volume up / down | ↑ / ↓ (no modifier; not while the library is open) | Expected by modern-player users. Separate actions, so VLC's Ctrl+↑/↓ still work. |
| Quick bookmark | Ctrl+B | Brief §8. VLC opens the bookmarks dialog with Ctrl+B; VLCx adds a bookmark instead and the dialog moves to the sidebar. **This is the one intentional deviation.** |

## Library, queue and resume (brief §6)

- **Opening the library:** the library button in the top bar, or **Ctrl+L**. With nothing playing, VLCx starts on the library's Home. While the library is open, the video plays on as a mini player above the bar; click it, or press Esc, to return.
- **Playing from the library:** this queues the rest of that list after the item, so the next episode follows.
- **Opening one file** (file dialog, drag-and-drop, *Open with*, the command line, recent media): the other playable files **in that folder only** (not subfolders) are queued around it in natural order, and playback starts at the chosen file. Previous and Next then work through the folder. By default only files of the same kind are queued (videos with videos, music with music). Settings → Playback → Queue offers "Everything playable" and "Just that file". Opening several files queues exactly those. *Play next* and *Add to queue* are on every item's menu (right-click or ⋯).
- **Compact library:** clicking the show/folder name at the top opens it beside the video, so you never have to leave the video.
- **Right-hand panels:** the sidebar (Ctrl+E), the queue and the folder panel share the right side, and one opens at a time.
- **Resume:** "Continue from 12:34?" sits right above the play button, not in a far corner, and waits 15 s with a visible countdown. It is offered when an item was left between 30 s and 92 %. Watched means 92 % or the end was reached.

## Media sidebar (brief §5)

- It opens from the bar's settings button or **Ctrl+E** (VLC's own shortcut for *Adjustments and Effects*). Esc closes it.
- It sits **beside** the video, not on top: the video area narrows. The bars stay visible while it is open.
- It has four tabs: **Playback**, **Video**, **Audio** and **Subtitles**.
- **Sliders:** every slider has an editable value box. Double-click a label to reset it.
- **Previews:** picture presets show live previews from the current frame, and equalizer presets show a small curve.
- **Presets:** the preset bar sits at the bottom. A preset tied to a folder applies when an item from that folder (or a sub-folder) starts, once per item.
- **Subtitle style** is drafted, then applied with one button. Applying restarts the engine at the same position, because libVLC 3 reads the style only at startup.

## Track popup (brief §3)

- One popup with **Audio · Subtitles · Video** tabs, anchored above the right end of the bar. The audio button opens it on Audio, and the subtitle button opens it on Subtitles. Pressing the same button again closes it. Clicking the video or pressing Esc also closes it.
- **Audio:** tracks, then output devices, then delay. **Subtitles:** tracks (including Off), *Add subtitle file…*, then delay. **Video:** tracks.
- Track names show the language first, with libVLC's track label as secondary text.
- The bars stay visible while the popup is open.

## OSD (brief §8)

Every hotkey action shows a short toast at the top of the video with the action **and the key that triggered it**, for example `Volume 80 %  ·  Ctrl+↑`. It disappears after 1.2 s.

## Right-click menu (`assets/right-click menu.png`)

Play · Stop · Previous · Next · Record · Hide UI · Playback ▸ · Video ▸ · Audio ▸ · Subtitle ▸ · More settings ▸ · Playlist ▸ · Open media ▸ · Quit. Each entry shows its shortcut on the right. Menu icons are two-tone: grey outline, accent fill.

- **Playback:** speed list, faster, slower, normal, ±10 s.
- **Video:** fullscreen, video track, aspect ratio, crop, fill window, snapshot.
- **Audio:** track, output device, stereo mode, mute, volume.
- **Subtitle:** track, add file, delay ±50 ms, reset.
- **More settings:** track panel, keyboard shortcuts, settings.
- **Playlist:** no loop, loop all, loop one, shuffle.
- **Open media:** the same list as the "⋯" menu.

## "⋯" menu (replaces the menu bar, brief §3)

Open file · Open folder · Network stream · Capture device · Open from clipboard · Recent media ▸ · Convert / save · Stream to network · Keyboard shortcuts · Settings · About · Quit. It contains no playback options, because those would repeat the right-click menu.

## Dialogs (brief §7)

Each former tab of VLC's *Open Media* window is its own small dialog: network, capture, convert, stream. A dialog does one thing, with one primary button (accent). Esc or ✕ closes it, and a running conversion or stream keeps going after its dialog closes.

## Check before merge

- [ ] Every action you added can be done by keyboard alone.
- [ ] No VLC default hotkey is rebound, except the documented Ctrl+B deviation (remappable like every other key).
- [ ] The OSD names the shortcut for every new hotkey.
- [ ] New keys go through `Hotkeys` (a `kActions` row), never a literal `sequence:`.
- [ ] Bars still auto-hide during playback and never cover the video while hidden.
