#!/usr/bin/env python3
"""Preview export for the procedural Clockn' Cards clock face (13-position dial).

The ESP32 draws the same geometry at runtime in ClockRenderer::drawProceduralClockFace().
Requires: pip install pillow
"""

from __future__ import annotations

import math
from pathlib import Path

try:
    from PIL import Image, ImageDraw
except ImportError as exc:
    raise SystemExit("Install Pillow: pip install pillow") from exc

W = 1254
H = 1254
CX = CY = W // 2
R_OUTER = 520
R_MARKER = 395
R_INNER = 310
N = 13


def ellipse(draw: ImageDraw.ImageDraw, cx: int, cy: int, r: int, *,
            fill=None, outline=None, width: int = 1) -> None:
    box = (cx - r, cy - r, cx + r, cy + r)
    if fill is not None:
        draw.ellipse(box, fill=fill)
    if outline is not None and width > 0:
        for i in range(width):
            draw.ellipse(
                (box[0] - i, box[1] - i, box[2] + i, box[3] + i),
                outline=outline,
            )


def draw_face(draw: ImageDraw.ImageDraw) -> None:
    ellipse(draw, CX, CY, R_OUTER, fill=(20, 18, 14))
    ellipse(draw, CX, CY, 500, outline=(255, 215, 36), width=12)
    ellipse(draw, CX, CY, 460, outline=(190, 125, 5), width=10)
    ellipse(draw, CX, CY, 420, fill=(38, 40, 42), outline=(0, 0, 0), width=8)
    ellipse(draw, CX, CY, R_INNER, outline=(212, 150, 10), width=8)

    for i in range(N):
        angle = -math.pi / 2 + 2 * math.pi * i / N
        x1 = CX + math.cos(angle) * (R_INNER + 15)
        y1 = CY + math.sin(angle) * (R_INNER + 15)
        x2 = CX + math.cos(angle) * (R_MARKER + 60)
        y2 = CY + math.sin(angle) * (R_MARKER + 60)
        draw.line((x1, y1, x2, y2), fill=(90, 70, 15), width=4)

        mx = CX + math.cos(angle) * R_MARKER
        my = CY + math.sin(angle) * R_MARKER
        ux, uy = math.cos(angle), math.sin(angle)
        vx, vy = -math.sin(angle), math.cos(angle)

        out_len, in_len, side = 38, 34, 20
        pts = [
            (mx + ux * out_len, my + uy * out_len),
            (mx + vx * side, my + vy * side),
            (mx - ux * in_len, my - uy * in_len),
            (mx - vx * side, my - vy * side),
        ]
        pts_outline = [
            (mx + ux * (out_len + 8), my + uy * (out_len + 8)),
            (mx + vx * (side + 7), my + vy * (side + 7)),
            (mx - ux * (in_len + 8), my - uy * (in_len + 8)),
            (mx - vx * (side + 7), my - vy * (side + 7)),
        ]
        draw.polygon(pts_outline, fill=(0, 0, 0))
        draw.polygon(pts, fill=(255, 206, 22))
        pts2 = [
            (mx + ux * 24, my + uy * 24),
            (mx + vx * 10, my + vy * 10),
            (mx - ux * 18, my - uy * 18),
            (mx - vx * 10, my - vy * 10),
        ]
        draw.polygon(pts2, fill=(156, 95, 0))

        ax = CX + math.cos(angle) * (R_INNER + 30)
        ay = CY + math.sin(angle) * (R_INNER + 30)
        draw.ellipse((ax - 10, ay - 10, ax + 10, ay + 10), fill=(0, 0, 0))
        draw.ellipse((ax - 6, ay - 6, ax + 6, ay + 6), fill=(255, 206, 22))

    ellipse(draw, CX, CY, 56, fill=(0, 0, 0))
    ellipse(draw, CX, CY, 44, fill=(230, 172, 15))
    ellipse(draw, CX, CY, 22, fill=(255, 0, 255))

    for i in range(N):
        angle = -math.pi / 2 + 2 * math.pi * i / N
        px = CX + math.cos(angle) * 190
        py = CY + math.sin(angle) * 190
        draw.ellipse((px - 8, py - 8, px + 8, py + 8), fill=(220, 145, 0))


def main() -> None:
    out_dir = Path(__file__).resolve().parents[1] / "sd-card" / "previews"
    out_dir.mkdir(parents=True, exist_ok=True)

    img = Image.new("RGB", (W, H), (255, 0, 255))
    draw = ImageDraw.Draw(img)
    draw_face(draw)

    hi = out_dir / "clockface_procedural_hi.png"
    img.save(hi)
    print(f"Wrote {hi}")

    small = img.resize((128, 128), Image.Resampling.LANCZOS)
    lo = out_dir / "clockface_procedural_128.png"
    small.save(lo)
    print(f"Wrote {lo}")


if __name__ == "__main__":
    main()
