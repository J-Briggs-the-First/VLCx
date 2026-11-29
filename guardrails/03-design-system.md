# 03 — Design system

These tokens were sampled from the Figma exports in [`assets/`](../assets) (Juxtopposed, CC BY 4.0). Code must use the tokens in [`qml/Theme.qml`](../qml/Theme.qml) and never inline hex values. **Any visual deviation from the Figma must name the PNG it deviates from, and say why, in the PR or changelog.**

## Colour: dark theme (default)

| Token | Hex | Use |
|---|---|---|
| `video` | `#090909` | Behind the video, the bottom bar row, input wells |
| `base` | `#0E0E0E` | Window and settings content background |
| `surface` | `#181818` | Sidebars, menus, panels |
| `raised` | `#232323` | Buttons, hovered rows, "Advanced options" bar |
| `track` | `#313131` | Seek and volume track, toggle "off" knob |
| `border` | `#2A2A2A` | Hairlines and dividers (1 px) |
| `text` | `#B8B8B8` | Body text and icons |
| `textStrong` | `#E6E6E6` | Titles, active items |
| `textMuted` | `#717171` | Secondary labels, window-control glyphs |
| `accent` | `#D37918` | VLC orange: progress, active tab, toggles "on" |
| `accentSoft` | `#371F06` | Selected segment or toggle background (accent at about 20 %) |

**Light theme:** same token names, defined in `Theme.qml` (base `#F4F4F4`, surface `#FFFFFF`, text `#2A2A2A`). Theme modes are **Dark / Light / System**.

### Accent palette (Settings → General → Accent colour)

`orange #D37918` (default) · `red #A03B26` · `olive #8C721B` · `green #147427` · `teal #137A96` · `blue #134396` · `purple #6631B5` · `pink #AA3C80` · `grey #7D7D7D`

`accentSoft` is always derived from the accent: `Qt.darker(accent, 3.8)` or about 20 % opacity on `base`.

## Shape

| Token | Value | Use |
|---|---|---|
| `radiusSm` | 4 px | Buttons, inputs, seek bar, swatches |
| `radiusMd` | 6 px | Menus, popups, segmented controls |
| `radiusLg` | 12 px | Panels, settings cards, dialogs |

- **No pills and no circles** for primary controls. The play button is a rounded rectangle (`Player.png`).
- Toggles are two squares with an ON/OFF label beside the knob (`Settings - global.png`), not an iOS-style switch.

## Type

- **Inter** with a system sans-serif fallback. The app never fails if Inter is missing.
- Sizes: 11 (captions, time), 13 (body), 15 (section headers), 20 (page titles).
- Numbers that change (time, values) should use tabular figures so they don't jitter: `font.features: { "tnum": 1 }` once the Qt baseline is ≥ 6.6. On Qt 6.4, rely on the font's default tabular digits (Inter, Noto Sans).

## Spacing and sizing

- 4 px grid. The control bar row is **36 px** high (thin, `Player.png`), and the seek bar is **12 px** thick.
- Hit targets are at least 28×28 px, even when the glyph is 16 px.

## Icons

- **Monochrome** (`text` colour, `textStrong` on hover, `accent` when active) for every clickable control.
- **Two-tone** (grey outline plus orange fill detail) only in menus and lists where the icon is a label, not a button (`right-click menu.png`).
- Stroke style: 1.5 px at 20 px, square caps, slightly rounded joins. Icons are **original SVG path data** in [`qml/Icons.qml`](../qml/Icons.qml), drawn by `controls/Icon.qml` with Qt Quick Shapes (no SVG plugin needed). Do not copy VideoLAN artwork ([`07`](07-legal-privacy-a11y.md)).

## App mark: Juxtopposed's cone

VLC's identity *is* the orange traffic cone. VLCx uses **Juxtopposed's redesigned cone** from the Figma file (top-left of every player frame; CC BY 4.0, adapted):
- one flat colour;
- three pieces: a rounded tip, a middle band and a flared base;
- two stripes cut out as arcs that sag towards the middle, like a real cone seen from slightly above.

**In the app the cone takes the accent colour**, orange by default, as it turns pink or purple in her other frames.

| Use | File (from `tools/make-icons.py`) |
|---|---|
| In the app: title bar (20 px), About (64 px) | the vector `cone` in `qml/Icons.qml` (`make-icons.py --qml`), drawn in `Theme.accent` |
| App icon (Linux hicolor 16–1024 px, scalable SVG) | `resources/branding/hicolor/`, `vlcx.svg`, in VLC orange `#D37918` |
| Symbolic (GNOME, monochrome) | `vlcx-symbolic.svg` |
| Window and taskbar icon | `vlcx-256.png` (Qt resource) |
| Windows, macOS | `vlcx.ico` (16–256), `vlcx.icns` |
| Web | the cone on the app's dark tile: `web/favicon.svg`, `favicon.ico`, `apple-touch-icon.png`, `icon-192/512.png`, maskable, `site.webmanifest` |
| Android | `android/ic_launcher_foreground.png` (108 dp, safe zone), dark background, round |

The geometry was measured from her 4K export (`assets/Player-4.png`) and lives only in `tools/make-icons.py`. Change it there and regenerate; never hand-edit the outputs, and never import VideoLAN's icon files ([`07`](07-legal-privacy-a11y.md#trademarks)).

## Accent-coloured controls

As in `Player-1.png` and `Player-3.png`, three controls carry the accent (VLC orange by default):
- **Play/pause:** a rounded rectangle filled with the accent, with a dark glyph.
- **Seek bar:** the current-position handle is the accent, and the played part is a deep shade of it (`Theme.accentSoft`). With the sound waveform on, the played part is drawn in the accent.
- **Volume cone:** fills with the accent.

Everything else stays neutral grey, so the accent marks only "what's playing and where".

## Motion

- Bars fade in 120 ms and out 200 ms. Nothing bounces.
- Respect a "reduce motion" setting (planned): when it is on, all durations are 0.

## Check before merge

- [ ] No raw hex or pixel radius in QML outside `Theme.qml`.
- [ ] Works in Dark and Light, and with a non-orange accent.
- [ ] Interactive elements meet the minimum hit size.
- [ ] Deviations from the Figma are named with a PNG reference.
