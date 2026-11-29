# 2026-11-29 — Project foundation

This sets up VLCx as a standalone libVLC + Qt 6/QML app that modernises VLC's interface after Juxtopposed's redesign. It adds the research brief, the seven guardrails that keep the redesign faithful to VLC, the README, and the tech-stack decision. We chose a standalone libVLC app over a VLC 4 fork (the Hakone approach) because it builds from Ubuntu packages and keeps the codebase small and fully owned.

## Added

- `docs/redesign-brief.md`: the video's full transcript condensed into 10 numbered sections (§1–§10), with timestamps and links to the matching Figma PNGs.
- `guardrails/`:
  - `01-product-principles.md`: north star "VLC, but findable". Never remove a capability, only relocate it.
  - `02-feature-parity.md`: VLC 3 feature → VLCx location matrix, with status.
  - `03-design-system.md`: colour, shape, type and icon tokens sampled from the Figma exports (accent `#D37918`, text `#B8B8B8`, 9 accent colours).
  - `04-interaction-and-controls.md`: control-bar layout, auto-hide rules, VLC default hotkeys as a contract, documented VLCx additions (←/→, Ctrl+\\, Ctrl+B).
  - `05-architecture.md`: stack, layering rules, threading rules, the libVLC 3 rendering approach, and the changelog format.
  - `06-new-features-gate.md`: a six-question gate plus the ranked backlog from the video.
  - `07-legal-privacy-a11y.md`: CC BY attribution, LGPL obligations, VideoLAN trademark rules, no telemetry, accessibility checks.
- `README.md`: the idea, credits, relation to Hakone, tech stack, Linux build and run steps, developer options, troubleshooting, roadmap, contributing.
- `.gitignore`: `build/`, `assets/*.zip`.

## Notes

- **Stack:** Qt 6.4 QML + C++20 + libVLC 3.0.20 + CMake/Ninja, all from Ubuntu 24.04 packages. libVLC 4 (GPU output callbacks) is a later phase.
- **Ctrl+B is the one intentional hotkey deviation from VLC.** It adds a bookmark instantly (brief §8); VLC's bookmarks dialog moves to the sidebar.
- **Open questions for the project owner:**
  - the VLCx code licence (no `LICENSE` file yet);
  - a trademark review of the name "VLCx" before any public release;
  - whether fullscreen and PiP live top-right (Figma) or bottom-right (the video leaves this open).
- The project folder is not a git repository yet.

## Files

`README.md`, `.gitignore`, `docs/redesign-brief.md`, `guardrails/01…07-*.md`, `changelog/2026_11_29-project-foundation.md`
