"""Original procedural blood/grime decal textures (batch 4, 2026-12-24).

Self-made with Python/Pillow/NumPy only: no external image, scan,
preview or reference asset was used (in particular NOT the rejected
personal-use Fab Blood Decals or its previews, and not Megascans or
ZBrush). Released by the project as CC0; see
ThirdParty/CC0/SelfMadeDecals/LICENSE.txt.

Design intent (anti-cartoon): desaturated dark red-brown, irregular
noise-warped edges, feathered alpha, internal tonal variation, wet
variants get low roughness in the centre so lantern/moon specular
sells them instead of bright red albedo.

Outputs per variant: <name>_albedo.png (RGBA), <name>_rough.png,
<name>_normal.png, plus a contact sheet for visual inspection.
Deterministic: fixed seeds, re-running reproduces the same files.
"""
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "ThirdParty", "CC0", "SelfMadeDecals")
SIZE = 1024


def fbm(rng, octaves=(4, 8, 16, 32, 64, 128)):
    """Fractal value noise in [0,1], bilinear-upscaled random grids."""
    total = np.zeros((SIZE, SIZE), dtype=np.float32)
    amp, norm = 1.0, 0.0
    for cells in octaves:
        grid = (rng.random((cells, cells)) * 255).astype(np.uint8)
        layer = Image.fromarray(grid).resize((SIZE, SIZE), Image.BICUBIC)
        total += np.asarray(layer, dtype=np.float32) / 255.0 * amp
        norm += amp
        amp *= 0.55
    return total / norm


def smoothstep(edge0, edge1, x):
    t = np.clip((x - edge0) / (edge1 - edge0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def coords():
    yy, xx = np.mgrid[0:SIZE, 0:SIZE].astype(np.float32)
    return (xx - SIZE / 2) / (SIZE / 2), (yy - SIZE / 2) / (SIZE / 2)


def blob_mask(rng, radius=0.62, warp=0.34, squash_y=1.0, centre=(0.0, 0.0)):
    x, y = coords()
    n = fbm(rng, (4, 8, 16, 32))
    n2 = fbm(rng, (8, 16, 32, 64))
    dx = (x - centre[0]) + (n - 0.5) * warp
    dy = (y - centre[1]) / squash_y + (n2 - 0.5) * warp
    d = np.sqrt(dx * dx + dy * dy)
    mask = 1.0 - smoothstep(radius * 0.55, radius, d)
    # Ragged rim: high-frequency breakup eats into the edge.
    mask *= 0.72 + 0.45 * fbm(rng, (32, 64, 128, 256))
    return np.clip(mask, 0.0, 1.0)


def splat_layer(rng, drops):
    """Accumulate droplet splats. drops: (cx, cy, r, tail_angle, tail_len)
    in normalised [-1,1] space. Each drop is a soft disc plus a tapered
    tail, drawn on a small tile and pasted additively."""
    canvas = np.zeros((SIZE, SIZE), dtype=np.float32)
    for cx, cy, r, ang, tail in drops:
        px, py = (cx + 1) / 2 * SIZE, (cy + 1) / 2 * SIZE
        pr = max(2.0, r * SIZE / 2)
        reach = int(pr * (2.2 + tail) + 4)
        x0, x1 = int(px - reach), int(px + reach)
        y0, y1 = int(py - reach), int(py + reach)
        if x1 < 0 or y1 < 0 or x0 >= SIZE or y0 >= SIZE:
            continue
        yy, xx = np.mgrid[y0:y1, x0:x1].astype(np.float32)
        dx, dy = xx - px, yy - py
        ca, sa = np.cos(ang), np.sin(ang)
        along = dx * ca + dy * sa
        across = -dx * sa + dy * ca
        # Disc core.
        d = np.sqrt(dx * dx + dy * dy) / pr
        tile = 1.0 - smoothstep(0.45, 1.0, d)
        # Tapered tail behind the direction of travel.
        if tail > 0:
            t = np.clip(-along / (pr * tail * 2.0), 0.0, 1.0)
            width = pr * (0.55 * (1.0 - t) + 0.08)
            tail_mask = (1.0 - smoothstep(0.4, 1.0, np.abs(across) / np.maximum(width, 1.0)))
            tail_mask *= (1.0 - t) * (along < pr * 0.4)
            tile = np.maximum(tile, tail_mask * 0.85)
        sx0, sx1 = max(0, x0), min(SIZE, x1)
        sy0, sy1 = max(0, y0), min(SIZE, y1)
        canvas[sy0:sy1, sx0:sx1] = np.maximum(
            canvas[sy0:sy1, sx0:sx1],
            tile[sy0 - y0:sy1 - y0, sx0 - x0:sx1 - x0])
    return canvas


def streak_mask(rng, count, top=-0.95, colour_seed=0):
    """Vertical drip/grime streaks with wobble and droplet heads."""
    img = Image.new("L", (SIZE, SIZE), 0)
    draw = ImageDraw.Draw(img)
    for _ in range(count):
        x = rng.uniform(-0.82, 0.82)
        length = rng.uniform(0.35, 1.55)
        width = rng.uniform(0.008, 0.045)
        y = top + rng.uniform(0.0, 0.35)
        steps = 42
        phase, freq = rng.uniform(0, 6), rng.uniform(2.0, 4.5)
        pts = []
        for i in range(steps + 1):
            t = i / steps
            wob = np.sin(t * freq + phase) * 0.006 * t
            pts.append(((x + wob + 1) / 2 * SIZE,
                        (y + length * t + 1) / 2 * SIZE))
        w_px = max(2, int(width * SIZE / 2))
        fill = int(rng.uniform(150, 255))
        # Tapered segments: thick at source, hairline at the tail.
        for i in range(steps):
            t = i / steps
            draw.line([pts[i], pts[i + 1]], fill=fill,
                      width=max(1, int(w_px * (1.0 - 0.72 * t))))
        # Small elongated droplet head on most, not all, streaks.
        if rng.random() < 0.72:
            hx, hy = pts[-1]
            hr = w_px * rng.uniform(0.75, 1.15)
            draw.ellipse([hx - hr * 0.8, hy - hr * 1.5, hx + hr * 0.8, hy + hr * 1.5],
                         fill=int(rng.uniform(180, 255)))
    mask = np.asarray(img.filter(ImageFilter.GaussianBlur(3)),
                      dtype=np.float32) / 255.0
    # Fade with depth so streaks die out instead of ending uniformly.
    yy = np.linspace(0, 1, SIZE, dtype=np.float32)[:, None]
    mask *= np.clip(1.25 - yy * 0.55, 0.35, 1.0)
    mask *= 0.7 + 0.5 * fbm(rng, (16, 32, 64, 128))
    return np.clip(mask, 0.0, 1.0)


def capsule_mask(rng, segments):
    """Soft capsules: segments are (x0,y0,x1,y1,width) normalised."""
    img = Image.new("L", (SIZE, SIZE), 0)
    draw = ImageDraw.Draw(img)
    for x0, y0, x1, y1, w in segments:
        draw.line([((x0 + 1) / 2 * SIZE, (y0 + 1) / 2 * SIZE),
                   ((x1 + 1) / 2 * SIZE, (y1 + 1) / 2 * SIZE)],
                  fill=255, width=max(2, int(w * SIZE / 2)))
        for px, py in ((x0, y0), (x1, y1)):
            r = w * SIZE / 4
            cx, cy = (px + 1) / 2 * SIZE, (py + 1) / 2 * SIZE
            draw.ellipse([cx - r, cy - r, cx + r, cy + r], fill=255)
    mask = np.asarray(img.filter(ImageFilter.GaussianBlur(9)),
                      dtype=np.float32) / 255.0
    mask *= 0.62 + 0.55 * fbm(rng, (16, 32, 64, 128))
    return np.clip(mask, 0.0, 1.0)


# ---- Variant masks -------------------------------------------------------

def mask_splatter(rng):
    mask = blob_mask(rng, radius=0.34, warp=0.30) * 0.95
    drops = []
    for _ in range(340):
        ang = rng.uniform(0, 2 * np.pi)
        dist = 0.16 + abs(rng.normal(0, 0.30))
        cx, cy = np.cos(ang) * dist, np.sin(ang) * dist * 0.92
        r = max(0.004, 0.030 * np.exp(-dist * 2.4) * rng.uniform(0.4, 1.5))
        drops.append((cx, cy, r, ang, rng.uniform(0.5, 2.2)))
    for _ in range(700):  # fine mist speckle
        ang = rng.uniform(0, 2 * np.pi)
        dist = abs(rng.normal(0, 0.42))
        drops.append((np.cos(ang) * dist, np.sin(ang) * dist,
                      rng.uniform(0.002, 0.007), ang, 0.0))
    return np.clip(np.maximum(mask, splat_layer(rng, drops)), 0, 1)


def mask_drips(rng):
    mask = streak_mask(rng, 26)
    # Source smear along the top where the drips originate.
    x, y = coords()
    top = (1.0 - smoothstep(-1.0, -0.55, y)) * (0.55 + 0.5 * fbm(rng, (8, 16, 32)))
    top *= 1.0 - smoothstep(0.55, 0.95, np.abs(x))
    return np.clip(np.maximum(mask, top * 0.8), 0, 1)


def mask_pool(rng):
    mask = blob_mask(rng, radius=0.72, warp=0.42, squash_y=0.78)
    drops = []
    for _ in range(90):
        ang = rng.uniform(0, 2 * np.pi)
        dist = rng.uniform(0.55, 0.95)
        drops.append((np.cos(ang) * dist, np.sin(ang) * dist * 0.78,
                      rng.uniform(0.008, 0.035), ang, rng.uniform(0, 1.2)))
    return np.clip(np.maximum(mask, splat_layer(rng, drops) * 0.9), 0, 1)


def mask_drag(rng):
    # Horizontal body-drag: broad fading smear with parallel finger
    # streaks, heavy at the left (origin) and dying to the right.
    x, y = coords()
    n = fbm(rng, (8, 16, 32, 64))
    band = 1.0 - smoothstep(0.10, 0.42, np.abs(y + (n - 0.5) * 0.22))
    fade = np.clip(1.05 - (x + 0.9) / 1.8, 0.0, 1.0) ** 1.35
    mask = band * fade * (0.55 + 0.6 * fbm(rng, (16, 32, 64, 128)))
    fingers = []
    for i, fy in enumerate((-0.20, -0.07, 0.06, 0.19)):
        fingers.append((-0.88, fy + rng.uniform(-0.03, 0.03),
                        rng.uniform(0.35, 0.85), fy * 1.25, 0.055))
    mask = np.maximum(mask * 0.85, capsule_mask(rng, fingers) * fade)
    drops = [(rng.uniform(-0.9, 0.9), rng.uniform(-0.4, 0.4),
              rng.uniform(0.006, 0.025), 0.0, rng.uniform(0.5, 1.8))
             for _ in range(70)]
    return np.clip(np.maximum(mask, splat_layer(rng, drops) * fade), 0, 1)


def mask_hand_smear(rng):
    # Partial palm + fingers dragged downward; deliberately incomplete
    # and smeared so it reads as a smear, not a cartoon handprint.
    segs = []
    palm_x, palm_y = -0.05, -0.28
    for i, (fx, flen) in enumerate(((-0.34, 0.42), (-0.17, 0.58),
                                    (0.0, 0.64), (0.17, 0.55), (0.33, 0.36))):
        # Two-segment fingers with a slight bend, rooted inside palm.
        bend = rng.uniform(-0.045, 0.045)
        segs.append((palm_x + fx * 0.82, palm_y - 0.10,
                     palm_x + fx + bend, palm_y + flen * 0.52,
                     0.088 - abs(i - 2) * 0.009))
        segs.append((palm_x + fx + bend, palm_y + flen * 0.52,
                     palm_x + fx * 1.16 + bend * 1.6, palm_y + flen,
                     0.072 - abs(i - 2) * 0.008))
    mask = capsule_mask(rng, segs)
    palm = blob_mask(rng, radius=0.34, warp=0.30, squash_y=0.82,
                     centre=(palm_x, palm_y - 0.02))
    mask = np.maximum(mask, palm * 0.9)
    # Downward smear tail under the palm.
    tail = capsule_mask(rng, [(palm_x - 0.1, palm_y + 0.1, palm_x - 0.02, 0.92, 0.20),
                              (palm_x + 0.14, palm_y + 0.1, palm_x + 0.2, 0.78, 0.13)])
    x, y = coords()
    tail *= np.clip(1.1 - (y + 0.2), 0.15, 1.0)
    mask = np.maximum(mask, tail * 0.75)
    # Erase patches so the print is partial.
    erase = smoothstep(0.62, 0.85, fbm(rng, (4, 8, 16)))
    return np.clip(mask * (1.0 - erase * 0.85), 0, 1)


def mask_footprints(rng):
    mask = np.zeros((SIZE, SIZE), dtype=np.float32)
    # Alternating soles walking left->right, fading as blood dries.
    for i in range(7):
        cx = -0.82 + i * 0.27
        cy = 0.20 if i % 2 == 0 else -0.20
        strength = 1.0 - i * 0.11
        sole = blob_mask(rng, radius=0.145, warp=0.13, squash_y=0.48,
                         centre=(cx, cy))
        toe = blob_mask(rng, radius=0.075, warp=0.08, squash_y=0.62,
                        centre=(cx + 0.155, cy + rng.uniform(-0.02, 0.02)))
        heel = blob_mask(rng, radius=0.07, warp=0.07, squash_y=0.75,
                         centre=(cx - 0.185, cy))
        print_mask = np.maximum(np.maximum(sole, toe * 0.95), heel * 0.85)
        mask = np.maximum(mask, print_mask * strength)
    drops = [(rng.uniform(-0.95, 0.95), rng.uniform(-0.45, 0.45),
              rng.uniform(0.005, 0.018), 0.0, rng.uniform(0, 1.0))
             for _ in range(60)]
    return np.clip(np.maximum(mask, splat_layer(rng, drops) * 0.7), 0, 1)


def mask_dry_stain(rng):
    mask = blob_mask(rng, radius=0.78, warp=0.5, squash_y=0.85)
    # Cracked, flaking interior: high-frequency threshold holes.
    crack = smoothstep(0.55, 0.72, fbm(rng, (32, 64, 128, 256)))
    mask *= 1.0 - crack * 0.55
    ring = blob_mask(rng, radius=0.86, warp=0.5, squash_y=0.85)
    mask = np.maximum(mask, np.clip(ring - mask, 0, 1) * 0.55)  # tide line
    return np.clip(mask, 0, 1)


def mask_grime(rng):
    mask = streak_mask(rng, 40, top=-1.0)
    x, y = coords()
    wash = (1.0 - smoothstep(-1.0, 0.25, y)) * fbm(rng, (4, 8, 16, 32))
    wash *= 1.0 - smoothstep(0.7, 1.0, np.abs(x))
    return np.clip(np.maximum(mask * 0.9, wash * 0.85), 0, 1)


def mask_item_ring(rng):
    x, y = coords()
    d = np.sqrt(x * x + y * y)
    ring = 1.0 - smoothstep(0.018, 0.05, np.abs(d - 0.72))
    ring *= 0.55 + 0.55 * fbm(rng, (16, 32, 64))
    # Broken arc: gap where noise is low, like worn paint/brass inlay.
    ring *= smoothstep(0.30, 0.48, fbm(rng, (4, 8, 16)))
    inner = (1.0 - smoothstep(0.012, 0.035, np.abs(d - 0.60))) * 0.28
    return np.clip(np.maximum(ring, inner), 0, 1)


# name -> (mask fn, palette, alpha strength, wetness 0=dry..1=wet)
# Palette: (centre RGB, mid RGB, edge RGB) in sRGB 0-255, kept dark and
# desaturated so night lighting + fog cannot turn it cartoon red.
VARIANTS = {
    "blood_splatter": (mask_splatter, ((52,16,13),(92,29,21),(120,52,36)), 0.94, 0.85),
    "blood_drips": (mask_drips, ((50,15,12),(90,28,20),(118,50,35)), 0.92, 0.9),
    "blood_pool": (mask_pool, ((40,12,10),(80,24,18),(110,44,30)), 0.96, 1.0),
    "blood_drag": (mask_drag, ((48,16,13),(90,30,22),(118,52,36)), 0.92, 0.75),
    "blood_hand_smear": (mask_hand_smear, ((52,16,13),(94,30,22),(122,54,37)), 0.88, 0.8),
    "blood_footprints": (mask_footprints, ((56,20,15),(96,34,24),(122,56,38)), 0.86, 0.65),
    "blood_dry_stain": (mask_dry_stain, ((62,36,24),(98,58,38),(128,84,54)), 0.86, 0.08),
    "grime_streaks": (mask_grime, ((34,29,22),(60,52,40),(90,80,62)), 0.88, 0.15),
    "item_ring": (mask_item_ring, ((235, 235, 235), (220, 220, 220), (200, 200, 200)), 0.85, 0.3),
}


def colourise(rng, mask, palette, alpha_strength, wetness):
    centre, mid, edge = [np.array(c, dtype=np.float32) for c in palette]
    tone = np.clip(mask * 0.75 + fbm(rng, (16, 32, 64, 128)) * 0.45, 0, 1)
    rgb = np.zeros((SIZE, SIZE, 3), dtype=np.float32)
    low = tone < 0.5
    t_low = (tone / 0.5)[..., None]
    t_high = ((tone - 0.5) / 0.5)[..., None]
    rgb[low] = (edge + (mid - edge) * t_low)[low]
    rgb[~low] = (mid + (centre - mid) * t_high)[~low]
    # Fine grain so flat areas never read as vector shapes.
    grain = 0.88 + 0.24 * fbm(rng, (128, 256))
    rgb *= grain[..., None]
    alpha = np.clip(mask, 0, 1) ** 0.85 * alpha_strength
    rgba = np.dstack([np.clip(rgb, 0, 255), alpha * 255]).astype(np.uint8)
    # Roughness: wet centre is glossy, feathered edge dries out.
    wet_rough = 0.34 + 0.32 * (1.0 - mask)
    dry_rough = 0.88 + 0.10 * fbm(rng, (32, 64, 128))
    rough = wet_rough * wetness + dry_rough * (1.0 - wetness)
    rough = np.clip(rough, 0.05, 1.0)
    # Normal-ish map from the blurred mask height field.
    height = np.asarray(
        Image.fromarray((mask * 255).astype(np.uint8)).filter(
            ImageFilter.GaussianBlur(9)), dtype=np.float32) / 255.0
    gy, gx = np.gradient(height)
    strength = 0.85 * (0.35 + 0.65 * wetness)
    nx, ny, nz = -gx * strength, gy * strength, np.ones_like(height)
    inv = 1.0 / np.sqrt(nx * nx + ny * ny + nz * nz)
    normal = np.dstack([(nx * inv * 0.5 + 0.5) * 255,
                        (ny * inv * 0.5 + 0.5) * 255,
                        (nz * inv * 0.5 + 0.5) * 255]).astype(np.uint8)
    return rgba, (rough * 255).astype(np.uint8), normal


def main():
    os.makedirs(OUT, exist_ok=True)
    tiles = []
    for i, (name, (fn, palette, alpha_strength, wetness)) in enumerate(VARIANTS.items()):
        rng = np.random.default_rng(20261224 + i * 131)
        mask = fn(rng)
        rgba, rough, normal = colourise(rng, mask, palette, alpha_strength, wetness)
        Image.fromarray(rgba, "RGBA").save(os.path.join(OUT, name + "_albedo.png"))
        Image.fromarray(rough, "L").save(os.path.join(OUT, name + "_rough.png"))
        Image.fromarray(normal, "RGB").save(os.path.join(OUT, name + "_normal.png"))
        print("DECAL %-18s coverage=%.3f" % (name, float((mask > 0.05).mean())))
        # Contact-sheet tile over a mid wood-grey so alpha edges judge fairly.
        bg = Image.new("RGBA", (SIZE, SIZE), (96, 82, 66, 255))
        bg.alpha_composite(Image.fromarray(rgba, "RGBA"))
        tiles.append((name, bg.resize((384, 384), Image.LANCZOS)))
    cols = 3
    rows = (len(tiles) + cols - 1) // cols
    sheet = Image.new("RGB", (cols * 384, rows * 410), (24, 22, 20))
    draw = ImageDraw.Draw(sheet)
    for i, (name, tile) in enumerate(tiles):
        x, y = (i % cols) * 384, (i // cols) * 410
        sheet.paste(tile.convert("RGB"), (x, y + 26))
        draw.text((x + 8, y + 6), name, fill=(230, 220, 200))
    sheet_path = os.path.join(ROOT, "docs", "art_preproduction",
                              "selfmade_decals_contact.png")
    os.makedirs(os.path.dirname(sheet_path), exist_ok=True)
    sheet.save(sheet_path)
    print("CONTACT SHEET " + sheet_path)


if __name__ == "__main__":
    main()
