"""Rasterize assets/logo-64.svg into resources/app.ico (Windows exe icon).

The logo is a rounded-rect background plus one even-odd filled path made of
straight-line subpaths, so it can be drawn with Pillow alone (no SVG deps).
Supersamples at 1024px, then lets Pillow downsample to the ICO sizes.
"""

import re
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
SVG = ROOT / "assets" / "logo-64.svg"
ICO = Path(__file__).resolve().parent / "app.ico"
PREVIEW = Path(__file__).resolve().parent / "app-preview.png"

RENDER = 1024          # supersampled canvas (SVG viewBox is 128x128)
ICO_SIZES = [(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)]


def parse_subpaths(d: str):
    """Parse absolute M/L/H/V/Z commands into a list of polygon point lists."""
    tokens = re.findall(r"[MLHVZmlhvz]|-?\d+(?:\.\d+)?", d)
    subpaths, current, pos = [], [], (0.0, 0.0)
    i = 0
    while i < len(tokens):
        cmd = tokens[i]
        i += 1
        if cmd == "M":
            if current:
                subpaths.append(current)
            pos = (float(tokens[i]), float(tokens[i + 1]))
            i += 2
            current = [pos]
        elif cmd == "L":
            pos = (float(tokens[i]), float(tokens[i + 1]))
            i += 2
            current.append(pos)
        elif cmd == "H":
            pos = (float(tokens[i]), pos[1])
            i += 1
            current.append(pos)
        elif cmd == "V":
            pos = (pos[0], float(tokens[i]))
            i += 1
            current.append(pos)
        elif cmd in ("Z", "z"):
            if current:
                subpaths.append(current)
                current = []
    if current:
        subpaths.append(current)
    return subpaths


def main():
    svg = SVG.read_text(encoding="utf-8")

    # ViewBox dimensions.
    vb = re.search(r'viewBox="([\d.\s-]+)"', svg)
    vb_x, vb_y, vb_w, vb_h = (float(v) for v in vb.group(1).split())
    scale = RENDER / vb_w

    img = Image.new("RGBA", (RENDER, RENDER), (0, 0, 0, 0))
    draw = ImageDraw.Draw(img)

    # Background rounded rect.
    rect = re.search(r"<rect[^>]*>", svg).group(0)
    rx = float(re.search(r'rx="([\d.]+)"', rect).group(1))
    fill = re.search(r'fill="(#[0-9a-fA-F]+)"', rect).group(1)
    draw.rounded_rectangle(
        [vb_x * scale, vb_y * scale, (vb_x + vb_w) * scale - 1, (vb_y + vb_h) * scale - 1],
        radius=rx * scale,
        fill=fill,
    )

    # Foreground path: apply the transform chain, then even-odd fill via XOR.
    path = re.search(r'<path[^>]*d="([^"]+)"', svg, re.S).group(1)
    transform = re.search(r'transform="([^"]+)"', svg).group(1)
    ops = re.findall(r"(translate|scale)\(([\d.\s-]+)\)", transform)
    # Right-to-left: translate(-376 -290), scale(0.1732), translate(64 64).
    tx, ty = 0.0, 0.0
    sx, sy = 1.0, 1.0
    for name, args in reversed(ops):
        vals = [float(v) for v in args.split()]
        if name == "translate":
            tx, ty = tx + vals[0], ty + vals[1]
        else:
            fx = vals[0]
            fy = vals[1] if len(vals) > 1 else fx
            sx, sy = sx * fx, sy * fy
            tx, ty = tx * fx, ty * fy

    def to_canvas(pt):
        x = (pt[0] * sx + tx - vb_x) * scale
        y = (pt[1] * sy + ty - vb_y) * scale
        return (x, y)

    combined = Image.new("1", (RENDER, RENDER), 0)
    for poly in parse_subpaths(path):
        layer = Image.new("1", (RENDER, RENDER), 0)
        ImageDraw.Draw(layer).polygon([to_canvas(p) for p in poly], fill=1)
        combined = ImageChops.logical_xor(combined, layer)

    white = Image.new("RGBA", (RENDER, RENDER), (255, 255, 255, 255))
    img.paste(white, (0, 0), combined.convert("L"))

    master = img.resize((256, 256), Image.LANCZOS)
    master.save(PREVIEW)
    master.save(ICO, format="ICO", sizes=ICO_SIZES)
    print(f"wrote {ICO} ({', '.join(f'{w}x{h}' for w, h in ICO_SIZES)})")


if __name__ == "__main__":
    main()
