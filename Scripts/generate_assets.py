#!/usr/bin/env python3
"""Generate all 2D textures + synthesized SFX for NEON VELOCITY (stdlib only).

Writes PNGs to Content/SourceTextures/ and WAVs to Content/SourceAudio/.
The Unreal editor Python script (Scripts/GenerateNeonCity.py) imports these
into real .uasset Texture2D / SoundWave assets. Re-run any time:
    python3 Scripts/generate_assets.py
"""
import math
import os
import random
import struct
import wave
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TEX_DIR = os.path.join(ROOT, "Content", "SourceTextures")
AUD_DIR = os.path.join(ROOT, "Content", "SourceAudio")


# ---------------------------------------------------------------- PNG writer
def write_png(path, w, h, px):
    """px: bytearray RGBA, row-major, length w*h*4."""
    def chunk(kind, data):
        c = kind + data
        return struct.pack(">I", len(data)) + c + struct.pack(">I", zlib.crc32(c) & 0xFFFFFFFF)

    raw = bytearray()
    stride = w * 4
    for y in range(h):
        raw.append(0)
        raw.extend(px[y * stride:(y + 1) * stride])
    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(bytes(raw), 9))
    png += chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)


def canvas(w, h, color):
    px = bytearray(w * h * 4)
    r, g, b, a = color
    for i in range(0, len(px), 4):
        px[i:i + 4] = bytes((r, g, b, a))
    return px


def set_px(px, w, h, x, y, color):
    if 0 <= x < w and 0 <= y < h:
        i = (y * w + x) * 4
        px[i:i + 4] = bytes(color)


def rect(px, w, h, x0, y0, x1, y1, color):
    x0 = max(0, x0); y0 = max(0, y0); x1 = min(w, x1); y1 = min(h, y1)
    if x1 <= x0 or y1 <= y0:
        return
    row_bytes = bytes(color) * (x1 - x0)
    stride = w * 4
    rb_len = len(row_bytes)
    for yy in range(y0, y1):
        st = yy * stride + x0 * 4
        px[st:st + rb_len] = row_bytes


def blend_rect(px, w, h, x0, y0, x1, y1, color, alpha):
    for y in range(max(0, y0), min(h, y1)):
        for x in range(max(0, x0), min(w, x1)):
            i = (y * w + x) * 4
            for c in range(3):
                px[i + c] = int(px[i + c] * (1 - alpha) + color[c] * alpha)


def noise_speckle(px, w, h, rng, strength=14, dark=(0, 0, 0), light=(255, 255, 255)):
    for y in range(h):
        for x in range(w):
            i = (y * w + x) * 4
            n = rng.randint(-strength, strength)
            for c in range(3):
                px[i + c] = max(0, min(255, px[i + c] + n))
            if rng.random() < 0.004:
                col = dark if rng.random() < 0.5 else light
                a = rng.randint(30, 90)
                for c in range(3):
                    px[i + c] = int(px[i + c] * (1 - a / 255) + col[c] * (a / 255))


def shade(color, f):
    return tuple(max(0, min(255, int(c * f))) for c in color)


def noise_height(w, h, seed, octaves=(6, 12, 24, 48)):
    # Tileable value-noise height field (flat list, length w*h, values ~0..1).
    rng = random.Random(seed)
    total = [0.0] * (w * h)
    amp_sum = 0.0
    for oi, g in enumerate(octaves):
        amp = 0.55 ** oi
        amp_sum += amp
        grid = [rng.random() for _ in range(g * g)]
        sx = g / float(w)
        sy = g / float(h)
        for y in range(h):
            gy = y * sy
            iy = int(gy)
            y0 = iy % g
            y1 = (y0 + 1) % g
            fy = gy - iy
            row = y * w
            grow0 = y0 * g
            grow1 = y1 * g
            for x in range(w):
                gx = x * sx
                ix = int(gx)
                x0 = ix % g
                x1 = (x0 + 1) % g
                fx = gx - ix
                v00 = grid[grow0 + x0]; v10 = grid[grow0 + x1]
                v01 = grid[grow1 + x0]; v11 = grid[grow1 + x1]
                top = v00 + (v10 - v00) * fx
                bot = v01 + (v11 - v01) * fx
                total[row + x] += (top + (bot - top) * fy) * amp
    inv = 1.0 / amp_sum
    return [v * inv for v in total]


def shade_by_height(px, w, h, height, lo=0.82, hi=1.18):
    span = hi - lo
    for i in range(w * h):
        f = lo + height[i] * span
        j = i * 4
        r = int(px[j] * f); g = int(px[j + 1] * f); b = int(px[j + 2] * f)
        px[j] = 255 if r > 255 else r
        px[j + 1] = 255 if g > 255 else g
        px[j + 2] = 255 if b > 255 else b


def write_normal_from_height(name, w, h, height, strength):
    px = bytearray(w * h * 4)
    for y in range(h):
        ym = (y - 1) % h; yp = (y + 1) % h
        rowm = ym * w; rowp = yp * w; row = y * w
        for x in range(w):
            xm = (x - 1) % w; xp = (x + 1) % w
            dx = (height[row + xp] - height[row + xm]) * strength
            dy = (height[rowp + x] - height[rowm + x]) * strength
            inv = 1.0 / math.sqrt(dx * dx + dy * dy + 1.0)
            i = (row + x) * 4
            px[i] = int((-dx * inv * 0.5 + 0.5) * 255)
            px[i + 1] = int((-dy * inv * 0.5 + 0.5) * 255)
            px[i + 2] = int((inv * 0.5 + 0.5) * 255)
            px[i + 3] = 255
    write_png(os.path.join(TEX_DIR, name), w, h, px)


# ------------------------------------------------------------------- facades
def make_facade(idx):
    rng = random.Random(1000 + idx * 77)
    palettes = [
        ((126, 112, 98), (100, 88, 76)),    # sandstone
        ((134, 86, 72), (106, 66, 56)),     # brick
        ((92, 106, 122), (72, 84, 98)),     # slate blue
        ((108, 116, 108), (86, 94, 86)),    # sage concrete
    ]
    base, dark = palettes[idx % len(palettes)]
    W = H = 1024
    diff = canvas(W, H, base + (255,))
    emis = canvas(W, H, (0, 0, 0, 255))
    cols, rows = 10, 14
    cw, ch = W // cols, H // rows
    for r in range(rows):
        for c in range(cols):
            x = c * cw + 14
            y = r * ch + 12
            ww, hh = cw - 28, ch - 24
            roll = rng.random()
            lit = roll < 0.36
            cool = (not lit) and roll > 0.96
            blinds = rng.random() < 0.22
            curtains = rng.random() < 0.18
            warm = (255, rng.randint(165, 208), rng.randint(72, 118))
            _b = rng.randint(58, 94); _g = _b - rng.randint(6, 20); _r = _g - rng.randint(8, 22)
            refl = (max(0, _r), max(0, _g), _b)
            rect(diff, W, H, x - 4, y - 4, x + ww + 4, y + hh + 4, shade(base, 0.66) + (255,))
            rect(diff, W, H, x, y, x + ww, y + hh, refl + (255,))
            blend_rect(diff, W, H, x + 2, y + 2, x + ww - 2, y + hh // 3, (205, 228, 255), 0.16)
            blend_rect(diff, W, H, x + 2, y + hh * 2 // 3, x + ww - 2, y + hh - 2, (16, 20, 28), 0.32)
            if curtains:
                blend_rect(diff, W, H, x, y, x + ww // 4, y + hh, (225, 218, 200), 0.55)
                blend_rect(diff, W, H, x + ww * 3 // 4, y, x + ww, y + hh, (225, 218, 200), 0.55)
            if blinds:
                for byy in range(y + 4, y + hh - 2, 7):
                    rect(diff, W, H, x, byy, x + ww, byy + 2, shade(base, 0.55) + (255,))
            rect(diff, W, H, x + ww // 2 - 1, y, x + ww // 2 + 1, y + hh, shade(base, 0.6) + (255,))
            rect(diff, W, H, x, y + hh // 2 - 1, x + ww, y + hh // 2 + 1, shade(base, 0.6) + (255,))
            if lit or cool:
                col = (205, 225, 255) if cool else warm
                rect(emis, W, H, x, y, x + ww, y + hh, col + (255,))
                rect(emis, W, H, x + ww // 2 - 1, y, x + ww // 2 + 1, y + hh, (0, 0, 0, 255))
                rect(emis, W, H, x, y + hh // 2 - 1, x + ww, y + hh // 2 + 1, (0, 0, 0, 255))
                if blinds:
                    for byy in range(y + 4, y + hh - 2, 7):
                        rect(emis, W, H, x, byy, x + ww, byy + 2, (0, 0, 0, 255))
                blend_rect(diff, W, H, x, y, x + ww, y + hh, col, 0.42)
    for c in range(cols + 1):
        x = c * cw
        blend_rect(diff, W, H, x, 0, x + 2, H, dark, 0.35)
    for r in range(rows + 1):
        y = r * ch
        blend_rect(diff, W, H, 0, y, W, y + 2, dark, 0.4)
    blend_rect(diff, W, H, 0, 0, W, 22, dark, 0.45)
    blend_rect(diff, W, H, 0, 22, W, 26, shade(base, 1.12), 0.4)
    for _ in range(40):
        x = rng.randint(6, W - 12)
        y0 = rng.randint(0, H // 2)
        ln = rng.randint(80, 380)
        blend_rect(diff, W, H, x, y0, x + rng.randint(3, 9), min(H, y0 + ln), (28, 26, 24), 0.15)
    for i in range(10):
        y = H - (i + 1) * 14
        blend_rect(diff, W, H, 0, y, W, y + 14, (24, 22, 20), 0.05 + i * 0.012)
    noise_speckle(diff, W, H, rng, strength=9)
    name = "ABCD"[idx]
    write_png(os.path.join(TEX_DIR, f"T_Facade{name}_D.png"), W, H, diff)
    write_png(os.path.join(TEX_DIR, f"T_Facade{name}_E.png"), W, H, emis)


# --------------------------------------------------------------------- roads
def make_road():
    rng = random.Random(4242)
    W, H = 512, 2048  # U across the road, V along its length
    px = canvas(W, H, (52, 55, 60, 255))
    height = noise_height(W, H, 777)
    # asphalt patch repairs (darker tar rectangles with sealed edges)
    for _ in range(4):
        x = rng.randint(30, W - 170)
        y = rng.randint(60, H - 280)
        pw, ph = rng.randint(90, 150), rng.randint(160, 300)
        rect(px, W, H, x - 3, y - 3, x + pw + 3, y + ph + 3, (33, 34, 37, 255))
        blend_rect(px, W, H, x, y, x + pw, y + ph, (46, 48, 53), 0.5)
    # oil stains
    for _ in range(9):
        cx, cy = rng.randint(60, W - 60), rng.randint(40, H - 40)
        rx, ry = rng.randint(28, 80), rng.randint(40, 130)
        for yy in range(max(0, cy - ry), min(H, cy + ry)):
            span = int(rx * math.sqrt(max(0.0, 1.0 - ((yy - cy) / float(ry)) ** 2)))
            blend_rect(px, W, H, max(0, cx - span), yy, min(W, cx + span), yy + 1, (18, 19, 22), 0.28)
    shade_by_height(px, W, H, height, 0.88, 1.10)
    # worn tyre tracks
    for (x0, x1, a) in [(68, 152, 0.32), (360, 444, 0.32), (184, 236, 0.26), (276, 328, 0.26)]:
        blend_rect(px, W, H, x0, 0, x1, H, (30, 31, 35), a)
    # edge lines
    rect(px, W, H, 24, 0, 36, H, (196, 198, 200, 255))
    rect(px, W, H, 476, 0, 488, H, (196, 198, 200, 255))
    # centre double yellow
    rect(px, W, H, 242, 0, 254, H, (214, 172, 52, 255))
    rect(px, W, H, 258, 0, 270, H, (214, 172, 52, 255))
    # dashed lane dividers
    for y in range(0, H, 256):
        rect(px, W, H, 122, y, 132, y + 104, (206, 208, 210, 255))
        rect(px, W, H, 380, y + 128, 390, y + 232, (206, 208, 210, 255))
    # manholes
    for (cx, cy) in [(150, 420), (362, 1100), (170, 1750)]:
        r = 30
        for yy in range(cy - r, cy + r):
            for xx in range(cx - r, cx + r):
                d = math.hypot(xx - cx, yy - cy)
                if d < r - 5:
                    set_px(px, W, H, xx, yy, (36, 37, 40, 255))
                elif d < r:
                    set_px(px, W, H, xx, yy, (66, 68, 72, 255))
    noise_speckle(px, W, H, rng, strength=15)
    for _ in range(26):
        x, y = rng.randint(30, W - 30), rng.randint(0, H - 120)
        for _i in range(90):
            set_px(px, W, H, x, y, (24, 25, 28, 255))
            x += rng.randint(-2, 2)
            y += 1
    for _ in range(5000):
        x, y = rng.randint(0, W - 1), rng.randint(0, H - 1)
        i = (y * W + x) * 4
        px[i:i + 3] = bytes((56, 58, 63))
    write_png(os.path.join(TEX_DIR, "T_Road.png"), W, H, px)
    write_normal_from_height("T_Road_N.png", W, H, height, 1.1)


def make_plain(name, base, rng_seed, grid_every=None, grid_color=(0, 0, 0), blotches=0,
               size=1024, normal_name=None, normal_strength=1.0, shade_range=(0.82, 1.18)):
    rng = random.Random(rng_seed)
    W = H = size
    px = canvas(W, H, base + (255,))
    height = noise_height(W, H, rng_seed * 131 + 17)
    for _ in range(blotches):
        cx, cy = rng.randint(0, W), rng.randint(0, H)
        r = rng.randint(max(8, size // 40), max(16, size // 9))
        col = tuple(max(0, min(255, c + rng.randint(-22, 22))) for c in base)
        for yy in range(max(0, cy - r), min(H, cy + r)):
            dy = yy - cy
            span = int(math.sqrt(max(0, r * r - dy * dy)))
            x0 = max(0, cx - span); x1 = min(W, cx + span)
            row_off = yy * W * 4
            for xx in range(x0, x1):
                i = row_off + xx * 4
                px[i] = int(px[i] * 0.55 + col[0] * 0.45)
                px[i + 1] = int(px[i + 1] * 0.55 + col[1] * 0.45)
                px[i + 2] = int(px[i + 2] * 0.55 + col[2] * 0.45)
    shade_by_height(px, W, H, height, shade_range[0], shade_range[1])
    if grid_every:
        lw = max(2, size // 170)
        for p in range(0, W + 1, grid_every):
            rect(px, W, H, p, 0, p + lw, H, grid_color + (255,))
            rect(px, W, H, 0, p, W, p + lw, grid_color + (255,))
    noise_speckle(px, W, H, rng, strength=12)
    write_png(os.path.join(TEX_DIR, name), W, H, px)
    if normal_name:
        write_normal_from_height(normal_name, W, H, height, normal_strength)


# ------------------------------------------------------------------- minimap
def make_minimap():
    rng = random.Random(99)
    W = H = 1024
    px = canvas(W, H, (0, 0, 0, 0))
    cx = cy = W // 2
    R = 500
    # city square inside the circle
    m = 78
    rect(px, W, H, m, m, W - m, H - m, (34, 44, 54, 255))
    blocks = 5
    span = W - 2 * m
    pitch = span / blocks
    road_w = pitch * 0.135
    for by in range(blocks):
        for bx in range(blocks):
            x0 = m + bx * pitch + road_w / 2
            y0 = m + by * pitch + road_w / 2
            x1 = x0 + pitch - road_w
            y1 = y0 + pitch - road_w
            roll = rng.random()
            if (bx, by) == (1, 3) or roll < 0.10:
                rect(px, W, H, int(x0), int(y0), int(x1), int(y1), (46, 92, 52, 255))
                if (bx, by) == (1, 3):
                    pcx, pcy = int((x0 + x1) / 2), int((y0 + y1) / 2)
                    for y in range(pcy - 26, pcy + 26):
                        for x in range(pcx - 38, pcx + 38):
                            if ((x - pcx) / 38) ** 2 + ((y - pcy) / 26) ** 2 < 1:
                                set_px(px, W, H, x, y, (64, 130, 180, 255))
            elif roll < 0.24:
                rect(px, W, H, int(x0), int(y0), int(x1), int(y1), (58, 60, 64, 255))
                for sx in range(int(x0) + 8, int(x1) - 8, 18):
                    rect(px, W, H, sx, int(y0) + 6, sx + 3, int(y0) + 22, (190, 192, 196, 255))
                    rect(px, W, H, sx, int(y1) - 22, sx + 3, int(y1) - 6, (190, 192, 196, 255))
            else:
                rect(px, W, H, int(x0) + 7, int(y0) + 7, int(x1) - 7, int(y1) - 7, (88, 98, 110, 255))
                for _ in range(3):
                    wx = rng.randint(int(x0) + 12, int(x1) - 40)
                    wy = rng.randint(int(y0) + 12, int(y1) - 40)
                    rect(px, W, H, wx, wy, wx + rng.randint(18, 30), wy + rng.randint(14, 24),
                         (105, 116, 128, 255))
    # roads over the blocks
    for i in range(blocks + 1):
        c = m + i * pitch
        rect(px, W, H, int(c - road_w / 2), m, int(c + road_w / 2), H - m, (24, 26, 31, 255))
        rect(px, W, H, m, int(c - road_w / 2), W - m, int(c + road_w / 2), (24, 26, 31, 255))
        for p in range(m + 10, W - m - 10, 26):
            rect(px, W, H, int(c) - 1, p, int(c) + 2, p + 10, (170, 150, 80, 255))
            rect(px, W, H, p, int(c) - 1, p + 10, int(c) + 2, (170, 150, 80, 255))
    # circular mask + ring
    for y in range(H):
        for x in range(W):
            d = math.hypot(x - cx, y - cy)
            i = (y * W + x) * 4
            if d > R:
                px[i + 3] = 0
            elif d > R - 14:
                px[i:i + 4] = bytes((225, 232, 240, 255))
            elif d > R - 18:
                px[i:i + 4] = bytes((20, 24, 30, 255))
    write_png(os.path.join(TEX_DIR, "T_Minimap.png"), W, H, px)


def make_dot_and_arrow():
    W = 64
    px = canvas(W, W, (0, 0, 0, 0))
    for y in range(W):
        for x in range(W):
            if math.hypot(x - 32, y - 32) < 27:
                set_px(px, W, W, x, y, (255, 255, 255, 255))
    write_png(os.path.join(TEX_DIR, "T_Dot.png"), W, W, px)

    W = 128
    px = canvas(W, W, (0, 0, 0, 0))
    for y in range(W):
        for x in range(W):
            in_shaft = 30 < x < 78 and 50 < y < 78
            # triangle head pointing +X
            in_head = 74 < x < 118 and abs(y - 64) < (118 - x) * 0.62
            if in_shaft or in_head:
                set_px(px, W, W, x, y, (255, 255, 255, 255))
    write_png(os.path.join(TEX_DIR, "T_Arrow.png"), W, W, px)


def make_launcher_icon():
    W = H = 512
    px = canvas(W, H, (10, 10, 24, 255))
    # sunset gradient sky
    top = (26, 12, 64)
    mid = (150, 32, 96)
    bot = (255, 140, 60)
    horizon = int(H * 0.66)
    for y in range(horizon):
        t = y / horizon
        if t < 0.55:
            col = tuple(int(top[c] + (mid[c] - top[c]) * (t / 0.55)) for c in range(3))
        else:
            col = tuple(int(mid[c] + (bot[c] - mid[c]) * ((t - 0.55) / 0.45)) for c in range(3))
        rect(px, W, H, 0, y, W, y + 1, col + (255,))
    # synthwave sun with slit bands
    scx, scy, sr = W // 2, int(H * 0.52), 128
    for y in range(scy - sr, scy + sr):
        for x in range(scx - sr, scx + sr):
            d = math.hypot(x - scx, y - scy)
            if d < sr:
                tt = (y - (scy - sr)) / (2 * sr)
                col = (255, int(210 - 130 * tt), int(90 - 40 * tt))
                band = int((y - (scy - sr)) / 14)
                if y > scy and band % 3 == 2:
                    continue
                set_px(px, W, H, x, y, col + (255,))
    # skyline silhouette
    rng = random.Random(7)
    x = -10
    while x < W:
        bw = rng.randint(34, 74)
        bh = rng.randint(60, 190)
        rect(px, W, H, x, horizon - bh, x + bw, horizon, (10, 10, 20, 255))
        for _ in range(bw * bh // 320):
            wx, wy = rng.randint(x + 3, x + bw - 5), rng.randint(horizon - bh + 5, horizon - 8)
            rect(px, W, H, wx, wy, wx + 4, wy + 6, (255, 196, 110, 255))
        x += bw + rng.randint(2, 10)
    # ground + perspective road
    rect(px, W, H, 0, horizon, W, H, (12, 10, 26, 255))
    for i, yy in enumerate(range(horizon, H, 18)):
        t = (yy - horizon) / max(1, (H - horizon))
        spread = 30 + int(230 * t)
        rect(px, W, H, scx - spread, yy, scx + spread, yy + 3, (52, 46, 84, 255))
        if i % 2 == 0:
            rect(px, W, H, scx - 3, yy, scx + 3, yy + 12, (255, 90, 190, 255))
    # rounded corners alpha
    r = 72
    for y in range(H):
        for x in range(W):
            dx = max(r - x, x - (W - 1 - r), 0)
            dy = max(r - y, y - (H - 1 - r), 0)
            if dx * dx + dy * dy > r * r and (x < r or x > W - 1 - r) and (y < r or y > H - 1 - r):
                # corner regions only
                ccx = r if x < r else W - 1 - r
                ccy = r if y < r else H - 1 - r
                if math.hypot(x - ccx, y - ccy) > r:
                    px[(y * W + x) * 4 + 3] = 0
    out = os.path.join(ROOT, "launcher", "build", "icon.png")
    write_png(out, W, H, px)


# ---------------------------------------------------------------------- audio
def write_wav(path, samples, sr=22050):
    frames = bytearray()
    for s in samples:
        v = max(-1.0, min(1.0, s))
        frames += struct.pack("<h", int(v * 32767))
    with wave.open(path, "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(sr)
        wf.writeframes(bytes(frames))


def make_sfx():
    sr = 22050
    rng = random.Random(5)

    # gunshot: filtered noise burst
    n = int(sr * 0.22)
    out, lp = [], 0.0
    for i in range(n):
        t = i / sr
        white = rng.uniform(-1, 1)
        lp += 0.32 * (white - lp)
        env = math.exp(-t * 26) * (1.0 if t < 0.004 else 1.0)
        out.append((lp * 2.4 + white * 0.5) * env * 0.9)
    write_wav(os.path.join(AUD_DIR, "S_Gunshot.wav"), out, sr)

    # cash register ding: two sine notes
    out = []
    for i in range(int(sr * 0.38)):
        t = i / sr
        f = 880 if t < 0.12 else 1318
        tt = t if t < 0.12 else t - 0.12
        out.append(math.sin(2 * math.pi * f * t) * math.exp(-tt * 9) * 0.5)
    write_wav(os.path.join(AUD_DIR, "S_Cash.wav"), out, sr)

    # health pickup chirp
    out = []
    ph = 0.0
    for i in range(int(sr * 0.3)):
        t = i / sr
        f = 520 + 360 * (t / 0.3)
        ph += 2 * math.pi * f / sr
        out.append(math.sin(ph) * math.exp(-t * 5) * 0.45)
    write_wav(os.path.join(AUD_DIR, "S_Pickup.wav"), out, sr)

    # crash: heavy thud + noise
    out, lp = [], 0.0
    for i in range(int(sr * 0.5)):
        t = i / sr
        white = rng.uniform(-1, 1)
        lp += 0.10 * (white - lp)
        thump = math.sin(2 * math.pi * 58 * t) * math.exp(-t * 10)
        out.append((lp * 3.0 + thump * 0.8) * math.exp(-t * 5) * 0.9)
    write_wav(os.path.join(AUD_DIR, "S_Crash.wav"), out, sr)

    # police siren loop (two-tone, phase continuous)
    out, ph = [], 0.0
    dur = 1.6
    for i in range(int(sr * dur)):
        t = i / sr
        f = 720 if (t % dur) < dur / 2 else 960
        ph += 2 * math.pi * f / sr
        out.append((math.sin(ph) + 0.3 * math.sin(2 * ph)) * 0.32)
    write_wav(os.path.join(AUD_DIR, "S_Siren.wav"), out, sr)

    # engine loop: harmonic saw at 60 Hz (integer cycles per 0.5 s = click-free)
    out = []
    ph = 0.0
    for i in range(int(sr * 0.5)):
        ph += 2 * math.pi * 60 / sr
        v = sum(math.sin(k * ph) / k for k in range(1, 9))
        out.append(v * 0.16)
    write_wav(os.path.join(AUD_DIR, "S_Engine.wav"), out, sr)

    # horn
    out = []
    for i in range(int(sr * 0.42)):
        t = i / sr
        env = min(1.0, t * 18) * min(1.0, (0.42 - t) * 14)
        out.append((math.sin(2 * math.pi * 370 * t) + math.sin(2 * math.pi * 440 * t)) * 0.22 * env)
    write_wav(os.path.join(AUD_DIR, "S_Horn.wav"), out, sr)

    # mission-complete jingle
    notes = [523.25, 659.25, 783.99, 1046.5]
    out = []
    for ni, f in enumerate(notes):
        for i in range(int(sr * 0.13)):
            t = i / sr
            out.append(math.sin(2 * math.pi * f * t) * math.exp(-t * 7) * 0.4)
    out += [0.0] * int(sr * 0.1)
    write_wav(os.path.join(AUD_DIR, "S_MissionComplete.wav"), out, sr)


def main():
    os.makedirs(TEX_DIR, exist_ok=True)
    os.makedirs(AUD_DIR, exist_ok=True)
    for i in range(4):
        make_facade(i)
        print("facade", i)
    make_road()
    make_plain("T_Asphalt.png", (54, 57, 62), 31, normal_name="T_Asphalt_N.png", normal_strength=1.3)
    make_plain("T_Concrete.png", (156, 160, 162), 32, grid_every=256, grid_color=(96, 100, 104), normal_name="T_Concrete_N.png", normal_strength=0.9)
    make_plain("T_Grass.png", (74, 128, 58), 33, blotches=70, normal_name="T_Grass_N.png", normal_strength=0.7, shade_range=(0.85, 1.15))
    make_plain("T_Roof.png", (62, 66, 72), 34, grid_every=342, grid_color=(40, 43, 48), normal_name="T_Roof_N.png", normal_strength=1.8)
    make_minimap()
    make_dot_and_arrow()
    make_launcher_icon()
    make_sfx()
    print("textures ->", TEX_DIR)
    print("audio    ->", AUD_DIR)


if __name__ == "__main__":
    main()
