#!/usr/bin/env python3
"""Generate the small procedural textures used by the FPS map.

The engine multiplies the texture by the entity color, so most textures are
kept grayscale and tinted per material. Run from the repository root:

    python3 scripts/generate_fps_textures.py
"""

from __future__ import annotations

import math
import struct
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "games" / "fps" / "assets"

RGB = tuple[int, int, int]


def clamp_byte(value: float) -> int:
    return max(0, min(255, int(round(value))))


def write_png(path: Path, width: int, height: int, rows: list[bytes]) -> None:
    raw = bytearray()
    for row in rows:
        raw.append(0)  # filter type: None
        raw.extend(row)

    def chunk(tag: bytes, data: bytes) -> bytes:
        body = tag + data
        return (
            struct.pack(">I", len(data))
            + body
            + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)
        )

    png = bytearray(b"\x89PNG\r\n\x1a\n")
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(bytes(raw), 9))
    png += chunk(b"IEND", b"")
    path.write_bytes(bytes(png))


def image(width: int, height: int, pixel) -> list[bytes]:
    rows: list[bytes] = []
    for y in range(height):
        row = bytearray()
        for x in range(width):
            r, g, b = pixel(x, y)
            row.extend((clamp_byte(r), clamp_byte(g), clamp_byte(b)))
        rows.append(bytes(row))
    return rows


def sand_texture() -> list[bytes]:
    def pixel(x: int, y: int) -> RGB:
        wave = math.sin(x * 0.22 + math.sin(y * 0.09) * 1.7) * 6.0
        wave += math.sin((x + y) * 0.11) * 4.0
        noise = ((x * 37 + y * 71 + (x * y) % 29) % 17) - 8
        tone = 184.0 + wave + noise
        return (tone, tone * 0.99, tone * 0.95)

    return image(128, 128, pixel)


def stone_texture() -> list[bytes]:
    def pixel(x: int, y: int) -> RGB:
        row = y // 24
        joint = (x + (24 if row % 2 else 0)) % 48
        mortar = y % 24 < 2 or joint < 2
        noise = ((x * 53 + y * 19 + (x + y) % 13) % 23) - 11
        tone = 188.0 + noise
        if mortar:
            tone *= 0.80
        return (tone, tone * 0.965, tone * 0.90)

    return image(128, 128, pixel)


def wood_texture() -> list[bytes]:
    def pixel(x: int, y: int) -> RGB:
        plank = x // 20
        seam = x % 20 < 2
        grain = math.sin(y * 0.55 + plank * 1.9) * 7.0
        noise = ((x * 29 + y * 61 + plank * 7) % 15) - 7
        tone = 194.0 + grain + noise
        if seam:
            tone *= 0.70
        return (tone, tone * 0.94, tone * 0.85)

    return image(128, 128, pixel)


FONT = {
    "A": ("01110", "10001", "10001", "11111", "10001", "10001", "10001"),
    "B": ("11110", "10001", "10001", "11110", "10001", "10001", "11110"),
}


def site_texture(letter: str) -> list[bytes]:
    rows = FONT[letter]
    scale = 13
    glyph_w = 5 * scale
    glyph_h = 7 * scale
    left = (128 - glyph_w) // 2
    top = (128 - glyph_h) // 2

    def pixel(x: int, y: int) -> RGB:
        border = 6
        inside = border <= x < 128 - border and border <= y < 128 - border
        if not inside:
            return (34, 29, 22)
        if border <= x < border + 3 or border <= y < border + 3:
            return (218, 184, 120)
        gx = (x - left) // scale
        gy = (y - top) // scale
        if 0 <= gx < 5 and 0 <= gy < 7 and rows[gy][gx] == "1":
            return (246, 236, 206)
        return (60, 50, 38)

    return image(128, 128, pixel)


def main() -> None:
    OUT.mkdir(parents=True, exist_ok=True)
    targets = {
        "sand.png": sand_texture(),
        "stone.png": stone_texture(),
        "wood.png": wood_texture(),
        "site_a.png": site_texture("A"),
        "site_b.png": site_texture("B"),
    }
    for name, rows in targets.items():
        path = OUT / name
        write_png(path, 128, 128, rows)
        print(f"wrote {path.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
