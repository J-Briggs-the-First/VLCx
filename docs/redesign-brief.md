# Redesign brief

This brief condenses Juxtopposed's video **"I Redesigned VLC After 25 Years"** (YouTube, 12 Oct 2026, 21 min, <https://www.youtube.com/watch?v=ERFeOgqk324>) and her Figma file **"VLC Redesign"** (<https://www.figma.com/community/file/1691465999134370980>, CC BY 4.0). The Figma exports in [`assets/`](../assets) are the visual reference. The guardrails cite this brief by section number (for example "brief §3").

It is a summary in our own words, written to drive engineering decisions. Watch the video for the full reasoning.

---

## §1 Visual identity (0:32 – 1:30)

- Keep the **orange traffic cone** and the **orange accent**. Backgrounds are neutral grey and black.
- Icons: modernise VLC's **two-tone grey and orange icons** and make them consistent. Use them in menus, where the icon is not itself clickable. Everywhere else, use a **monochrome** set.
- Shapes stay **rectangular but slightly less sharp**. Most players go round; VLC's rectangles are part of its personality. Use no pill shapes and no circular play button.
- Figma: `Settings - global.png`, `right-click menu.png`, `name=disc…png`, `name=ui…png`.

## §2 Player control bar (1:30 – 4:05)

- The **play button stays on the left**, a little bigger, with previous and next on either side of it. A centred play button makes the bar huge, hides the video and loses VLC's identity, and most people pause with the keyboard anyway.
- Fullscreen and settings move to the **right side**.
- "Toggle playlist" becomes a **Queue** icon on the right. Drag files into the queue or add them with buttons.
- The volume slider becomes a **full cone** that fills with the accent colour.
- The **seek bar is thick** and sits in a thin row that does not disrupt the video. Add **thumbnails while seeking**.
- **Top and bottom bars:** both show when the pointer is near them and disappear immediately when it moves away. This includes fullscreen, so the **title stays reachable in fullscreen**.
- Fullscreen and picture-in-picture icons may also live top-right. This one is open: up or down.
- Figma: `Player.png`, `Player-1…4.png`.

## §3 Tracks and menus (4:05 – 5:30)

- A **subtitle button** on the bottom right opens the list of subtitle tracks.
- An **audio button** next to it shows audio tracks **and the audio output device** (headphones or speakers).
- Video tracks get a tab in that popup, not a bar icon, because they are rarely used.
- The **top menu bar duplicates the right-click menu**. Remove it and keep a single "⋯" menu for media options and extra settings.
- Keep the **right-click menu** and clean it up. It is essential. Add **Hide UI (Ctrl+\\)**.
- Figma: `right-click menu.png`.

## §4 Subtitles workflow (5:30 – 6:25)

- **Add subtitles** opens a dialog with three scopes: this file, this folder, or this playlist. Sources are this computer or **OpenSubtitles**.
- Folder subtitles are **matched to episodes automatically**, with manual correction. The match is **remembered**.

## §5 Media sidebar: replaces "Adjustments and Effects" (6:25 – 9:18)

- The extended-settings dialog covers half the screen. Turn it into a **right-hand sidebar with four tabs: Playback, Video, Audio, Subtitles**.
- **Subtitles tab:** sliders for delay, speed and duration factor instead of typed values. Font, size (**relative or precise px**), outline and position. A **default track or language**. A **subtitle timeline** that shows when lines appear, so syncing is drag-to-align.
- **Presets per show:** save subtitle and audio settings plus the default tracks as a preset and reapply it to the next episode.
- **Audio tab:** default track, delay, equaliser (with friendly presets that have preview icons) and other filters.
- **Video tab:** filters with **previews**, plus flip, rotate, zoom, HDR, resolution and aspect ratio.
- **Playback tab:** speed, **reverse playback**, **sleep timer**, show subtitle timeline, **waveform on the seek bar**, and show metadata.
- Figma: `Subtitles.png`, `Property 1=expanded*.png`, `Frame 151*.png`, `Frame 159*.png`.

## §6 Library, queue and playlists (9:18 – 14:05)

- **Queue ≠ playlist.** The queue plays things automatically; playlists are saved collections.
- Library sections: **Home** (latest files, playlists and streams, plus continue watching), **Videos**, **Music** (songs, albums, artists, genres, with big cover art), **Network** (streams; paste an M3U URL to get an automatic playlist), **Playlists**, **Recent**, **Pins** (favourite folders and playlists).
- The library header has back and forward, a **clickable breadcrumb address bar**, an item count, **sort** (including **unwatched/watched first**), **view mode** (grid, list, details), **search**, and a "⋯" menu with *Add file / Add folder*.
- Open the library **from the player** by clicking the **show or folder title** at the top. A sidebar icon opens a **compact library panel** next to the video, and you drag items from it to the queue. A full-window library with a mini player stays available.
- **Continue where you left off** appears near the playback controls, not far away in a corner.
- Figma: `Player-2.png` (library grid with breadcrumb and watched progress).

## §7 Open Media (12:30 – 13:20)

- The all-in-one *Open Media* dialog (file, disc, network, capture × play, enqueue, stream, convert) is too complex. Split it into **separate, focused dialogs**: open file, open folder, network stream, capture device, clipboard, recent, **convert**, **stream to device**.

## §8 Bookmarks, chapters and OSD (14:56 – 15:35)

- **Ctrl+B creates a bookmark** instantly. Bookmarks and **chapters** are listed in the sidebar.
- When a shortcut triggers an action, the OSD shows **the shortcut that was pressed**, not just the action.

## §9 Settings (15:35 – 18:56)

- **Hotkeys get their own dialog**, with a direct menu entry.
- Each category page shows the **basic settings first, then Advanced** further down. Do not split them into separate "simple" and "all" trees.
- Clean up duplicates and inconsistent wording. Add an **ⓘ info icon** to every setting. **Use words, not numeric codes.** For example, subtitle auto-detect fuzziness becomes a dropdown with human labels.
- Categories: **General** (language, **Dark/Light/System**, **accent colour**, startup, diagnostics), **Interface**, **Privacy**, **Controls**, **Playback**, **Video**, **Audio**, **Subtitles** (including OSD), **Library**, **Network**, **Performance**, **Recording** (stream and cast), **Extensions** (add-ons; internal plugins move under Advanced).
- Figma: `Settings - global.png`, `Settings - audio.png`.

## §10 Customisation and onboarding (18:56 – 20:05)

- The layout editor becomes **one big drag-and-drop frame** over the player. Layouts can be saved per **profile**.
- About half of viewers want minimal customisation. Add an **onboarding screen** for theme choice and a short **shortcut intro**.
- The redesign is open source and free to use.
