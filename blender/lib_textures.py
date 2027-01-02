# Procedural PBR texture sets for RED SEA GAUNTLET.
# Generates compact albedo / normal / ORM maps that Blender embeds in the GLBs.

import math
import os
import struct
import zlib

import numpy as np

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
TEX_DIR = os.path.join(ROOT, "blender", "textures")

# 5x7 bitmap font, rows top-to-bottom, bits left-to-right.
_FONT = {
    " ": [0, 0, 0, 0, 0, 0, 0],
    "-": [0, 0, 0, 0x1F, 0, 0, 0],
    ".": [0, 0, 0, 0, 0, 0x0C, 0x0C],
    "/": [0x01, 0x02, 0x04, 0x08, 0x10, 0, 0],
    "0": [0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E],
    "1": [0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E],
    "2": [0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F],
    "3": [0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E],
    "4": [0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02],
    "5": [0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E],
    "6": [0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E],
    "7": [0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08],
    "8": [0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E],
    "9": [0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C],
    "A": [0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11],
    "B": [0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E],
    "C": [0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E],
    "D": [0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E],
    "E": [0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F],
    "F": [0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10],
    "G": [0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0E],
    "H": [0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11],
    "I": [0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E],
    "J": [0x01, 0x01, 0x01, 0x01, 0x11, 0x11, 0x0E],
    "K": [0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11],
    "L": [0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F],
    "M": [0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11],
    "N": [0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11],
    "O": [0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E],
    "P": [0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10],
    "Q": [0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D],
    "R": [0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11],
    "S": [0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E],
    "T": [0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04],
    "U": [0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E],
    "V": [0x11, 0x11, 0x11, 0x11, 0x0A, 0x0A, 0x04],
    "W": [0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11],
    "X": [0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11],
    "Y": [0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04],
    "Z": [0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F],
}


def _rng(seed):
    return np.random.default_rng(seed)


def _hash2(x, y, seed=0):
    n = np.sin(x * 127.1 + y * 311.7 + seed * 74.7) * 43758.5453
    return n - np.floor(n)


def value_noise(h, w, scale, seed=0):
    ys = np.linspace(0, scale, h, endpoint=False)
    xs = np.linspace(0, scale, w, endpoint=False)
    x, y = np.meshgrid(xs, ys)
    x0 = np.floor(x).astype(np.int32)
    y0 = np.floor(y).astype(np.int32)
    fx = x - x0
    fy = y - y0
    fx = fx * fx * (3 - 2 * fx)
    fy = fy * fy * (3 - 2 * fy)
    n00 = _hash2(x0, y0, seed)
    n10 = _hash2(x0 + 1, y0, seed)
    n01 = _hash2(x0, y0 + 1, seed)
    n11 = _hash2(x0 + 1, y0 + 1, seed)
    nx0 = n00 * (1 - fx) + n10 * fx
    nx1 = n01 * (1 - fx) + n11 * fx
    return nx0 * (1 - fy) + nx1 * fy


def fbm(h, w, octaves=5, scale=4.0, seed=0):
    total = np.zeros((h, w), dtype=np.float32)
    amp = 0.5
    s = scale
    for i in range(octaves):
        total += amp * value_noise(h, w, s, seed + i * 19)
        amp *= 0.5
        s *= 2.03
    return total


def write_png(path, rgba):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    arr = np.clip(rgba, 0, 255).astype(np.uint8)
    h, w = arr.shape[:2]
    raw = b"".join(b"\x00" + arr[y].tobytes() for y in range(h))

    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    ihdr = struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)
    return path


def height_to_normal(height, strength=4.0):
    dx = np.roll(height, -1, axis=1) - np.roll(height, 1, axis=1)
    dy = np.roll(height, -1, axis=0) - np.roll(height, 1, axis=0)
    nx = -dx * strength
    ny = -dy * strength
    nz = np.ones_like(height)
    inv = 1.0 / np.sqrt(nx * nx + ny * ny + nz * nz)
    rgb = np.stack([(nx * inv) * 0.5 + 0.5, (ny * inv) * 0.5 + 0.5, (nz * inv) * 0.5 + 0.5], axis=-1)
    return (rgb * 255).astype(np.uint8)


def pack_orm(ao, roughness, metallic):
    rgb = np.stack([ao, roughness, metallic], axis=-1)
    return np.clip(rgb * 255, 0, 255).astype(np.uint8)


def _rgba(rgb):
    if rgb.shape[-1] == 4:
        return np.clip(rgb, 0, 255).astype(np.uint8)
    a = np.full(rgb.shape[:2] + (1,), 255, dtype=np.uint8)
    return np.concatenate([np.clip(rgb, 0, 255).astype(np.uint8), a], axis=-1)


def draw_text(img, text, x, y, scale=2, color=(240, 240, 236), alpha=1.0, mirror=False):
    h, w = img.shape[:2]
    cx = int(x)
    for ch in text.upper():
        glyph = _FONT.get(ch, _FONT[" "])
        for row, bits in enumerate(glyph):
            for col in range(5):
                if bits & (1 << (4 - col)):
                    x0 = cx + col * scale
                    y0 = y + row * scale
                    x1 = min(w, x0 + scale)
                    y1 = min(h, y0 + scale)
                    if x0 < w and y0 < h and x1 > 0 and y1 > 0:
                        x0c, y0c = max(0, x0), max(0, y0)
                        src = img[y0c:y1, x0c:x1, :3].astype(np.float32)
                        dst = np.array(color, dtype=np.float32)
                        img[y0c:y1, x0c:x1, :3] = (src * (1 - alpha) + dst * alpha).astype(np.uint8)
        cx += 6 * scale
    if mirror:
        width = cx - int(x)
        x0 = max(0, int(x))
        x1 = min(img.shape[1], int(x) + width)
        y0 = max(0, int(y))
        y1 = min(img.shape[0], int(y) + 7 * scale)
        if x1 > x0 and y1 > y0:
            img[y0:y1, x0:x1] = img[y0:y1, x0:x1][:, ::-1]
    return img


def _save_set(name, albedo, height, ao, roughness, metallic, n_strength=5.0):
    os.makedirs(TEX_DIR, exist_ok=True)
    albedo_path = os.path.join(TEX_DIR, name + "_albedo.png")
    normal_path = os.path.join(TEX_DIR, name + "_normal.png")
    orm_path = os.path.join(TEX_DIR, name + "_orm.png")
    write_png(albedo_path, _rgba(albedo))
    write_png(normal_path, _rgba(height_to_normal(height, n_strength)))
    write_png(orm_path, _rgba(pack_orm(ao, roughness, metallic)))
    return {"albedo": albedo_path, "normal": normal_path, "orm": orm_path}


def make_cargo_hull(size=1024):
    h = w = size
    n = fbm(h, w, 5, 6.0, 11)
    grain = fbm(h, w, 4, 18.0, 29)
    yy = np.linspace(0, 1, h)[:, None]
    xx = np.linspace(0, 1, w)[None, :]

    # V=0 at image bottom in Blender UVs after our PNG top-left origin:
    # we store row 0 as the TOP of the image (high V / deck). Hull UV uses V=height.
    # PNG row 0 is top; Blender loads PNG with origin bottom-left, so row 0 of PNG
    # becomes V=1. Paint high-V (deck/topside) at the top of the PNG.
    v = np.broadcast_to(1.0 - yy, (h, w))  # 1 at top of PNG = high hull

    albedo = np.zeros((h, w, 3), dtype=np.float32)
    height = np.zeros((h, w), dtype=np.float32)
    rough = np.zeros((h, w), dtype=np.float32)
    metal = np.zeros((h, w), dtype=np.float32)
    ao = np.ones((h, w), dtype=np.float32)

    antifoul = (v < 0.372)
    boot = (v >= 0.372) & (v < 0.418)
    topside = (v >= 0.418) & (v < 0.90)
    deckish = v >= 0.90

    albedo[antifoul] = np.array([0.52, 0.16, 0.11])
    albedo[boot] = np.array([0.92, 0.92, 0.88])
    albedo[topside] = np.array([0.18, 0.30, 0.42])
    albedo[deckish] = np.array([0.20, 0.23, 0.26])

    # Plate seams
    seam_v = np.zeros((h, w), dtype=np.float32)
    for band in np.linspace(0.08, 0.92, 11):
        seam_v += np.exp(-((v - band) ** 2) / 0.000018)
    seam_u = np.zeros((h, w), dtype=np.float32)
    for band in np.linspace(0.02, 0.98, 16):
        seam_u += np.exp(-((xx - band) ** 2) / 0.000012)
    seams = np.clip(seam_v + seam_u, 0, 1)
    albedo *= 1.0 - seams[..., None] * 0.48
    height += 0.18 + n * 0.08 + grain * 0.04 - seams * 0.28
    ao *= 1.0 - seams * 0.42

    # Weld beads
    albedo += (grain[..., None] - 0.5) * 0.05
    rough[:] = 0.48
    metal[:] = 0.14
    rough[antifoul] = 0.70
    metal[antifoul] = 0.04
    rough[boot] = 0.42
    metal[boot] = 0.04
    rough[deckish] = 0.78
    metal[deckish] = 0.18

    # Vertical rust streaks from scuppers
    rng = _rng(42)
    for _ in range(140):
        x = int(rng.integers(8, w - 8))
        y0 = int(h * 0.16)
        length = int(rng.integers(h * 0.16, h * 0.48))
        width = int(rng.integers(2, 8))
        fade = np.linspace(0.72, 0.0, length)[:, None]
        y1 = min(h - 1, y0 + length)
        sl = slice(y0, y1)
        rust = np.array([0.46, 0.18, 0.06])
        albedo[sl, x : x + width] = albedo[sl, x : x + width] * (1 - fade[: y1 - y0, None] * 0.92) + rust * fade[: y1 - y0, None] * 0.92
        rough[sl, x : x + width] = np.clip(rough[sl, x : x + width] + 0.22, 0, 1)

    # Salt spray along waterline
    spray = np.clip((0.42 - np.abs(v - 0.395)) / 0.08, 0, 1) * (0.35 + 0.65 * n)
    albedo = albedo * (1 - spray[..., None] * 0.18) + np.array([0.72, 0.74, 0.70]) * spray[..., None] * 0.18
    rough = np.clip(rough + spray * 0.12, 0, 1)

    # Boot-top stays crisp and perfectly horizontal
    albedo[boot] = albedo[boot] * 0.25 + np.array([0.92, 0.92, 0.88]) * 0.75

    img = (np.clip(albedo, 0, 1) * 255).astype(np.uint8)
    img = np.concatenate([img, np.full((h, w, 1), 255, np.uint8)], axis=-1)

    # Draft marks on both side islands. Port marks are mirrored with the name.
    for side_u, mirror in ((0.08, False), (0.58, True)):
        for i, label in enumerate(["8M", "6M", "4M", "2M"]):
            y = int(h * (0.58 + i * 0.045))
            x = int(w * side_u)
            img[y : y + 3, x : x + int(w * 0.025)] = (230, 230, 224, 255)
            draw_text(img, label, x + int(w * 0.028), y - 6, scale=2, color=(230, 230, 224), mirror=mirror)
    # Plimsoll marks near midships on each side
    for cx in (int(w * 0.24), int(w * 0.74)):
        cy, r = int(h * 0.52), 16
        yy2, xx2 = np.ogrid[:h, :w]
        ring = (yy2 - cy) ** 2 + (xx2 - cx) ** 2
        img[(ring < r * r) & (ring > (r - 3) ** 2)] = (230, 230, 224, 255)
        img[cy - 1 : cy + 2, cx - 26 : cx + 26] = (230, 230, 224, 255)

    # Starboard island reads left-to-right; port island is mirrored so both sides read correctly.
    # Ship name is applied as separate side decals so both sides read correctly.

    ao = np.clip(ao * (0.78 + 0.22 * n), 0, 1)
    return _save_set("cargo_hull", img[:, :, :3], height, ao, rough, metal, 6.5)


def make_deck(size=512):
    h = w = size
    n = fbm(h, w, 5, 10.0, 7)
    speck = fbm(h, w, 3, 40.0, 21)
    albedo = np.zeros((h, w, 3), dtype=np.float32)
    albedo[:] = np.array([0.18, 0.20, 0.22])
    albedo += (n[..., None] - 0.5) * 0.08
    albedo += (speck[..., None] - 0.5) * 0.10
    # plate seams
    for i in range(0, size, 64):
        albedo[i : i + 2, :] *= 0.62
        albedo[:, i : i + 2] *= 0.62
    # hazard walkway
    albedo[:, 18:28] = np.array([0.78, 0.62, 0.12])
    albedo[:, -28:-18] = np.array([0.78, 0.62, 0.12])
    height = 0.25 + speck * 0.35 + n * 0.1
    ao = 0.72 + 0.28 * n
    rough = np.clip(0.78 + speck * 0.12, 0, 1)
    metal = np.full((h, w), 0.28, dtype=np.float32)
    return _save_set("deck", albedo * 255, height, ao, rough, metal, 8.0)


def make_paint(name, color, size=512, rust=0.18, metal=0.18, rough=0.42, seed=3):
    h = w = size
    n = fbm(h, w, 5, 8.0, seed)
    chips = fbm(h, w, 4, 22.0, seed + 5)
    albedo = np.zeros((h, w, 3), dtype=np.float32)
    albedo[:] = np.array(color)
    albedo += (n[..., None] - 0.5) * 0.06
    chip_mask = chips > (0.78 - rust * 0.15)
    rust_col = np.array([0.38, 0.16, 0.07])
    albedo[chip_mask] = albedo[chip_mask] * 0.35 + rust_col * 0.65
    # dirt streaks
    streak = np.clip(fbm(h, w, 3, 3.0, seed + 9) - 0.55, 0, 1)
    albedo *= 1.0 - streak[..., None] * 0.22
    height = 0.3 + n * 0.12 - chip_mask.astype(np.float32) * 0.18
    ao = np.clip(0.8 + 0.2 * n - chip_mask * 0.2, 0, 1)
    roughness = np.clip(rough + chip_mask * 0.22 + streak * 0.1, 0, 1)
    metallic = np.clip(metal - chip_mask * 0.08, 0, 1)
    return _save_set(name, albedo * 255, height, ao, roughness, metallic, 4.0)


def make_container(name, color, brand, size_w=512, size_h=256, seed=1):
    h, w = size_h, size_w
    n = fbm(h, w, 4, 8.0, seed)
    albedo = np.zeros((h, w, 3), dtype=np.float32)
    albedo[:] = np.array(color)
    height = np.zeros((h, w), dtype=np.float32)
    # vertical corrugations
    xs = np.arange(w)
    corr = 0.5 + 0.5 * np.sin(xs * (2 * math.pi / 14.0))
    corr = corr[None, :].repeat(h, axis=0)
    albedo *= 0.78 + 0.28 * corr[..., None]
    height += corr * 0.85
    # rails
    albedo[:14, :] *= 0.55
    albedo[-14:, :] *= 0.55
    albedo[:, :12] *= 0.55
    albedo[:, -12:] *= 0.55
    height[:14, :] = 0.2
    height[-14:, :] = 0.2
    # corner castings
    for y0, x0 in ((0, 0), (0, w - 22), (h - 22, 0), (h - 22, w - 22)):
        albedo[y0 : y0 + 22, x0 : x0 + 22] = np.array([0.16, 0.17, 0.18])
        height[y0 : y0 + 22, x0 : x0 + 22] = 0.95
    # grime / scratches
    albedo += (n[..., None] - 0.5) * 0.08
    rng = _rng(seed + 17)
    for _ in range(40):
        x = int(rng.integers(20, w - 20))
        y = int(rng.integers(20, h - 40))
        length = int(rng.integers(12, 50))
        albedo[y : y + length, x : x + 2] *= 0.72
    img = (np.clip(albedo, 0, 1) * 255).astype(np.uint8)
    img = np.concatenate([img, np.full((h, w, 1), 255, np.uint8)], axis=-1)
    draw_text(img, brand, 36, 96, scale=4, color=(236, 238, 232), alpha=0.9)
    draw_text(img, "RSGU 482019", 36, 132, scale=2, color=(220, 224, 220), alpha=0.75)
    ao = np.clip(0.7 + 0.3 * corr - (1 - corr) * 0.15, 0, 1)
    rough = np.clip(0.50 + (1 - corr) * 0.12 + n * 0.08, 0, 1)
    metal = np.full((h, w), 0.48, dtype=np.float32)
    metal[:14, :] = 0.7
    return _save_set(name, img[:, :, :3], height, ao, rough, metal, 9.0)


def make_skiff_hull(size_w=1024, size_h=512):
    h, w = size_h, size_w
    n = fbm(h, w, 5, 7.0, 13)
    yy = np.linspace(0, 1, h)[:, None]
    v = np.broadcast_to(1.0 - yy, (h, w))
    albedo = np.zeros((h, w, 3), dtype=np.float32)
    # fiberglass / painted wood planks
    plank = 0.5 + 0.5 * np.sin(np.linspace(0, 28 * math.pi, h))[:, None]
    albedo[:] = np.array([0.78, 0.80, 0.78])
    albedo *= 0.88 + 0.12 * plank[..., None]
    # accent band near sheer
    accent = (v > 0.72) & (v < 0.90)
    albedo[accent] = np.array([0.14, 0.40, 0.44])
    # chipped paint
    chips = fbm(h, w, 4, 16.0, 31) > 0.72
    wood = np.array([0.40, 0.28, 0.16])
    albedo[chips] = albedo[chips] * 0.25 + wood * 0.75
    # salt / scuffs
    albedo += (n[..., None] - 0.5) * 0.07
    albedo[v < 0.28] *= 0.62  # wet lower hull
    boot = (v >= 0.28) & (v < 0.34)
    albedo[boot] = albedo[boot] * 0.35 + np.array([0.90, 0.90, 0.86]) * 0.65
    img = (np.clip(albedo, 0, 1) * 255).astype(np.uint8)
    img = np.concatenate([img, np.full((h, w, 1), 255, np.uint8)], axis=-1)
    height = 0.25 + plank * 0.35 + n * 0.08 - chips.astype(np.float32) * 0.12
    ao = np.clip(0.75 + 0.25 * n - chips * 0.15, 0, 1)
    rough = np.clip(0.48 + chips * 0.22 + (v < 0.22) * 0.12, 0, 1)
    metal = np.full((h, w), 0.08, dtype=np.float32)
    return _save_set("skiff_hull", img[:, :, :3], height, ao, rough, metal, 6.0)


def make_cloth(name, color, size=256, seed=5):
    h = w = size
    n = fbm(h, w, 4, 10.0, seed)
    weave = 0.5 + 0.5 * np.sin(np.linspace(0, 48 * math.pi, w))[None, :]
    albedo = np.zeros((h, w, 3), dtype=np.float32)
    albedo[:] = np.array(color)
    albedo *= 0.90 + 0.10 * weave[..., None]
    albedo += (n[..., None] - 0.5) * 0.07
    height = 0.28 + n * 0.10 + weave * 0.08
    ao = np.clip(0.78 + 0.22 * n, 0, 1)
    rough = np.clip(0.78 + n * 0.08, 0, 1)
    metal = np.full((h, w), 0.02, dtype=np.float32)
    return _save_set(name, albedo * 255, height, ao, rough, metal, 3.2)


def make_wood(size=512):
    h = w = size
    n = fbm(h, w, 5, 4.0, 8)
    grain = np.sin(np.linspace(0, 40, w)[None, :] * 2.2 + n * 6.0)
    albedo = np.zeros((h, w, 3), dtype=np.float32)
    albedo[:] = np.array([0.40, 0.28, 0.16])
    albedo += grain[..., None] * 0.06
    albedo += (n[..., None] - 0.5) * 0.08
    # plank gaps
    for y in range(0, h, 42):
        albedo[y : y + 2, :] *= 0.45
    height = 0.3 + grain * 0.2 + n * 0.1
    ao = 0.7 + 0.3 * n
    rough = np.clip(0.74 + n * 0.1, 0, 1)
    metal = np.zeros((h, w), dtype=np.float32)
    return _save_set("wood", albedo * 255, height, ao, rough, metal, 5.0)


def make_metal(name, color, size=512, metal=0.86, rough=0.32, seed=4, wear=0.2):
    h = w = size
    n = fbm(h, w, 5, 12.0, seed)
    scratches = fbm(h, w, 3, 30.0, seed + 3)
    albedo = np.zeros((h, w, 3), dtype=np.float32)
    albedo[:] = np.array(color)
    albedo += (n[..., None] - 0.5) * 0.05
    wear_mask = scratches > (0.82 - wear * 0.1)
    albedo[wear_mask] *= 0.7
    height = 0.35 + n * 0.08 - wear_mask.astype(np.float32) * 0.1
    ao = 0.78 + 0.22 * n
    roughness = np.clip(rough + n * 0.08 + wear_mask * 0.12, 0, 1)
    metallic = np.clip(metal - wear_mask * 0.1, 0, 1)
    return _save_set(name, albedo * 255, height, ao, roughness, metallic, 3.5)


def make_outboard(size=512):
    h = w = size
    n = fbm(h, w, 4, 8.0, 19)
    albedo = np.zeros((h, w, 3), dtype=np.float32)
    albedo[:] = np.array([0.12, 0.13, 0.15])
    # silver cowling band
    albedo[int(h * 0.18) : int(h * 0.42), :] = np.array([0.72, 0.74, 0.76])
    albedo[int(h * 0.42) : int(h * 0.48), :] = np.array([0.72, 0.12, 0.10])
    albedo += (n[..., None] - 0.5) * 0.04
    img = (np.clip(albedo, 0, 1) * 255).astype(np.uint8)
    img = np.concatenate([img, np.full((h, w, 1), 255, np.uint8)], axis=-1)
    draw_text(img, "YAMAHA", 150, 120, scale=4, color=(20, 22, 24), alpha=0.9)
    draw_text(img, "200", 210, 160, scale=3, color=(30, 32, 34), alpha=0.85)
    height = 0.3 + n * 0.08
    ao = 0.8 + 0.2 * n
    rough = np.clip(0.34 + n * 0.1, 0, 1)
    metal = np.full((h, w), 0.72, dtype=np.float32)
    metal[int(h * 0.18) : int(h * 0.42), :] = 0.55
    return _save_set("outboard", img[:, :, :3], height, ao, rough, metal, 3.0)


def make_ship_name(size_w=1024, size_h=256):
    h, w = size_h, size_w
    albedo = np.zeros((h, w, 3), dtype=np.float32)
    albedo[:] = np.array([0.18, 0.28, 0.40])
    n = fbm(h, w, 4, 8.0, 44)
    albedo += (n[..., None] - 0.5) * 0.04
    img = (np.clip(albedo, 0, 1) * 255).astype(np.uint8)
    img = np.concatenate([img, np.full((h, w, 1), 255, np.uint8)], axis=-1)
    draw_text(img, "MV RED HORIZON", 70, 70, scale=8, color=(236, 240, 242), alpha=0.98)
    draw_text(img, "MONROVIA", 360, 160, scale=5, color=(206, 214, 220), alpha=0.9)
    height = 0.3 + n * 0.05
    ao = np.clip(0.86 + 0.14 * n, 0, 1)
    rough = np.clip(0.46 + n * 0.06, 0, 1)
    metal = np.full((h, w), 0.12, dtype=np.float32)
    return _save_set("ship_name", img[:, :, :3], height, ao, rough, metal, 2.0)


def generate_all():
    os.makedirs(TEX_DIR, exist_ok=True)
    sets = {
        "cargo_hull": make_cargo_hull(),
        "ship_name": make_ship_name(),
        "deck": make_deck(),
        "white_paint": make_paint("white_paint", (0.78, 0.81, 0.84), rust=0.28, metal=0.14, rough=0.44, seed=3),
        "slate": make_paint("slate", (0.20, 0.25, 0.31), rust=0.12, metal=0.38, rough=0.46, seed=6),
        "funnel": make_paint("funnel", (0.16, 0.19, 0.24), rust=0.28, metal=0.42, rough=0.48, seed=9),
        "orange": make_paint("orange", (0.80, 0.30, 0.08), rust=0.20, metal=0.22, rough=0.44, seed=12),
        "red_paint": make_paint("red_paint", (0.74, 0.12, 0.10), rust=0.14, metal=0.55, rough=0.32, seed=15),
        "crane_red": make_paint("crane_red", (0.70, 0.14, 0.12), rust=0.22, metal=0.48, rough=0.42, seed=18),
        "skiff_hull": make_skiff_hull(),
        "wood": make_wood(),
        "cloth_tan": make_cloth("cloth_tan", (0.42, 0.32, 0.20), seed=51),
        "cloth_olive": make_cloth("cloth_olive", (0.24, 0.30, 0.20), seed=52),
        "cloth_brown": make_cloth("cloth_brown", (0.30, 0.22, 0.16), seed=53),
        "cloth_pants": make_cloth("cloth_pants", (0.16, 0.18, 0.22), seed=54),
        "gunmetal": make_metal("gunmetal", (0.12, 0.13, 0.15), metal=0.88, rough=0.30, seed=4, wear=0.25),
        "chrome": make_metal("chrome", (0.74, 0.77, 0.80), metal=0.95, rough=0.16, seed=5, wear=0.08),
        "brass": make_metal("brass", (0.62, 0.48, 0.18), metal=0.90, rough=0.26, seed=7, wear=0.12),
        "rubber": make_metal("rubber", (0.07, 0.08, 0.09), metal=0.08, rough=0.62, seed=8, wear=0.1),
        "outboard": make_outboard(),
        "ctr_blue": make_container("ctr_blue", (0.12, 0.38, 0.62), "MAERSK", seed=21),
        "ctr_green": make_container("ctr_green", (0.10, 0.36, 0.22), "EVERGREEN", seed=22),
        "ctr_orange": make_container("ctr_orange", (0.78, 0.36, 0.08), "HAPAG", seed=23),
        "ctr_red": make_container("ctr_red", (0.55, 0.16, 0.12), "ADEN LINE", seed=24),
        "ctr_slate": make_container("ctr_slate", (0.26, 0.30, 0.34), "CARGO EX", seed=25),
    }
    print("Generated", len(sets), "PBR texture sets in", TEX_DIR)
    return sets
