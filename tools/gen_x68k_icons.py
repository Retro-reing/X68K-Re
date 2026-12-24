#!/usr/bin/env python3
# Copyright (c) 2026 Retro-reing <retro@nextwired.com>
"""
Generate Android launcher icons from X68000ico2.jpeg matching the exact
CRT proportion, margins, and corner radius of NP2 KAI | Re (PC-98).

Source:
  C:/LLM_Vault/PROJECTS/X68K/X68000ico2.jpeg (2048x2048 RGB)
  Exact CRT bounding box: (256, 256, 1792, 1792) = 1536x1536
  Corner background: RGB (8, 15, 33) = #080F21

Outputs:
  - drawable-nodpi/ic_launcher_foreground.png (432x432 RGBA, CRT 224x224 centered)
  - mipmap-{mdpi,hdpi,xhdpi,xxhdpi,xxxhdpi}/ic_launcher.png (CRT 130/192, corner r 28/192)
  - mipmap-{mdpi,hdpi,xhdpi,xxhdpi,xxxhdpi}/ic_launcher_round.png (CRT 142/192, circular)
"""

from collections import deque
from pathlib import Path
from PIL import Image, ImageDraw

SRC_PATH = Path(r"C:\LLM_Vault\PROJECTS\X68K\X68000ico2.jpeg")
RES_DIR = Path(__file__).resolve().parent.parent / "android" / "app" / "src" / "main" / "res"

BG_RGB = (8, 15, 33)
CROP_BOX = (256, 256, 1792, 1792)  # 1536x1536

DENSITIES = {
    "mdpi": 48,
    "hdpi": 72,
    "xhdpi": 96,
    "xxhdpi": 144,
    "xxxhdpi": 192,
}


def flood_remove_corners(img: Image.Image, bg_rgb=BG_RGB, tol=32) -> Image.Image:
    rgba = img.convert("RGBA")
    w, h = rgba.size
    px = rgba.load()
    visited = [[False] * w for _ in range(h)]
    q = deque()

    def close(r: int, g: int, b: int) -> bool:
        return abs(r - bg_rgb[0]) + abs(g - bg_rgb[1]) + abs(b - bg_rgb[2]) < tol

    for sx, sy in [(0, 0), (w - 1, 0), (0, h - 1), (w - 1, h - 1)]:
        r, g, b, _ = px[sx, sy]
        if close(r, g, b):
            visited[sy][sx] = True
            q.append((sx, sy))

    while q:
        x, y = q.popleft()
        px[x, y] = (0, 0, 0, 0)
        for nx, ny in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
            if 0 <= nx < w and 0 <= ny < h and not visited[ny][nx]:
                r, g, b, _ = px[nx, ny]
                if close(r, g, b):
                    visited[ny][nx] = True
                    q.append((nx, ny))

    return rgba


def main() -> None:
    if not SRC_PATH.exists():
        raise FileNotFoundError(f"Icon source not found: {SRC_PATH}")

    src = Image.open(SRC_PATH).convert("RGB")
    crt_crop = src.crop(CROP_BOX)
    crt_rgba = flood_remove_corners(crt_crop, BG_RGB, tol=32)

    # Check that flood-fill didn't leak inside the CRT screen
    center_alpha = crt_rgba.getpixel((crt_rgba.width // 2, crt_rgba.height // 2))[3]
    if center_alpha < 255:
        raise RuntimeError(f"Flood-fill leaked into CRT center (alpha={center_alpha})!")

    # Adaptive icon foreground (432x432 RGBA, transparent margin matching PC98 exact 212x212 bezel)
    fg_canvas = Image.new("RGBA", (432, 432), (0, 0, 0, 0))
    fg_crt_size = 212
    fg_crt = crt_rgba.resize((fg_crt_size, fg_crt_size), Image.Resampling.LANCZOS)
    fg_off = (432 - fg_crt_size) // 2
    fg_canvas.paste(fg_crt, (fg_off, fg_off), fg_crt)

    fg_out = RES_DIR / "drawable-nodpi" / "ic_launcher_foreground.png"
    fg_out.parent.mkdir(parents=True, exist_ok=True)
    fg_canvas.save(fg_out, format="PNG")
    print(f"Wrote {fg_out} (CRT {fg_crt_size}x{fg_crt_size} at {fg_off},{fg_off}, bbox={fg_canvas.getbbox()})")

    # Legacy rounded-square & circular icons matching PC98 exact ratios
    for name, size in DENSITIES.items():
        out_dir = RES_DIR / f"mipmap-{name}"
        out_dir.mkdir(parents=True, exist_ok=True)

        # Rounded-square launcher icon (ratio 130/192, corner radius 28/192)
        sq_base = Image.new("RGBA", (size, size), BG_RGB + (255,))
        sq_crt_sz = round(size * 130 / 192)
        sq_crt = crt_rgba.resize((sq_crt_sz, sq_crt_sz), Image.Resampling.LANCZOS)
        sq_off = (size - sq_crt_sz) // 2
        sq_base.paste(sq_crt, (sq_off, sq_off), sq_crt)

        sq_mask = Image.new("L", (size * 4, size * 4), 0)
        sq_draw = ImageDraw.Draw(sq_mask)
        radius_hi = round(size * 4 * 28 / 192)
        sq_draw.rounded_rectangle([0, 0, size * 4 - 1, size * 4 - 1], radius=radius_hi, fill=255)
        sq_mask = sq_mask.resize((size, size), Image.Resampling.LANCZOS)

        sq_out = Image.new("RGBA", (size, size), (0, 0, 0, 0))
        sq_out.paste(sq_base, (0, 0), sq_mask)
        sq_path = out_dir / "ic_launcher.png"
        sq_out.save(sq_path, format="PNG")

        # Round launcher icon (ratio 142/192, circular)
        rd_base = Image.new("RGBA", (size, size), BG_RGB + (255,))
        rd_crt_sz = round(size * 142 / 192)
        rd_crt = crt_rgba.resize((rd_crt_sz, rd_crt_sz), Image.Resampling.LANCZOS)
        rd_off = (size - rd_crt_sz) // 2
        rd_base.paste(rd_crt, (rd_off, rd_off), rd_crt)

        rd_mask = Image.new("L", (size * 4, size * 4), 0)
        rd_draw = ImageDraw.Draw(rd_mask)
        rd_draw.ellipse([0, 0, size * 4 - 1, size * 4 - 1], fill=255)
        rd_mask = rd_mask.resize((size, size), Image.Resampling.LANCZOS)

        rd_out = Image.new("RGBA", (size, size), (0, 0, 0, 0))
        rd_out.paste(rd_base, (0, 0), rd_mask)
        rd_path = out_dir / "ic_launcher_round.png"
        rd_out.save(rd_path, format="PNG")

        print(f"Wrote mipmap-{name}: sq={sq_crt_sz}px rd={rd_crt_sz}px")


if __name__ == "__main__":
    main()
