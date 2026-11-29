# 01 — Product principles

> **North star: "VLC, but findable."**
> VLCx keeps everything VLC can do and makes it easy to find. It modernises the interface. It does not reinvent the product.

These rules come from [`docs/redesign-brief.md`](../docs/redesign-brief.md). When a rule and a design idea conflict, the rule wins until this file is changed in a reviewed PR with a changelog entry.

## Rules

1. **Never remove a capability. Relocate it.**
   Every VLC 3 feature that users can reach today must stay reachable in VLCx. You may move a feature behind progressive disclosure: an "Advanced" section, a sidebar tab, or the right-click menu. You may not delete it. Track each feature's new home in [`02-feature-parity.md`](02-feature-parity.md).
2. **The video comes first.**
   Controls must not cover the picture while the user is watching. Bars are thin, auto-hide, and reappear on hover near their edge (brief §2).
3. **Keep VLC's personality.**
   - The cone and the orange accent stay the default.
   - Shapes are rectangular with small radii. No pills and no circular play button.
   - The play button stays on the **left** of the control bar.
   - Volume is drawn as a **cone**.
4. **One action, one obvious place, plus a keyboard shortcut and a right-click entry.**
   The duplicate top menu bar is gone (brief §3). Each action has a primary visual home, a right-click route, and (where VLC has one) a hotkey.
5. **Casual first, pro on demand.**
   The default UI serves "click a file, watch, done". Pro tools (filters, EQ, sync, codecs) live one deliberate step away: the sidebar, Advanced sections, or dialogs. They must never be more than **two clicks** from the player.
6. **Use human words.**
   Labels say what happens. Do not use numeric codes ("fuzziness 3"), internal module names, or jargon without an ⓘ explanation (brief §9).
7. **Remember the user's intent.**
   Choices about a show or folder (subtitle file, track language, delay, preset) are stored and re-applied. Users should not have to set the same thing every episode (brief §4, §5).
8. **The keyboard is the default.**
   VLC's default hotkeys keep working unchanged ([`04-interaction-and-controls.md`](04-interaction-and-controls.md)). The mouse is never required.
9. **The engine is VLC's engine.**
   Playback, codecs, protocols, filters and discovery come from libVLC. VLCx never re-implements them ([`05-architecture.md`](05-architecture.md)).
10. **Private by default.**
    No telemetry. Every online feature is opt-in ([`07-legal-privacy-a11y.md`](07-legal-privacy-a11y.md)).

## Check before merge

- [ ] No VLC capability became unreachable. The parity matrix is updated if anything moved.
- [ ] The change does not cover the video during playback, or it auto-hides.
- [ ] Rectangular style, left play button, cone volume and accent colour are intact.
- [ ] New actions have a hotkey (if VLC has one) and a right-click or "⋯" route.
- [ ] Labels are plain language, and new settings have an ⓘ description.
- [ ] A changelog entry is added or updated ([`05-architecture.md`](05-architecture.md#changelog)).
