#!/usr/bin/env python3
# Copyright (c) 2026 Retro-reing <retro@nextwired.com>
"""
Generate a zlib-compressed BIZ UDGothic CGROM overlay for Sharp X68000 (0xC0000 bytes).

Output format (x68k_bizud_cgrom.zbin):
  - 16-byte header: b"X68KUD01" + uint32_le(0xC0000) + uint32_le(0x3000)
  - zlib stream containing:
      * 0xC0000 bytes: big-endian X68000 CGROM glyph bitmaps
      * 0x03000 bytes: chunk validity mask (1 bit per 8-byte chunk; LSB first per byte)

Only glyphs that are explicitly rendered here have their mask bits set.
Non-covered regions (e.g. JIS Ku 8 box-drawing lines, control codes, Gaiji) keep
the user's original CGROM intact during live overlay.
"""

from __future__ import annotations

import os
import struct
import zlib
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

FONT_PATH = r"C:\Windows\Fonts\BIZ-UDGothicR.ttc"
OUT_PATH = Path(__file__).resolve().parent.parent / "android" / "app" / "src" / "main" / "assets" / "fonts" / "x68k_bizud_cgrom.zbin"

CGROM_SIZE = 0xC0000
MASK_SIZE = CGROM_SIZE // 8 // 8  # 0x3000 (1 bit per 8-byte chunk)


def mark_chunk(mask: bytearray, offset: int, length: int) -> None:
    start_chunk = offset // 8
    end_chunk = (offset + length - 1) // 8
    for c in range(start_chunk, end_chunk + 1):
        mask[c >> 3] |= 1 << (c & 7)


def write_glyph(cgrom: bytearray, mask: bytearray, offset: int, data: bytes) -> None:
    cgrom[offset : offset + len(data)] = data
    mark_chunk(mask, offset, len(data))


def render_glyph_1bit(
    ch: str,
    width: int,
    height: int,
    font: ImageFont.FreeTypeFont,
    baseline_y: int,
    threshold: int,
    allow_blank: bool = False,
) -> bytes | None:
    img = Image.new("L", (width, height), 0)
    draw = ImageDraw.Draw(img)

    # Center horizontally based on glyph advance/bbox so thin chars and wide chars sit cleanly
    try:
        bbox = font.getbbox(ch, anchor="ls")
    except Exception:
        bbox = None

    if bbox is None:
        return b"\x00" * (((width + 7) // 8) * height) if allow_blank else None

    gw = bbox[2] - bbox[0]
    gh = bbox[3] - bbox[1]
    if gw <= 0 or gh <= 0:
        if allow_blank:
            return b"\x00" * (((width + 7) // 8) * height)
        return None

    # Horizontal centering with gentle clamping so strokes stay inside the cell
    if gw >= width:
        draw_x = -bbox[0]
    else:
        draw_x = (width - gw) // 2 - bbox[0]

    # Use baseline alignment, clamped only if a glyph extends past top/bottom
    draw_y = baseline_y
    if draw_y + bbox[1] < 0:
        draw_y = -bbox[1]
    if draw_y + bbox[3] > height:
        draw_y = height - bbox[3]

    # Disable antialiasing for very small pixel cells to keep stems crisp;
    # otherwise threshold antialiased grayscale for balanced stroke weight.
    if height <= 8:
        img = Image.new("1", (width, height), 0)
        draw = ImageDraw.Draw(img)
        draw.text((draw_x, draw_y), ch, font=font, fill=1, anchor="ls")
        px = img.load()
        row_bytes = (width + 7) // 8
        out = bytearray(row_bytes * height)
        any_on = False
        for y in range(height):
            for x in range(width):
                if px[x, y]:
                    out[y * row_bytes + (x >> 3)] |= 0x80 >> (x & 7)
                    any_on = True
    else:
        draw.text((draw_x, draw_y), ch, font=font, fill=255, anchor="ls")
        px = img.load()
        row_bytes = (width + 7) // 8
        out = bytearray(row_bytes * height)
        any_on = False
        max_val = 0
        for y in range(height):
            for x in range(width):
                v = px[x, y]
                if v > max_val:
                    max_val = v
                if v >= threshold:
                    out[y * row_bytes + (x >> 3)] |= 0x80 >> (x & 7)
                    any_on = True
        if not any_on and not allow_blank and max_val > 0:
            # Fallback for very thin strokes like U+203E overline ('‾')
            fb_thresh = max(16, max_val // 2)
            for y in range(height):
                for x in range(width):
                    if px[x, y] >= fb_thresh:
                        out[y * row_bytes + (x >> 3)] |= 0x80 >> (x & 7)
                        any_on = True

    if not any_on and not allow_blank:
        return None
    return bytes(out)


def decode_ank(code: int) -> str | None:
    if 0x20 <= code <= 0x7E:
        if code == 0x5C:
            return "\u00a5"  # ¥
        if code == 0x7E:
            return "\u203e"  # ‾
        return chr(code)
    if 0xA1 <= code <= 0xDF:
        try:
            return bytes([code]).decode("cp932")
        except UnicodeDecodeError:
            return None
    return None


def main() -> None:
    if not os.path.exists(FONT_PATH):
        raise FileNotFoundError(f"Font not found: {FONT_PATH}")

    # BIZ-UDGothicR.ttc index 0 is proportional? Verify family name!
    font16 = ImageFont.truetype(FONT_PATH, size=15, index=0)
    print(f"Loaded font: {font16.getname()}")

    # Tune sizes and baselines per X68000 CGROM cell
    # For monospace BIZ UDGothic, ascent/descent gives exact baseline position.
    def make_font(px_size: int) -> tuple[ImageFont.FreeTypeFont, int]:
        f = ImageFont.truetype(FONT_PATH, size=px_size, index=0)
        ascent, descent = f.getmetrics()
        return f, ascent

    f_8x8, asc_8x8 = make_font(8)
    f_8x16, asc_8x16 = make_font(14)
    f_12x12, asc_12x12 = make_font(11)
    f_12x24, asc_12x24 = make_font(22)
    f_16x16, asc_16x16 = make_font(15)
    f_24x24, asc_24x24 = make_font(22)

    def center_baseline(cell_h: int, f: ImageFont.FreeTypeFont) -> int:
        ascent, descent = f.getmetrics()
        total = ascent + descent
        return (cell_h - total) // 2 + ascent

    base_8x8 = center_baseline(8, f_8x8)
    base_8x16 = center_baseline(16, f_8x16)
    base_12x12 = center_baseline(12, f_12x12)
    base_12x24 = center_baseline(24, f_12x24)
    base_16x16 = center_baseline(16, f_16x16)
    base_24x24 = center_baseline(24, f_24x24)

    cgrom = bytearray(CGROM_SIZE)
    mask = bytearray(MASK_SIZE)

    ank_counts = {"8x8": 0, "8x16": 0, "12x12": 0, "12x24": 0}
    for code in range(256):
        ch = decode_ank(code)
        if ch is None:
            continue
        is_space = (code == 0x20)

        g = render_glyph_1bit(ch, 8, 8, f_8x8, base_8x8, 96, allow_blank=is_space)
        if g is not None:
            write_glyph(cgrom, mask, 0x3A000 + code * 8, g)
            ank_counts["8x8"] += 1

        g = render_glyph_1bit(ch, 8, 16, f_8x16, base_8x16, 96, allow_blank=is_space)
        if g is not None:
            write_glyph(cgrom, mask, 0x3A800 + code * 16, g)
            ank_counts["8x16"] += 1

        g = render_glyph_1bit(ch, 12, 12, f_12x12, base_12x12, 92, allow_blank=is_space)
        if g is not None:
            write_glyph(cgrom, mask, 0x3B800 + code * 24, g)
            ank_counts["12x12"] += 1

        g = render_glyph_1bit(ch, 12, 24, f_12x24, base_12x24, 96, allow_blank=is_space)
        if g is not None:
            write_glyph(cgrom, mask, 0x3D000 + code * 48, g)
            ank_counts["12x24"] += 1

    # JIS X 0208 regions: skip Ku 8 (box-drawing lines) so original 罫線 stays intact
    regions = [
        ("nonkanji", range(1, 8), 0x00000, 0x40000, 1),
        ("lvl1", range(16, 48), 0x05E00, 0x4D380, 16),
        ("lvl2", range(48, 85), 0x1D600, 0x82180, 48),
    ]

    k16_count = 0
    k24_count = 0
    for name, ku_range, off16_base, off24_base, ku_start in regions:
        rc16 = 0
        rc24 = 0
        for ku in ku_range:
            for ten in range(1, 95):
                try:
                    ch = bytes([0xA0 + ku, 0xA0 + ten]).decode("euc_jp")
                except UnicodeDecodeError:
                    continue
                is_space = (ku == 1 and ten == 1)
                idx = (ku - ku_start) * 94 + (ten - 1)

                g16 = render_glyph_1bit(ch, 16, 16, f_16x16, base_16x16, 96, allow_blank=is_space)
                if g16 is not None:
                    write_glyph(cgrom, mask, off16_base + idx * 32, g16)
                    rc16 += 1

                g24 = render_glyph_1bit(ch, 24, 24, f_24x24, base_24x24, 96, allow_blank=is_space)
                if g24 is not None:
                    write_glyph(cgrom, mask, off24_base + idx * 72, g24)
                    rc24 += 1
        print(f"Region {name}: 16x16={rc16}, 24x24={rc24}")
        k16_count += rc16
        k24_count += rc24

    payload = bytes(cgrom) + bytes(mask)
    compressed = zlib.compress(payload, level=9)
    header = b"X68KUD01" + struct.pack("<II", CGROM_SIZE, MASK_SIZE)

    OUT_PATH.parent.mkdir(parents=True, exist_ok=True)
    OUT_PATH.write_bytes(header + compressed)

    mask_bits = sum(b.bit_count() for b in mask)
    print(f"ANK counts: {ank_counts}")
    print(f"Total Kanji/Non-Kanji: 16x16={k16_count}, 24x24={k24_count}")
    print(f"Mask chunks set: {mask_bits}/{MASK_SIZE * 8}")
    print(f"Wrote {OUT_PATH} ({len(header) + len(compressed):,} bytes compressed, {len(payload):,} bytes raw)")


if __name__ == "__main__":
    main()
