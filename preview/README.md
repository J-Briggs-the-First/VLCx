# VLCx: progress preview (v0.15.0)

These screenshots were taken from the real app by [`tools/ui-check.sh`](../tools/ui-check.sh). The script builds a demo library (a show with eight episodes, a film, two music albums and a clip with two audio and two subtitle tracks), then drives VLCx on a virtual X11 display with real keyboard and mouse input: clicks, right-clicks, hover, drags and hotkeys. It checks the app's state after each step and saves a screenshot.

**Result: 135 of 135 checks pass, with no QML warnings** (X11 through Xvfb, rendering through Mesa).

To run it yourself:

```bash
tools/ui-check.sh
```

The script never touches your own settings, library or speakers. The design reference is Juxtopposed's [VLC Redesign](https://www.figma.com/community/file/1691465999134370980) (CC BY 4.0); see [`../assets`](../assets).

---

## Status

### ✅ Working: checked with real input in this run

| Area | What was checked |
|---|---|
| Player | Opening a file shows the player. The "Continue from 00:00:42?" prompt appears and *Resume* jumps there. Space pauses and plays; Ctrl+↑ raises the volume; M mutes; Alt+← jumps. The OSD names the key that was pressed. |
| Tracks | The subtitle button opens the track popup, picking Spanish switches subtitles, and Esc closes the popup. B switches the audio track to the French one. |
| Menus | Right-click opens the menu, hovering *Video* opens its submenu, and Esc closes them. The "⋯" menu opens the Network dialog, which accepts a typed address. Ctrl+R opens Convert. |
| View | F toggles fullscreen and Esc leaves it. Ctrl+\\ hides and shows the interface. |
| Media sidebar | Ctrl+E opens and closes it. The Subtitles, Video and Audio tabs work. The *Vivid* picture preset applies. H and H shift subtitles by +100 ms. |
| Queue | The queue button opens the panel with 4 items, and dragging the third row to the top reorders the queue (the playing item stays current). |
| Library | Ctrl+L opens it. Videos → Shows → The Wand → S01 shows the season grid, with watched episodes dimmed and progress lines. Clicking E05 plays it **and queues the whole season (8 items)**. |
| Compact library | Clicking the show name at the top opens the season beside the video. |
| Music | A song with embedded art opens the now-playing view (cover, title, artist, album, genre, year). Music → Albums shows cover art. The Network page opens. |
| Settings | Ctrl+P opens the Settings window on General. Clicking *Light* switches the whole app to the light theme and the blue swatch changes the accent. Clicking *Controls* changes the page, *Advanced options* opens, and typing "subtitle" in the search finds the settings on every page. Esc closes it. |
| Bookmarks and chapters | Ctrl+B adds "Bookmark 1" at 0:03 and it shows as a tick on the seek bar. Pointing at the seek bar shows a picture of that moment with its time and chapter ("The redesign"); clicking there seeks into that chapter. Shift+N and Shift+P move between chapters. Sidebar → Playback lists the three chapters and the bookmark; clicking the bookmark jumps back to 0:03. |
| Subtitle timeline and waveform | Sidebar → Subtitles shows the subtitle file's lines over the sound (the demo's sound comes in bursts exactly where the lines are). Dragging the strip 100 px to the right delays every line by about 2.6 s. A music track shows its waveform on the seek bar. |
| Identity | The top bar shows the VLCx cone. The "⋯" menu opens, and About shows the cone, version 0.9.0, the design credit and the trademark note. |
| Install (outside the check) | `tools/install.sh --prefix <scratch>` installs the binary, menu entry, icons and metainfo; the installed `vlcx` runs on its own; `--uninstall` removes it all. |
| Music and Spotify | Against a stand-in Spotify server (`tools/fake-spotify.py`, nothing reaches the real one): Music → Playlists → Import from Spotify, paste a Client ID, **Connect** (sign-in with a PKCE check), choose Liked Songs and Road Trip, **Import**. Liked Songs: 4 found, 1 missing. Road Trip: 3 found, 1 to check (a live version), 1 missing (in red, with Spotify, YouTube Music, choose-a-file and store buttons). Confirming the likely match and pressing **Play** queues the 4 songs you have, in Spotify's order. A ♥ adds a song to Liked, and the album page shows its cover, details, Play and Shuffle. |
| Music stays in the library | Playing a rebuilt playlist keeps the library open with a now-playing strip. Shuffle and repeat (playlist, album, song) are beside the play button. The full screen shows the aurora, and Esc goes back. The desktop's media controls (MPRIS) answer on the check's private D-Bus. Playlist tiles rename and reorder. |
| Visuals and covers | The now-playing screen shows the song as a small card above the play bar. The visualisation menu switches to *Flames*: the control bar turns see-through over them, and they keep burning when it hides. *None* brings back the centred cover. *Star field*, an example from the visualisations folder, appears after *Reload visualisations* and loads. Pointing at a playlist tile's cover, or the playlist page's big cover, shows *Change cover* in the middle, and clicking it opens the cover dialog with the VLCx cover and Spotify's side by side; Esc closes it. |
| Title bar | The top bar is the window's title bar, with minimise, maximise, fullscreen and close (close turns red on hover). Not checkable on the virtual display: moving and maximising need a window manager, so try them on a real desktop. |
| Folder queue | Opening one episode queues the rest of its season folder (same kind, natural order), so Previous and Next work straight away. |
| Shortcuts | F1 opens the Keyboard shortcuts dialog. *Find by key* with M shows just Mute. Searching "mute", clicking Mute's row and pressing U remaps it, and the Changed group shows 1. Pressing S (used by Stop) shows the conflict bar instead of taking it. After closing the dialog, **U mutes** and the menus show U; resetting brings back M. |

### 🟡 Built and covered by automated tests, but not checked against real hardware or services here

- Discovering and browsing a real **UPnP/DLNA server** or **SMB share** (none on this network). SMB playback also needs `vlc-plugin-samba`.
- **Webcam** capture (none attached) and **streaming to another device** on the LAN. The stream was only read back locally.
- **Sound output:** the check runs with sound off. Device switching was tested against this machine's real PulseAudio outputs.
- **Dropping files from a file manager** and the **system file and folder pickers** (they open outside the app window).
- **Subtitle timeline for subtitles inside the video file** (MKV tracks): libVLC 3 can't list their lines, so the timeline works with subtitle files only.
- **Seek-bar pictures on long or high-resolution files**: checked on short 720p clips; a two-hour film takes a while to fill in (the spot under the pointer goes first).
- **Wayland**, and **4K playback** performance (each frame is copied once on the CPU with libVLC 3).

### ⬜ Not built yet (next phases)

| Phase | Scope |
|---|---|
| 0 | Licence, CI, trademark review with VideoLAN, translations (before any public release) |
| 9 | libVLC 4 (zero-copy GPU video, **recording**) |
| 10 | Flatpak and distribution packages (the AppImage recipe exists but hasn't been built yet) |
| 11–13 | Windows (then macOS), Android, Web (site and VLCx Remote) |
| Later | Onboarding, drag-and-drop layout editor and profiles (brief §10) |

Plans and "done when" for each: [docs/roadmap.md](../docs/roadmap.md).

**Not possible with libVLC 3:** recording, reverse playback, and changing subtitle speed or duration during playback. These are shown disabled or left out, and recorded in the [parity matrix](../guardrails/02-feature-parity.md).

### Found and fixed by this check

1. **Opening a file left the library in front.** If the library was open and you opened something any other way (Ctrl+O, a drop, the Network dialog, the command line), it kept covering the video. It now closes whenever new media is opened, but not when an episode simply advances while you browse.
2. **Esc didn't close the track popup.** Qt Quick pauses window shortcuts while a popup is open, and the popup never had keyboard focus. It now takes focus, so Esc closes it, and B and the other keys work again afterwards.
3. **Settings controls sat right after their labels** instead of lining up on the right as in `Settings - global.png`, and a three-way choice with long names was cut off ("Show an empty…"). Controls now align right, and long choices use a dropdown.
4. **The light theme's selected items were unreadable:** chips, switches and swatches used a near-black shade of the accent. On light they now use a pale tint.
5. **The chapter didn't follow a click on the seek bar while paused.** libVLC sends no time event when paused, so the chapter (and Shift+N from there) stayed on the old one. Seeking and jumping now update it directly.

---

## Gallery

### Player

| | |
|---|---|
| ![Resume prompt](screens/01-player-resume-prompt.jpg) **Continue watching:** the prompt sits above the play button with a 15 s countdown | ![Paused](screens/02-paused-with-osd.jpg) **Space** pauses; the OSD names the key |
| ![Jump](screens/03-jump-osd.jpg) **Alt+←** jumps 10 s back | ![Hide UI](screens/08-hide-ui.jpg) **Ctrl+\\** hides the interface |

### Tracks and menus

| | |
|---|---|
| ![Track popup](screens/04-track-popup-subtitles.jpg) **Subtitles** popup: tracks, add file, delay | ![Audio hotkey](screens/05-audio-track-hotkey-osd.jpg) **B** cycles audio tracks (here, French commentary) |
| ![Right-click menu](screens/06-right-click-menu.jpg) **Right-click menu**, laid out like `right-click menu.png` | ![Video submenu](screens/07-right-click-video-submenu.jpg) **Video** submenu: aspect, crop, fill, snapshot |
| ![More menu](screens/20-more-menu.jpg) The single **"⋯" menu** that replaces VLC's menu bar | ![Network dialog](screens/21-network-dialog.jpg) **Open network stream** |
| ![Convert dialog](screens/22-convert-dialog.jpg) **Convert / save** (Ctrl+R) | |

### Media sidebar (Ctrl+E)

| | |
|---|---|
| ![Subtitles tab](screens/09-sidebar-subtitles.jpg) **Subtitles:** language, ±10 s delay slider, appearance | ![Video looks](screens/10-sidebar-video-looks.jpg) **Video:** picture presets previewed on the current frame |
| ![Vivid applied](screens/11-sidebar-vivid-applied.jpg) *Vivid* applied | ![Audio tab](screens/12-sidebar-audio-eq.jpg) **Audio:** track, delay, equalizer presets with curve previews |

### Queue and library

| | |
|---|---|
| ![Queue](screens/13-queue-panel.jpg) **Queue** panel | ![Queue after drag](screens/14-queue-after-drag.jpg) After **dragging** E07 to the top |
| ![Library home](screens/15-library-home.jpg) **Home:** continue watching, recently added, mini player | ![Videos](screens/16-library-videos.jpg) **Videos** |
| ![Season grid](screens/17-library-season-grid.jpg) **Season grid** (compare `Player-2.png`): watched dimmed, progress lines | ![Playing from library](screens/18-playing-from-library.jpg) Playing E05; the season is queued |
| ![Folder panel](screens/19-folder-panel.jpg) **Compact library:** click the show name | |

### Music and network

| | |
|---|---|
| ![Now playing](screens/23-now-playing.jpg) **Now playing:** cover art from the file's tags | ![Albums](screens/24-library-music-albums.jpg) **Music → Albums** |
| ![Network](screens/25-library-network.jpg) **Network:** servers on your network, browse an address, saved streams | |

### Settings and keyboard shortcuts

| | |
|---|---|
| ![Settings](screens/26-settings-general.jpg) **Settings** (Ctrl+P), compare `Settings - global.png`: categories on the left, basics first, ⓘ on every setting | ![Light theme](screens/27-settings-light-blue.jpg) **Light** theme with the **blue** accent |
| ![Search](screens/28-settings-search.jpg) **Search** across every page; each result names its page and section | ![Player light](screens/29-player-light.jpg) The player in the light theme |
| ![Shortcuts](screens/30-shortcuts-dialog.jpg) **Keyboard shortcuts** (F1): groups on the left, keys as keycaps | ![Find by key](screens/31-shortcuts-find-by-key.jpg) **Find by key:** press M to see what it does |
| ![Shortcut conflict](screens/32-shortcut-conflict.jpg) Taking a key that is already used asks first | ![Title bar](screens/40-title-bar.jpg) **One bar on top:** cone, menu, library, title, and the window buttons |

### Seek bar, bookmarks, chapters and timeline

| | |
|---|---|
| ![Bookmark added](screens/33-bookmark-added.jpg) **Ctrl+B** adds a bookmark instantly | ![Seek preview](screens/34-seek-preview.jpg) **Pointing at the seek bar:** a picture of that moment, its time and chapter; chapters are gaps in the bar, the bookmark an accent tick |
| ![Chapter OSD](screens/35-chapter-osd.jpg) **Shift+N** jumps to the next chapter | ![Sidebar bookmarks](screens/36-sidebar-bookmarks.jpg) **Sidebar → Playback:** chapters (the playing one highlighted) and bookmarks |
| ![Subtitle timeline](screens/37-subtitle-timeline.jpg) **Subtitle timeline:** each line over the sound; here they line up | ![Timeline dragged](screens/38-timeline-dragged.jpg) After **dragging** the strip: every line 2.6 s later, out of step with the sound |
| ![Music waveform](screens/39-waveform-music.jpg) **Sound waveform** on the seek bar for music | ![About](screens/41-about-cone.jpg) **About** with VLCx's own cone (also in the top bar, the menu and the taskbar) |

### Music and Spotify import

| | |
|---|---|
| ![Playlists](screens/42-music-playlists.jpg) **Music → Playlists** before importing | ![Connect](screens/43-spotify-connect.jpg) **Connect:** what is read, and Spotify's one-time app setup |
| ![Choose](screens/44-spotify-choose.jpg) **Choose** Liked Songs and playlists | ![Imported](screens/45-spotify-imported.jpg) **Imported:** found, to check, missing |
| ![Gaps](screens/46-spotify-playlist-gaps.jpg) **A rebuilt playlist:** the missing song in red with its buttons; a likely match to confirm | ![Album](screens/56-music-album.jpg) **Album page:** cover, details, Play and Shuffle; ♥ on songs |

### Music, round two

| | |
|---|---|
| ![Strip](screens/47-music-keeps-library.jpg) **Music keeps you in the library:** the slim now-playing line, and shuffle and repeat beside the play button | ![Aurora](screens/48-now-playing-aurora.jpg) **Now playing** with the aurora: the song is a small card above the play bar; Esc or "‹ Back to library" goes back |
| ![Tile menu](screens/54-playlist-tile-menu.jpg) **Playlist tiles:** rename, change the cover, reorder | ![Cover dialog](screens/55-cover-dialog.jpg) **The cover dialog:** your VLCx cover and Spotify's, kept apart; a picture or a song's album art |

### Visuals

| | |
|---|---|
| ![Menu](screens/49-visualisation-menu.jpg) **The visualisation menu:** Aurora, Flames or none; reload and open the visualisations folder | ![Flames](screens/50-now-playing-flames.jpg) **Flames:** blue flames from the bottom edge, smoke and embers rising, behind a see-through bar |
| ![Flames, controls hidden](screens/51-flames-controls-hidden.jpg) **…still burning** when the controls hide | ![From the folder](screens/52-now-playing-from-folder.jpg) **From the visualisations folder:** the *Star field* example, after *Reload visualisations* |
| ![Change cover](screens/57-header-change-cover.jpg) **Change cover:** point at a playlist's cover; the round ✎ is in the middle (tiles too: [53](screens/53-tile-change-cover.jpg)) | |
