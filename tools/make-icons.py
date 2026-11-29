#!/usr/bin/env python3
"""VLCx icon set: an original, modernised traffic cone (guardrails/07: not VideoLAN's artwork).

One geometry, written out as SVG and rasterised with Pillow (supersampled for smooth edges), so every
size matches. Run from the repository root:

    python3 tools/make-icons.py

Writes resources/branding/: SVGs (full, small, symbolic, favicon), hicolor PNGs 16-1024, vlcx.ico
(Windows), vlcx.icns (macOS), web favicons and manifest icons, and an Android adaptive foreground.

Design (guardrails/03): VLC's orange cone and reflective bands kept; drawn flat with two facets (lit
left, shaded right), a rounded tip and a slim dark base in the app's neutral greys; no gradients, no
outline, so it reads at 16 px and on light or dark panels.
"""

from pathlib import Path
from PIL import Image, ImageDraw

OUT = Path(__file__).resolve().parent.parent / "resources" / "branding"

# Palette: VLC orange, slightly richer than the UI accent (#D37918) so the icon holds up on light docks.
ORANGE_LIT = "#F7911E"
ORANGE_SHADE = "#DE7410"
BAND_LIT = "#FBF7F1"
BAND_SHADE = "#E4DDD2"
BASE = "#363636"
BASE_TOP = "#4C4C4C"
MONO = "#BEBEBE"   # symbolic icon (GNOME recolours it)

S = 256.0           # design grid
TIP_Y, FOOT_Y = 26.0, 204.0
FOOT_HALF, TIP_HALF = 66.0, 15.0     # half-widths at the foot and just under the tip
CX = S / 2


def half_width(y):
    """Half-width of the cone body at height y (straight sides)."""
    t = (y - (TIP_Y + 12)) / (FOOT_Y - (TIP_Y + 12))
    return TIP_HALF + (FOOT_HALF - TIP_HALF) * max(0.0, min(1.0, t))


def body_points(steps=24):
    """Cone outline: straight sides, rounded tip (quadratic through the apex)."""
    y0 = TIP_Y + 12
    pts = [(CX - FOOT_HALF, FOOT_Y), (CX - TIP_HALF, y0)]
    # quadratic from left shoulder to right shoulder with control point above the apex
    p0, c, p2 = (CX - TIP_HALF, y0), (CX, TIP_Y - 10), (CX + TIP_HALF, y0)
    for i in range(1, steps):
        t = i / steps
        x = (1 - t) ** 2 * p0[0] + 2 * (1 - t) * t * c[0] + t ** 2 * p2[0]
        y = (1 - t) ** 2 * p0[1] + 2 * (1 - t) * t * c[1] + t ** 2 * p2[1]
        pts.append((x, y))
    pts += [(CX + TIP_HALF, y0), (CX + FOOT_HALF, FOOT_Y)]
    return pts


def band(y_top, y_bottom):
    return [(CX - half_width(y_top), y_top), (CX + half_width(y_top), y_top),
            (CX + half_width(y_bottom), y_bottom), (CX - half_width(y_bottom), y_bottom)]


def left_half(poly):
    """Clip a convex polygon to x <= CX (the lit facet)."""
    out = []
    n = len(poly)
    for i in range(n):
        a, b = poly[i], poly[(i + 1) % n]
        ina, inb = a[0] <= CX, b[0] <= CX
        if ina:
            out.append(a)
        if ina != inb:
            t = (CX - a[0]) / (b[0] - a[0])
            out.append((CX, a[1] + t * (b[1] - a[1])))
    return out


def shapes(variant):
    """List of (kind, points or rect, colour). variant: 'full', 'small' (≤32 px), 'mono'."""
    if variant == "small":
        bands = [band(112, 146)]                      # one wide band survives at 16 px
    else:
        bands = [band(84, 106), band(140, 164)]
    base = (CX - 96, FOOT_Y - 6, CX + 96, FOOT_Y + 24)   # slim slab the cone stands in
    out = []
    if variant == "mono":
        out.append(("rect", base, MONO))
        out.append(("poly", body_points(), MONO))
        for b in bands:
            out.append(("cut", b, None))              # bands as holes
        return out
    out.append(("rect", base, BASE))
    out.append(("rect", (base[0], base[1], base[2], base[1] + 6), BASE_TOP))
    body = body_points()
    out.append(("poly", body, ORANGE_SHADE))
    out.append(("poly", left_half(body), ORANGE_LIT))
    for b in bands:
        out.append(("poly", b, BAND_SHADE))
        out.append(("poly", left_half(b), BAND_LIT))
    return out


# ---- SVG --------------------------------------------------------------------------------------

def svg(variant, title="VLCx"):
    parts = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {int(S)} {int(S)}" width="{int(S)}" height="{int(S)}">',
             f"  <title>{title}</title>"]
    if variant == "mono":
        # Body with the bands cut out (even-odd), plus the base.
        body = " ".join(f"{x:.2f},{y:.2f}" for x, y in body_points())
        holes = ""
        for kind, pts, _ in shapes("mono"):
            if kind == "cut":
                holes += " M" + " L".join(f"{x:.2f},{y:.2f}" for x, y in pts) + " Z"
        x0, y0, x1, y1 = (CX - 96, FOOT_Y - 6, CX + 96, FOOT_Y + 24)
        parts.append(f'  <rect x="{x0:.0f}" y="{y0:.0f}" width="{x1 - x0:.0f}" height="{y1 - y0:.0f}" rx="8" fill="{MONO}"/>')
        parts.append(f'  <path fill-rule="evenodd" fill="{MONO}" d="M{body.replace(" ", " L")} Z{holes}"/>')
    else:
        for kind, pts, colour in shapes(variant):
            if kind == "rect":
                x0, y0, x1, y1 = pts
                rx = 8 if y1 - y0 > 10 else 3
                parts.append(f'  <rect x="{x0:.0f}" y="{y0:.0f}" width="{x1 - x0:.0f}" height="{y1 - y0:.0f}" rx="{rx}" fill="{colour}"/>')
            else:
                d = " ".join(f"{x:.2f},{y:.2f}" for x, y in pts)
                parts.append(f'  <polygon fill="{colour}" points="{d}"/>')
    parts.append("</svg>")
    return "\n".join(parts) + "\n"


# ---- Raster -----------------------------------------------------------------------------------

def render(size, variant=None, pad=0.0, background=None, radius=0.0):
    """Draw at 8x and downsample. pad: fraction of the canvas kept empty around the art."""
    if variant is None:
        variant = "small" if size <= 32 else "full"
    ss = 8
    big = size * ss
    img = Image.new("RGBA", (big, big), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    if background:
        d.rounded_rectangle((0, 0, big - 1, big - 1), radius=int(radius * big), fill=background)
    scale = big * (1 - 2 * pad) / S
    off = big * pad
    tr = lambda p: (off + p[0] * scale, off + p[1] * scale)
    for kind, pts, colour in shapes(variant):
        if kind == "rect":
            x0, y0, x1, y1 = pts
            rx = (8 if y1 - y0 > 10 else 3) * scale
            d.rounded_rectangle((*tr((x0, y0)), *tr((x1, y1))), radius=rx, fill=colour)
        elif kind == "poly":
            d.polygon([tr(p) for p in pts], fill=colour)
    return img.resize((size, size), Image.LANCZOS)


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / "vlcx.svg").write_text(svg("full"))
    (OUT / "vlcx-small.svg").write_text(svg("small", "VLCx (16-32 px)"))
    (OUT / "vlcx-symbolic.svg").write_text(svg("mono", "VLCx (symbolic)"))

    # Linux hicolor theme sizes
    hicolor = OUT / "hicolor"
    for size in (16, 22, 24, 32, 48, 64, 128, 256, 512, 1024):
        p = hicolor / f"{size}x{size}" / "apps"
        p.mkdir(parents=True, exist_ok=True)
        render(size).save(p / "vlcx.png")

    # Windows .ico and macOS .icns
    render(256).save(OUT / "vlcx.ico", sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)])
    try:
        render(1024).save(OUT / "vlcx.icns")
    except Exception as e:   # older Pillow builds can't write ICNS; macOS tooling can make it from the PNGs
        print("icns skipped:", e)

    # Web: favicons, touch icon, PWA icons (a dark rounded tile so the cone sits well on any tab bar)
    web = OUT / "web"
    web.mkdir(exist_ok=True)
    (web / "favicon.svg").write_text(svg("small", "VLCx"))
    render(48, "small").save(web / "favicon.ico", sizes=[(16, 16), (32, 32), (48, 48)])
    render(180, "full", pad=0.12, background="#0E0E0E", radius=0.0).save(web / "apple-touch-icon.png")
    render(192, "full", pad=0.08).save(web / "icon-192.png")
    render(512, "full", pad=0.08).save(web / "icon-512.png")
    render(512, "full", pad=0.2, background="#0E0E0E").save(web / "icon-maskable-512.png")
    (web / "site.webmanifest").write_text(
        '{\n  "name": "VLCx",\n  "short_name": "VLCx",\n  "icons": [\n'
        '    { "src": "icon-192.png", "sizes": "192x192", "type": "image/png" },\n'
        '    { "src": "icon-512.png", "sizes": "512x512", "type": "image/png" },\n'
        '    { "src": "icon-maskable-512.png", "sizes": "512x512", "type": "image/png", "purpose": "maskable" }\n'
        '  ],\n  "theme_color": "#0E0E0E",\n  "background_color": "#0E0E0E",\n  "display": "standalone"\n}\n')

    # Android adaptive icon: 108 dp foreground with the art inside the 66 dp safe zone, dark background.
    android = OUT / "android"
    android.mkdir(exist_ok=True)
    render(432, "full", pad=0.2).save(android / "ic_launcher_foreground.png")
    render(192, "full", pad=0.1, background="#0E0E0E", radius=0.5).save(android / "ic_launcher_round.png")
    (android / "ic_launcher_background.xml").write_text(
        '<?xml version="1.0" encoding="utf-8"?>\n<shape xmlns:android="http://schemas.android.com/apk/res/android" android:shape="rectangle">\n'
        '    <solid android:color="#0E0E0E"/>\n</shape>\n')

    # In-app copy for Qt (window icon; Qt here has no SVG plugin)
    render(256).save(OUT / "vlcx-256.png")
    render(64).save(OUT / "vlcx-64.png")
    print("wrote", OUT)


if __name__ == "__main__":
    main()
