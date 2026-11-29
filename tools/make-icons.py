#!/usr/bin/env python3
"""VLCx icon set: Juxtopposed's cone from the "VLC Redesign" Figma file (CC BY 4.0, adapted).

Her cone (top-left of every player frame, e.g. assets/Player-4.png) is one flat colour in three
pieces: a rounded tip, a middle band and a flared base. The two stripes are cut-outs whose edges sag
towards the middle, as on a real cone seen from slightly above. It takes the accent colour (orange by
default; pink and purple in her other frames). The geometry below was measured from her 4K export and
redrawn as vectors. It is not VideoLAN's artwork (guardrails/07).

One geometry, written out as SVG and rasterised with Pillow (8x supersampled), so every size matches.
Run from the repository root:

    python3 tools/make-icons.py            # all files in resources/branding/
    python3 tools/make-icons.py --qml      # print the 20x20 path for qml/Icons.qml ("cone")
"""

import sys
from pathlib import Path
from PIL import Image, ImageDraw

OUT = Path(__file__).resolve().parent.parent / "resources" / "branding"

ORANGE = "#D37918"   # her accent, and Theme.accents.orange
DARK = "#0E0E0E"     # Theme.base: tiles behind the cone (favicon, Android, touch icon)
MONO = "#BEBEBE"     # symbolic icon (GNOME recolours it)

# Measured on her 4K frame: a 72 x 84 box (x 2..74, y 2..86), centre line x = 38.
# Each piece is a closed path of ("M"|"L", x, y) and ("Q", cx, cy, x, y) segments.
PIECES = [
    # Tip: rounded top, flat bottom
    [("M", 30.0, 15.8), ("L", 34.0, 5.2), ("Q", 38.0, 0.2, 42.0, 5.2), ("L", 46.0, 15.8)],
    # Middle band: top edge sags 3.4, bottom edge 4 (perspective)
    [("M", 25.6, 29.6), ("Q", 38.0, 36.4, 50.4, 29.6), ("L", 54.6, 45.0), ("Q", 38.0, 53.0, 21.4, 45.0)],
    # Base: flared, shoulders either side of a deep stripe edge, small rounded feet
    [("M", 10.2, 53.0), ("L", 18.4, 53.0), ("Q", 38.0, 76.6, 57.6, 53.0), ("L", 65.8, 53.0),
     ("L", 73.6, 84.0), ("Q", 74.0, 86.0, 72.0, 86.0), ("L", 4.0, 86.0), ("Q", 2.0, 86.0, 2.4, 84.0)],
]
BOX = (2.0, 2.0, 74.0, 86.0)
CX, CY = 38.0, 44.0


def transform(scale, ox, oy):
    return lambda x, y: (ox + x * scale, oy + y * scale)


def fit(size, pad):
    """Scale and offset that centre the cone in a size x size canvas, leaving `pad` (fraction) free."""
    scale = size * (1 - 2 * pad) / (BOX[3] - BOX[1])
    return scale, size / 2 - CX * scale, size / 2 - CY * scale


def svg_path(tr, decimals=2):
    f = lambda v: f"{v:.{decimals}f}".rstrip("0").rstrip(".")
    parts = []
    for piece in PIECES:
        for seg in piece:
            if seg[0] in ("M", "L"):
                x, y = tr(seg[1], seg[2])
                parts.append(f"{seg[0]}{f(x)} {f(y)}")
            else:
                cx, cy = tr(seg[1], seg[2])
                x, y = tr(seg[3], seg[4])
                parts.append(f"Q{f(cx)} {f(cy)} {f(x)} {f(y)}")
        parts.append("Z")
    return " ".join(parts)


def polygons(tr, steps=20):
    out = []
    for piece in PIECES:
        pts, cur = [], None
        for seg in piece:
            if seg[0] in ("M", "L"):
                cur = (seg[1], seg[2])
                pts.append(tr(*cur))
            else:
                (cx, cy), end = (seg[1], seg[2]), (seg[3], seg[4])
                for i in range(1, steps + 1):
                    t = i / steps
                    x = (1 - t) ** 2 * cur[0] + 2 * (1 - t) * t * cx + t ** 2 * end[0]
                    y = (1 - t) ** 2 * cur[1] + 2 * (1 - t) * t * cy + t ** 2 * end[1]
                    pts.append(tr(x, y))
                cur = end
        out.append(pts)
    return out


def svg(colour=ORANGE, size=256, pad=0.07, tile=None, title="VLCx"):
    tr = transform(*fit(size, pad))
    rect = f'  <rect width="{size}" height="{size}" rx="{size * 0.22:.0f}" fill="{tile}"/>\n' if tile else ""
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {size} {size}" width="{size}" height="{size}">\n'
            f"  <title>{title}</title>\n{rect}"
            f'  <path fill="{colour}" d="{svg_path(tr)}"/>\n</svg>\n')


def render(size, colour=ORANGE, pad=0.07, tile=None, radius=0.22):
    ss = 8
    big = size * ss
    img = Image.new("RGBA", (big, big), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    if tile:
        d.rounded_rectangle((0, 0, big - 1, big - 1), radius=int(radius * big), fill=tile)
    for poly in polygons(transform(*fit(big, pad))):
        d.polygon(poly, fill=colour)
    return img.resize((size, size), Image.LANCZOS)


def main():
    if "--qml" in sys.argv:
        # 20 x 20 grid of qml/Icons.qml, 1 px margin top and bottom
        print(svg_path(transform(*fit(20, 0.05)), decimals=2))
        return

    OUT.mkdir(parents=True, exist_ok=True)
    for stale in ("vlcx-small.svg", "vlcx-64.png"):   # earlier set (phase 7): her cone needs neither
        (OUT / stale).unlink(missing_ok=True)
    (OUT / "vlcx.svg").write_text(svg())
    (OUT / "vlcx-symbolic.svg").write_text(svg(MONO, size=16, pad=0.03, title="VLCx (symbolic)"))

    # Linux hicolor theme sizes: the bare cone, like VLC's own icon
    for size in (16, 22, 24, 32, 48, 64, 128, 256, 512, 1024):
        p = OUT / "hicolor" / f"{size}x{size}" / "apps"
        p.mkdir(parents=True, exist_ok=True)
        render(size, pad=0.04 if size <= 24 else 0.07).save(p / "vlcx.png")

    # Windows .ico and macOS .icns
    render(256).save(OUT / "vlcx.ico", sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)])
    try:
        render(1024, pad=0.1).save(OUT / "vlcx.icns")
    except Exception as e:   # older Pillow builds can't write ICNS; macOS tooling can make it from the PNGs
        print("icns skipped:", e)

    # Web: the cone on the app's dark tile, as in her title bar, so it shows on any tab colour
    web = OUT / "web"
    web.mkdir(exist_ok=True)
    (web / "favicon.svg").write_text(svg(tile=DARK, pad=0.16))
    render(48, tile=DARK, pad=0.14).save(web / "favicon.ico", sizes=[(16, 16), (32, 32), (48, 48)])
    render(180, tile=DARK, pad=0.18, radius=0).save(web / "apple-touch-icon.png")
    render(192, tile=DARK, pad=0.16).save(web / "icon-192.png")
    render(512, tile=DARK, pad=0.16).save(web / "icon-512.png")
    render(512, tile=DARK, pad=0.26, radius=0).save(web / "icon-maskable-512.png")
    (web / "site.webmanifest").write_text(
        '{\n  "name": "VLCx",\n  "short_name": "VLCx",\n  "icons": [\n'
        '    { "src": "icon-192.png", "sizes": "192x192", "type": "image/png" },\n'
        '    { "src": "icon-512.png", "sizes": "512x512", "type": "image/png" },\n'
        '    { "src": "icon-maskable-512.png", "sizes": "512x512", "type": "image/png", "purpose": "maskable" }\n'
        '  ],\n  "theme_color": "#0E0E0E",\n  "background_color": "#0E0E0E",\n  "display": "standalone"\n}\n')

    # Android adaptive icon: 108 dp foreground with the cone inside the 66 dp safe zone, dark background
    android = OUT / "android"
    android.mkdir(exist_ok=True)
    render(432, pad=0.25).save(android / "ic_launcher_foreground.png")
    render(192, tile=DARK, pad=0.2, radius=0.5).save(android / "ic_launcher_round.png")
    (android / "ic_launcher_background.xml").write_text(
        '<?xml version="1.0" encoding="utf-8"?>\n<shape xmlns:android="http://schemas.android.com/apk/res/android" android:shape="rectangle">\n'
        '    <solid android:color="#0E0E0E"/>\n</shape>\n')

    # Window and taskbar icon (Qt here has no SVG plugin); the in-app mark is the vector "cone" in Icons.qml
    render(256).save(OUT / "vlcx-256.png")
    print("wrote", OUT)


if __name__ == "__main__":
    main()
