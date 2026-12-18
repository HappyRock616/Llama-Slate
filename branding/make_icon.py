"""Renders the Llama Slate icon: a live speed line and two slot dots on a slate-grey tile.

Outputs (next to this script): llamaslate-icon.svg (master), llamaslate-icon-<size>.png, llamaslate.ico.
Run:  uv run --with pillow python make_icon.py
"""
from pathlib import Path

from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent

TILE_TOP = (0x5A, 0x65, 0x72)
TILE_BOTTOM = (0x2C, 0x33, 0x3C)
ORANGE = (0xFF, 0x8A, 0x1F)
BLUE = (0x4D, 0xAB, 0xF7)
CORNER = 0.225
# The speed line, in unit coordinates (x, y), left to right
LINE = [(0.16, 0.66), (0.30, 0.62), (0.40, 0.46), (0.50, 0.55), (0.62, 0.30), (0.72, 0.40), (0.84, 0.24)]
BASE_Y = 0.78


def svg():
    pts = " ".join(f"{x * 256:.1f},{y * 256:.1f}" for x, y in LINE)
    area = pts + f" {LINE[-1][0] * 256:.1f},{BASE_Y * 256:.1f} {LINE[0][0] * 256:.1f},{BASE_Y * 256:.1f}"
    return f"""<svg xmlns="http://www.w3.org/2000/svg" width="256" height="256" viewBox="0 0 256 256">
  <defs>
    <linearGradient id="tile" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#5A6572"/><stop offset="1" stop-color="#2C333C"/>
    </linearGradient>
    <linearGradient id="fill" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#FF8A1F" stop-opacity="0.45"/><stop offset="1" stop-color="#FF8A1F" stop-opacity="0.02"/>
    </linearGradient>
  </defs>
  <rect x="0" y="0" width="256" height="256" rx="{CORNER * 256:.1f}" fill="url(#tile)"/>
  <polygon points="{area}" fill="url(#fill)"/>
  <polyline points="{pts}" fill="none" stroke="#FF8A1F" stroke-width="14" stroke-linecap="round" stroke-linejoin="round"/>
  <circle cx="{0.36 * 256:.1f}" cy="{0.88 * 256:.1f}" r="11" fill="#FF8A1F"/>
  <circle cx="{0.64 * 256:.1f}" cy="{0.88 * 256:.1f}" r="11" fill="#4DABF7"/>
</svg>
"""


def png(size):
    s = size * 4                      # draw big, then shrink for smooth edges
    img = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    grad = Image.new("RGBA", (s, s))
    gd = ImageDraw.Draw(grad)
    for y in range(s):
        t = y / (s - 1)
        gd.line([(0, y), (s, y)], fill=tuple(int(a + (b - a) * t) for a, b in zip(TILE_TOP, TILE_BOTTOM)) + (255,))
    mask = Image.new("L", (s, s), 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, s - 1, s - 1], radius=int(CORNER * s), fill=255)
    img.paste(grad, (0, 0), mask)

    over = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    od = ImageDraw.Draw(over)
    pts = [(x * s, y * s) for x, y in LINE]
    od.polygon(pts + [(pts[-1][0], BASE_Y * s), (pts[0][0], BASE_Y * s)], fill=ORANGE + (70,))
    img = Image.alpha_composite(img, over)
    d = ImageDraw.Draw(img)
    w = max(2, int(0.055 * s))
    d.line(pts, fill=ORANGE + (255,), width=w, joint="curve")
    for x, y in (pts[0], pts[-1]):
        d.ellipse([x - w / 2, y - w / 2, x + w / 2, y + w / 2], fill=ORANGE + (255,))
    r = 0.043 * s
    for cx, col in ((0.36, ORANGE), (0.64, BLUE)):
        d.ellipse([cx * s - r, 0.88 * s - r, cx * s + r, 0.88 * s + r], fill=col + (255,))
    return img.resize((size, size), Image.LANCZOS)


def main():
    (HERE / "llamaslate-icon.svg").write_text(svg(), encoding="utf-8")
    for size in (64, 256, 1024):
        png(size).save(HERE / f"llamaslate-icon-{size}.png")
    png(256).save(HERE / "llamaslate.ico", sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)])
    print("icon written")


if __name__ == "__main__":
    main()
