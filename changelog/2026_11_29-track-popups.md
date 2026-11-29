# 2026-11-29 — Track popups (roadmap phase 1)

Subtitles and audio are now one click away (brief §3). The bar's audio and subtitle buttons open a popup with **Audio · Subtitles · Video** tabs. It covers track selection, the audio output device (headphones or speakers, without leaving the player), loading an external subtitle file, and subtitle and audio delay. VLC's B, V, G/H and J/K hotkeys now work, with the OSD naming the key. Version 0.2.0.

## Added

- **Engine** (`VlcPlayer`):
  - `audioTracks`, `subtitleTracks` and `videoTracks` (`{id, name}` lists; libVLC's "Disable" becomes "Off");
  - the selected track for each list (read and write);
  - `cycleAudioTrack()`, which skips "Off", and `cycleSubtitleTrack()`, which includes it;
  - `addSubtitleFile(url)`, using `libvlc_media_player_add_slave`;
  - `audioDevices` and `audioDevice`;
  - `subtitleDelay` and `audioDelay` in ms;
  - `trackName()`.

  Track lists refresh on libVLC's `ESAdded`, `ESDeleted` and `ESSelected` events, coalesced with a 50 ms timer. Devices refresh on `AudioDevice` events and whenever the popup opens. Delays and tracks reset for each new item, as in VLC.
- **UI:**
  - `controls/TrackPopup.qml`: tab strip styled after `Subtitles.png`; sections for track, output device, *Add subtitle file…* and delay (−/+ 50 ms; click the value to reset). Track names show the language first, with the track label as secondary text.
  - `controls/TrackRow.qml`.
  - New icons: check, plus, minus, video.
- **`Main.qml`:**
  - subtitle file dialog, filtered to `srt`, `ass`, `ssa`, `vtt`, `sub`, `idx`, `smi` and similar;
  - hotkeys B, V, G, H, J, K with OSD messages;
  - the bars stay visible while the popup is open, and Esc closes the popup before it leaves fullscreen.
- **Dev option:** `--panel audio|subtitles|video` opens the popup for screenshots.
- **Test:** `tests/tst_vlcplayer.cpp` is an integration test against the real libVLC. It generates a 30 s MKV with 2 audio tracks (eng/fre) and 2 SRT tracks (eng/spa) using ffmpeg, then checks:
  - the track lists;
  - B cycling (it never lands on "Off");
  - explicit subtitle selection;
  - V cycling to "Off";
  - adding an external `.srt` (it becomes a fourth subtitle entry and is selected);
  - delays, and their reset on a new item.

## Changed

- The audio and subtitle buttons are no longer placeholders. They show the accent colour while their tab is open.
- `guardrails/02-feature-parity.md`: subtitle, audio and video track selection and the audio output device are marked done. Add subtitle file, subtitle delay and audio delay are marked partial.
- `guardrails/04-interaction-and-controls.md`: B, V, G/H and J/K are marked ✓, and a new "Track popup" section was added.
- README: status, keyboard table, test description, `--panel`, `ffmpeg` added to the dependency line, roadmap phase 1 marked done.

## Notes

- **Verified:**
  - `ctest` passes 3/3 (the integration test ran fully and was not skipped);
  - offscreen screenshots of all three tabs with `build/multi.mkv`;
  - the Audio tab lists this machine's real PulseAudio outputs with the current one ticked;
  - the embedded subtitle renders on the video.
- **Not verified with real input:** clicking popup rows and buttons, and the hotkeys (logic is covered by the integration test, wiring by the QML smoke test).
- **Deliberate deviation:** B skips "Off" when cycling audio, because cycling into silence is never what people want. Audio can still be turned off from the popup.
- **Later phases:**
  - adding subtitles to a whole folder or playlist, episode auto-matching and OpenSubtitles (brief §4);
  - delay sliders, subtitle timeline and presets in the sidebar (brief §5).

## Files

`src/engine/VlcPlayer.{h,cpp}`, `src/main.cpp`, `qml/Main.qml`, `qml/Icons.qml`, `qml/controls/ControlBar.qml`, `qml/controls/TrackPopup.qml`, `qml/controls/TrackRow.qml`, `tests/tst_vlcplayer.cpp`, `tests/CMakeLists.txt`, `CMakeLists.txt`, `README.md`, `guardrails/02-feature-parity.md`, `guardrails/04-interaction-and-controls.md`
