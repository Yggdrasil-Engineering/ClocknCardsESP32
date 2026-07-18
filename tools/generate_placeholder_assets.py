#!/usr/bin/env python3
"""Generate placeholder 40x56 BMP card faces for Clockn' Cards."""

from __future__ import annotations

import struct
from pathlib import Path

WIDTH = 40
HEIGHT = 56

SCREEN_W = 320
SCREEN_H = 240

# Chroma-key palette index for 8-bit scene BMPs (matches SPRITE_CHROMA_PALETTE_INDEX).
CHROMA_INDEX = 51
CHROMA = (0xFF, 0x00, 0xFF)

SUITS = ("s", "h", "d", "c")
RANKS = (
    ("A", 1),
    ("2", 2),
    ("3", 3),
    ("4", 4),
    ("5", 5),
    ("6", 6),
    ("7", 7),
    ("8", 8),
    ("9", 9),
    ("10", 10),
    ("J", 11),
    ("Q", 12),
    ("K", 13),
)

# RGB face / ink per suit: spades, hearts, diamonds, clubs
SUIT_COLORS = (
    ((0xE8, 0xE8, 0xF0), (0x10, 0x10, 0x18)),  # s
    ((0xFF, 0xE8, 0xE8), (0xC0, 0x10, 0x20)),  # h
    ((0xFF, 0xEC, 0xF0), (0xC0, 0x10, 0x40)),  # d
    ((0xE8, 0xF0, 0xE8), (0x10, 0x40, 0x18)),  # c
)

# Tiny 5x7 bitmap font for rank labels (A,2-9,J,Q,K,T for ten)
FONT: dict[str, list[int]] = {
    "A": [0x04, 0x0A, 0x11, 0x1F, 0x11, 0x11, 0x11],
    "2": [0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F],
    "3": [0x0E, 0x11, 0x01, 0x06, 0x01, 0x11, 0x0E],
    "4": [0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02],
    "5": [0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E],
    "6": [0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E],
    "7": [0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08],
    "8": [0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E],
    "9": [0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C],
    "J": [0x04, 0x04, 0x04, 0x04, 0x04, 0x14, 0x08],
    "Q": [0x0E, 0x11, 0x11, 0x11, 0x15, 0x11, 0x0D],
    "K": [0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11],
    "T": [0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04],
}


def write_bmp(path: Path, rgb_rows: list[list[tuple[int, int, int]]]) -> None:
    row_stride = ((24 * WIDTH + 31) // 32) * 4
    pixel_bytes = row_stride * HEIGHT
    file_size = 14 + 40 + pixel_bytes

    with path.open("wb") as f:
        f.write(b"BM")
        f.write(struct.pack("<IHHI", file_size, 0, 0, 14 + 40))
        f.write(struct.pack("<I", 40))
        f.write(struct.pack("<iiHHIIiiII", WIDTH, HEIGHT, 1, 24, 0, pixel_bytes, 2835, 2835, 0, 0))

        for row in reversed(rgb_rows):
            line = bytearray()
            for r, g, b in row:
                line.extend((b, g, r))
            line.extend(b"\x00" * (row_stride - len(line)))
            f.write(line)


def set_pixel(rows: list[list[tuple[int, int, int]]], x: int, y: int, color: tuple[int, int, int]) -> None:
    if 0 <= x < WIDTH and 0 <= y < HEIGHT:
        rows[y][x] = color


def draw_glyph(
    rows: list[list[tuple[int, int, int]]],
    glyph: str,
    x0: int,
    y0: int,
    color: tuple[int, int, int],
    scale: int = 2,
) -> None:
    data = FONT[glyph]
    for y, row_bits in enumerate(data):
        for x in range(5):
            if row_bits & (1 << (4 - x)):
                for sy in range(scale):
                    for sx in range(scale):
                        set_pixel(rows, x0 + x * scale + sx, y0 + y * scale + sy, color)


def draw_suit_mark(rows: list[list[tuple[int, int, int]]], suit: str, cx: int, cy: int, color: tuple[int, int, int]) -> None:
    if suit == "h":
        for dx, dy in ((-2, -1), (2, -1)):
            for yy in range(-1, 2):
                for xx in range(-1, 2):
                    if xx * xx + yy * yy <= 2:
                        set_pixel(rows, cx + dx + xx, cy + dy + yy, color)
        for y in range(cy, cy + 4):
            for x in range(cx - 3, cx + 4):
                if abs(x - cx) <= (cy + 3 - y):
                    set_pixel(rows, x, y, color)
    elif suit == "d":
        for y in range(-3, 4):
            w = 3 - abs(y) // 2
            for x in range(cx - w, cx + w + 1):
                set_pixel(rows, x, cy + y, color)
    elif suit == "s":
        for dx, dy in ((-2, -2), (2, -2), (0, -4)):
            set_pixel(rows, cx + dx, cy + dy, color)
        for y in range(cy - 1, cy + 4):
            for x in range(cx - 3, cx + 4):
                if abs(x - cx) <= (cy + 3 - y):
                    set_pixel(rows, x, y, color)
        for x in range(cx - 1, cx + 2):
            set_pixel(rows, x, cy + 4, color)
            set_pixel(rows, x, cy + 5, color)
    else:  # clubs
        for dx, dy in ((-3, 1), (3, 1), (0, -2)):
            for yy in range(-1, 2):
                for xx in range(-1, 2):
                    if xx * xx + yy * yy <= 2:
                        set_pixel(rows, cx + dx + xx, cy + dy + yy, color)
        for y in range(cy, cy + 4):
            set_pixel(rows, cx, y, color)
        for x in range(cx - 1, cx + 2):
            set_pixel(rows, x, cy + 4, color)


def make_card(rank_label: str, suit_idx: int) -> list[list[tuple[int, int, int]]]:
    face, ink = SUIT_COLORS[suit_idx]
    rows = [[face for _ in range(WIDTH)] for _ in range(HEIGHT)]

    for y in range(HEIGHT):
        for x in range(WIDTH):
            if x == 0 or y == 0 or x == WIDTH - 1 or y == HEIGHT - 1:
                rows[y][x] = tuple(max(0, c - 40) for c in face)

    glyph = "T" if rank_label == "10" else rank_label
    draw_glyph(rows, glyph, 14 if rank_label != "10" else 10, 18, ink, scale=2)
    draw_suit_mark(rows, SUITS[suit_idx], 20, 42, ink)
    draw_glyph(rows, glyph, 4, 4, ink, scale=1)
    return rows


def make_background() -> list[list[tuple[int, int, int]]]:
    rows = [[(0x08, 0x10, 0x18) for _ in range(SCREEN_W)] for _ in range(SCREEN_H)]
    for y in range(SCREEN_H):
        for x in range(SCREEN_W):
            shade = (x + y) // 32
            rows[y][x] = (0x08 + shade, 0x10 + shade, 0x18 + shade)
    return rows


def make_clockhand() -> list[list[tuple[int, int, int]]]:
    size = 64
    rows = [[CHROMA for _ in range(size)] for _ in range(size)]
    cx = cy = size // 2
    for y in range(size):
        for x in range(size):
            if abs(x - cx) <= 2 and cy - 28 <= y <= cy + 4:
                rows[y][x] = (0xF0, 0xF0, 0xF8)
            if (x - cx) ** 2 + (y - cy) ** 2 <= 16:
                rows[y][x] = (0x10, 0x20, 0x50)
    return rows


def write_bmp8_from_rgb(path: Path, rgb_rows: list[list[tuple[int, int, int]]]) -> None:
    height = len(rgb_rows)
    width = len(rgb_rows[0]) if height else 0
    palette = [(0, 0, 0)] * 256
    palette[CHROMA_INDEX] = CHROMA

    used: dict[tuple[int, int, int], int] = {CHROMA: CHROMA_INDEX}
    next_slot = 0

    def slot_for_rgb(color: tuple[int, int, int]) -> int:
        nonlocal next_slot
        if color in used:
            return used[color]
        while next_slot == CHROMA_INDEX or next_slot >= 256:
            next_slot += 1
        used[color] = next_slot
        palette[next_slot] = color
        next_slot += 1
        return used[color]

    indexed = [[slot_for_rgb(px) for px in row] for row in rgb_rows]

    row_stride = ((8 * width + 31) // 32) * 4
    pixel_bytes = row_stride * height
    file_size = 14 + 40 + 256 * 4 + pixel_bytes
    data_offset = 14 + 40 + 256 * 4

    with path.open("wb") as f:
        f.write(b"BM")
        f.write(struct.pack("<IHHI", file_size, 0, 0, data_offset))
        f.write(struct.pack("<I", 40))
        f.write(struct.pack("<iiHHIIiiII", width, height, 1, 8, 0, pixel_bytes, 2835, 2835, 256, 256))
        for r, g, b in palette:
            f.write(struct.pack("<BBBB", b, g, r, 0))
        for row in reversed(indexed):
            line = bytearray(row)
            line.extend(b"\x00" * (row_stride - len(line)))
            f.write(line)


def write_scene_bmp8(path: Path, rgb_rows: list[list[tuple[int, int, int]]]) -> None:
    write_bmp8_from_rgb(path, rgb_rows)


def write_scene_bmp24(path: Path, rgb_rows: list[list[tuple[int, int, int]]]) -> None:
    height = len(rgb_rows)
    width = len(rgb_rows[0]) if height else 0
    row_stride = ((24 * width + 31) // 32) * 4
    pixel_bytes = row_stride * height
    file_size = 14 + 40 + pixel_bytes

    with path.open("wb") as f:
        f.write(b"BM")
        f.write(struct.pack("<IHHI", file_size, 0, 0, 14 + 40))
        f.write(struct.pack("<I", 40))
        f.write(struct.pack("<iiHHIIiiII", width, height, 1, 24, 0, pixel_bytes, 2835, 2835, 0, 0))

        for row in reversed(rgb_rows):
            line = bytearray()
            for r, g, b in row:
                line.extend((b, g, r))
            line.extend(b"\x00" * (row_stride - len(line)))
            f.write(line)


def main() -> None:
    base = Path(__file__).resolve().parents[1] / "sd-card" / "clockncards"
    cards_root = base / "cards"
    scene_root = base / "scene"
    cards_root.mkdir(parents=True, exist_ok=True)
    scene_root.mkdir(parents=True, exist_ok=True)

    for suit_idx, suit in enumerate(SUITS):
        for rank_label, _value in RANKS:
            filename = f"{rank_label}{suit}.bmp" if rank_label != "10" else f"10{suit}.bmp"
            write_bmp(cards_root / filename, make_card(rank_label, suit_idx))

    write_scene_bmp24(scene_root / "background.bmp", make_background())
    write_scene_bmp8(scene_root / "clockhand.bmp", make_clockhand())

    print(f"Wrote 52 placeholder BMPs to {cards_root}")
    print(f"Wrote 2 scene placeholder BMPs to {scene_root} (background=24-bit, hand=8-bit)")


if __name__ == "__main__":
    main()
