#!/usr/bin/env python3
"""Generate an original 300x450 grayscale PNG library cover/icon for Kindle Pizarra
and embed it into kindle/Pizarra.sh as `# Icon: data:image/png;base64,...`.
Pure Python stdlib (zero external packages, zero third-party artwork).
"""
import base64
import math
import os
import struct
import zlib

W, H = 300, 450

FONT_5X7 = {
    " ": [0, 0, 0, 0, 0, 0, 0],
    "1": [4, 12, 4, 4, 4, 4, 14],
    "2": [14, 17, 1, 2, 4, 8, 31],
    "3": [31, 2, 4, 2, 1, 17, 14],
    "4": [2, 6, 10, 18, 31, 2, 2],
    "A": [14, 17, 17, 31, 17, 17, 17],
    "B": [30, 17, 17, 30, 17, 17, 30],
    "C": [14, 17, 16, 16, 16, 17, 14],
    "D": [28, 18, 17, 17, 17, 18, 28],
    "E": [31, 16, 16, 30, 16, 16, 31],
    "F": [31, 16, 16, 30, 16, 16, 16],
    "G": [14, 17, 16, 23, 17, 17, 15],
    "I": [14, 4, 4, 4, 4, 4, 14],
    "K": [17, 18, 20, 24, 20, 18, 17],
    "L": [16, 16, 16, 16, 16, 16, 31],
    "M": [17, 27, 21, 21, 17, 17, 17],
    "N": [17, 17, 25, 21, 19, 17, 17],
    "O": [14, 17, 17, 17, 17, 17, 14],
    "P": [30, 17, 17, 30, 16, 16, 16],
    "R": [30, 17, 17, 30, 20, 18, 17],
    "S": [15, 16, 16, 14, 1, 1, 30],
    "T": [31, 4, 4, 4, 4, 4, 4],
    "U": [17, 17, 17, 17, 17, 17, 14],
    "Z": [31, 1, 2, 4, 8, 16, 31],
    "·": [0, 0, 0, 4, 0, 0, 0],
    "-": [0, 0, 0, 31, 0, 0, 0],
}


def blend_px(buf: bytearray, x: int, y: int, val: int, alpha: float) -> None:
    if x < 0 or y < 0 or x >= W or y >= H or alpha <= 0.0:
        return
    if alpha >= 1.0:
        buf[y * W + x] = val
        return
    idx = y * W + x
    dst = buf[idx]
    buf[idx] = int(round(dst * (1.0 - alpha) + val * alpha))


def rect(buf: bytearray, x: int, y: int, w: int, h: int, val: int) -> None:
    x0, y0 = max(0, x), max(0, y)
    x1, y1 = min(W, x + w), min(H, y + h)
    for yy in range(y0, y1):
        row = yy * W
        for xx in range(x0, x1):
            buf[row + xx] = val


def border(buf: bytearray, x: int, y: int, w: int, h: int, t: int, val: int) -> None:
    rect(buf, x, y, w, t, val)
    rect(buf, x, y + h - t, w, t, val)
    rect(buf, x, y, t, h, val)
    rect(buf, x + w - t, y, t, h, val)


def fill_circle(buf: bytearray, cx: float, cy: float, r: float, val: int) -> None:
    for yy in range(max(0, int(cy - r - 1)), min(H, int(cy + r + 2))):
        for xx in range(max(0, int(cx - r - 1)), min(W, int(cx + r + 2))):
            d = math.hypot(xx + 0.5 - cx, yy + 0.5 - cy) - r
            a = max(0.0, min(1.0, 0.5 - d))
            if a > 0.0:
                blend_px(buf, xx, yy, val, a)


def circle_outline(buf: bytearray, cx: float, cy: float, r: float, width: float, val: int) -> None:
    hw = width * 0.5
    for yy in range(max(0, int(cy - r - hw - 2)), min(H, int(cy + r + hw + 3))):
        for xx in range(max(0, int(cx - r - hw - 2)), min(W, int(cx + r + hw + 3))):
            d = abs(math.hypot(xx + 0.5 - cx, yy + 0.5 - cy) - r) - hw
            a = max(0.0, min(1.0, 0.5 - d))
            if a > 0.0:
                blend_px(buf, xx, yy, val, a)


def draw_line_aa(buf: bytearray, x0: float, y0: float, x1: float, y1: float, width: float, val: int) -> None:
    dx, dy = x1 - x0, y1 - y0
    len_sq = dx * dx + dy * dy
    hw = width * 0.5
    min_x = max(0, int(math.floor(min(x0, x1) - hw - 2)))
    max_x = min(W - 1, int(math.ceil(max(x0, x1) + hw + 2)))
    min_y = max(0, int(math.floor(min(y0, y1) - hw - 2)))
    max_y = min(H - 1, int(math.ceil(max(y0, y1) + hw + 2)))
    for y in range(min_y, max_y + 1):
        py = y + 0.5
        for x in range(min_x, max_x + 1):
            px = x + 0.5
            t = 0.0 if len_sq <= 1e-6 else max(0.0, min(1.0, ((px - x0) * dx + (py - y0) * dy) / len_sq))
            cx, cy = x0 + t * dx, y0 + t * dy
            d = math.hypot(px - cx, py - cy) - hw
            alpha = max(0.0, min(1.0, 0.5 - d))
            if alpha > 0.0:
                blend_px(buf, x, y, val, alpha)


def draw_stylus(buf: bytearray, tx: float, ty: float, ux: float, uy: float) -> None:
    """Minimal geometric vector stylus whose nib touches (tx, ty)."""
    px, py = -uy, ux
    # Nib tip to body start
    bx, by = tx + ux * 24.0, ty + uy * 24.0
    # Body end
    ex, ey = tx + ux * 102.0, ty + uy * 102.0
    # Eraser cap end
    cx, cy = tx + ux * 116.0, ty + uy * 116.0

    # Nib triangle filled dark
    for i in range(25):
        t = i / 24.0
        half = 1.0 + t * 7.5
        sx = tx + ux * (t * 24.0)
        sy = ty + uy * (t * 24.0)
        draw_line_aa(buf, sx - px * half, sy - py * half, sx + px * half, sy + py * half, 2.0, 0x18)

    # White body with crisp ink border
    draw_line_aa(buf, bx, by, ex, ey, 18.0, 0x18)
    draw_line_aa(buf, bx + ux * 2.0, by + uy * 2.0, ex - ux * 2.0, ey - uy * 2.0, 12.0, 0xF8)
    # Grip accent stripe
    gx, gy = tx + ux * 38.0, ty + uy * 38.0
    draw_line_aa(buf, gx - px * 8.0, gy - py * 8.0, gx + px * 8.0, gy + py * 8.0, 3.0, 0x18)
    # Cap
    draw_line_aa(buf, ex, ey, cx, cy, 18.0, 0x55)
    fill_circle(buf, cx, cy, 8.8, 0x18)
    fill_circle(buf, cx, cy, 5.8, 0x77)


def draw_text(buf: bytearray, text: str, x: int, y: int, scale: int, val: int) -> None:
    cx = x
    for ch in text.upper():
        g = FONT_5X7.get(ch, FONT_5X7[" "])
        for ry, bits in enumerate(g):
            for rx in range(5):
                if bits & (1 << (4 - rx)):
                    rect(buf, cx + rx * scale, y + ry * scale, scale, scale, val)
        cx += 6 * scale


def text_w(text: str, scale: int) -> int:
    return (len(text) * 6 - 1) * scale if text else 0


def draw_text_center(buf: bytearray, text: str, y: int, scale: int, val: int) -> None:
    draw_text(buf, text, (W - text_w(text, scale)) // 2, y, scale, val)


def encode_gray_png(w: int, h: int, pixels: bytes) -> bytes:
    def chunk(tag: bytes, data: bytes) -> bytes:
        return (
            struct.pack(">I", len(data))
            + tag
            + data
            + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
        )

    raw = bytearray()
    for yy in range(h):
        raw.append(0)
        raw.extend(pixels[yy * w : (yy + 1) * w])
    ihdr = struct.pack(">IIBBBBB", w, h, 8, 0, 0, 0, 0)
    return (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", ihdr)
        + chunk(b"IDAT", zlib.compress(bytes(raw), 9))
        + chunk(b"IEND", b"")
    )


def build_cover() -> bytes:
    buf = bytearray([0xF8] * (W * H))

    # Crisp double outer frame matching the Kindle suite family
    border(buf, 12, 12, W - 24, H - 24, 4, 0x18)
    border(buf, 20, 20, W - 40, H - 40, 1, 0x66)

    # Top dark header band
    rect(buf, 21, 21, W - 42, 96, 0x18)
    draw_text_center(buf, "PIZARRA", 44, 5, 0xF8)
    draw_text_center(buf, "BOCETOS · IDEAS · E-INK", 92, 1, 0xCC)

    # Dot-grid sketchpad sheet illustration
    bx, by, bw, bh = 44, 146, W - 88, 212
    rect(buf, bx, by, bw, bh, 0xFF)
    for dy in range(by + 20, by + bh - 8, 22):
        for dx in range(bx + 20, bx + bw - 8, 22):
            fill_circle(buf, dx, dy, 1.3, 0xB8)
    border(buf, bx - 2, by - 2, bw + 4, bh + 4, 3, 0x18)

    # Expressive quick-diagram sketch inside the sheet
    circle_outline(buf, 102, 214, 28, 4.0, 0x18)
    draw_line_aa(buf, 132, 214, 168, 214, 3.0, 0x66)
    rect(buf, 168, 192, 56, 44, 0xE6)
    border(buf, 168, 192, 56, 44, 3, 0x18)

    # Flowing freehand curve
    steps = 36
    prev = None
    for i in range(steps + 1):
        t = i / steps
        x = 68.0 + t * 102.0
        y = 304.0 - math.sin(t * math.pi * 1.4) * 28.0 - t * 10.0
        if prev is not None:
            draw_line_aa(buf, prev[0], prev[1], x, y, 5.2, 0x18)
        prev = (x, y)

    # Geometric stylus touching the end of the freehand stroke
    ang = math.radians(-42.0)
    draw_stylus(buf, prev[0] + 2.0, prev[1] - 1.0, math.cos(ang), math.sin(ang))

    # Footer band
    rect(buf, 21, 382, W - 42, 47, 0xE8)
    rect(buf, 21, 382, W - 42, 2, 0x22)
    draw_text_center(buf, "KINDLE E-INK", 394, 2, 0x22)
    draw_text_center(buf, "LIENZO LIBRE · TRAZOS", 414, 1, 0x55)

    return encode_gray_png(W, H, bytes(buf))


def update_scriptlet(script_path: str, png_bytes: bytes) -> None:
    if not os.path.isfile(script_path):
        return
    b64 = base64.b64encode(png_bytes).decode("ascii")
    icon_line = f"# Icon: data:image/png;base64,{b64}\n"
    with open(script_path, "r", encoding="utf-8", newline="") as f:
        lines = f.read().replace("\r\n", "\n").splitlines(keepends=True)

    lines = [ln for ln in lines if not ln.startswith("# Icon:")]
    out = []
    inserted = False
    for line in lines:
        out.append(line)
        if not inserted and line.startswith("# Author:"):
            out.append(icon_line)
            inserted = True
    if not inserted:
        out.insert(1, icon_line)

    with open(script_path, "w", encoding="utf-8", newline="\n") as f:
        f.writelines(out)


def main() -> int:
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    png_bytes = build_cover()
    icon_path = os.path.join(root, "kindle", "icon.png")
    with open(icon_path, "wb") as f:
        f.write(png_bytes)
    print(f"Wrote {icon_path} ({len(png_bytes)} bytes)")
    script_path = os.path.join(root, "kindle", "Pizarra.sh")
    update_scriptlet(script_path, png_bytes)
    print(f"Embedded base64 icon into {script_path}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
