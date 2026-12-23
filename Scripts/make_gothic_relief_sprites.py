"""Turn ZBrush gothic bakes into UI relief sprites.

Input (ThirdParty/ZBrushGothic/Exports/, from GothicOrnament.txt 07 or
GothicBatchTemplate.txt):
    T_Gothic_<Motif>_Height.png   grayscale height, backplate ~mid grey
    T_Gothic_<Motif>_Normal.png   tangent-space normal (UE DirectX green)
Output (same folder):
    T_Gothic_<Motif>_Relief.png   RGBA sprite: brass/blood tint shaded by
                                  the baked normal, alpha cut from height
                                  above the backplate level.
    T_Gothic_HudCornerFrame_Relief.png
                                  HudCorner mirrored into a full 4-corner
                                  frame (Slate cannot mirror a brush).

The widget (NightmareGothicOrnamentWidget) draws Relief sprites when the
imported textures exist and falls back to procedural line art otherwise,
so a missing bake never breaks the menu/HUD.

Usage: python make_gothic_relief_sprites.py [exports_dir]
Requires Pillow + numpy. Missing motifs are reported, not faked.
"""

import os
import sys

import numpy as np
from PIL import Image, ImageFilter

MOTIFS = ["PointedArch", "RoseWindow", "ThornVine", "BloodDrop", "HudCorner"]
EXTS = [".png", ".tif", ".tiff", ".tga", ".jpg"]
# sRGB-ish tints matching the procedural palette.
TINTS = {
    "PointedArch": (0.62, 0.47, 0.22),
    "RoseWindow": (0.66, 0.50, 0.24),
    "ThornVine": (0.34, 0.40, 0.24),
    "BloodDrop": (0.62, 0.07, 0.08),
    "HudCorner": (0.62, 0.47, 0.22),
}
LIGHT = np.array([-0.45, -0.65, 0.62], dtype=np.float32)  # from upper left
LIGHT /= np.linalg.norm(LIGHT)


def find(exports, base):
    for ext in EXTS:
        path = os.path.join(exports, base + ext)
        if os.path.isfile(path):
            return path
    return None


def load_gray(path):
    img = Image.open(path)
    if img.mode in ("I;16", "I"):
        arr = np.asarray(img).astype(np.float32)
        arr /= max(arr.max(), 1.0)
        return arr
    return np.asarray(img.convert("L")).astype(np.float32) / 255.0


def relief_sprite(height, normal_rgb, tint):
    # Backplate level from the image border (relief never touches it by
    # design; if it does, the median border is still the plaque level).
    border = np.concatenate(
        [height[0, :], height[-1, :], height[:, 0], height[:, -1]]
    )
    plate = float(np.median(border))
    hit = height[height > 0.02]
    if hit.size:
        plate = float(np.percentile(hit, 25))  # plaque level, border is empty
    span = max(float(height.max()) - plate, 1e-4)
    h = np.clip((height - plate) / span, 0.0, 1.0)
    # Alpha: soft cut just above the plaque so edges anti-alias.
    alpha = np.clip((h - 0.04) / 0.10, 0.0, 1.0)
    # Shading from baked normal; fall back to height gradient if flat.
    n = normal_rgb.astype(np.float32) / 255.0 * 2.0 - 1.0
    n[..., 1] *= -1.0  # UE DirectX green -> image-space light dir
    norm = np.linalg.norm(n, axis=2, keepdims=True)
    n = n / np.maximum(norm, 1e-4)
    diffuse = np.clip(np.tensordot(n, LIGHT, axes=([2], [0])), 0.0, 1.0)
    shade = 0.30 + 0.85 * diffuse + 0.35 * h
    rgb = np.empty(height.shape + (3,), dtype=np.float32)
    for c in range(3):
        rgb[..., c] = np.clip(tint[c] * shade, 0.0, 1.0)
    rgba = np.dstack([rgb, alpha])
    img = Image.fromarray((rgba * 255).astype(np.uint8), "RGBA")
    # 1px alpha feather to hide bake stair-steps at UI scale.
    a = img.split()[3].filter(ImageFilter.GaussianBlur(0.7))
    img.putalpha(a)
    return img


def main():
    exports = sys.argv[1] if len(sys.argv) > 1 else os.path.join(
        os.path.dirname(os.path.abspath(__file__)),
        "..", "ThirdParty", "ZBrushGothic", "Exports",
    )
    exports = os.path.normpath(exports)
    made, missing = [], []
    sprites = {}
    for motif in MOTIFS:
        h_path = find(exports, "T_Gothic_%s_Height" % motif)
        n_path = find(exports, "T_Gothic_%s_Normal" % motif)
        if not h_path or not n_path:
            missing.append(motif)
            continue
        height = load_gray(h_path)
        normal = np.asarray(Image.open(n_path).convert("RGB"))
        if normal.shape[:2] != height.shape:
            normal = np.asarray(
                Image.open(n_path).convert("RGB").resize(
                    (height.shape[1], height.shape[0]), Image.BILINEAR
                )
            )
        sprite = relief_sprite(height, normal, TINTS[motif])
        out = os.path.join(exports, "T_Gothic_%s_Relief.png" % motif)
        sprite.save(out)
        sprites[motif] = sprite
        made.append(out)
        print("RELIEF ok %s %dx%d" % (out, sprite.width, sprite.height))
    if "HudCorner" in sprites:
        corner = sprites["HudCorner"]
        frame = Image.new("RGBA", (corner.width * 2, corner.height * 2))
        frame.alpha_composite(corner, (0, 0))
        frame.alpha_composite(corner.transpose(Image.FLIP_LEFT_RIGHT),
                              (corner.width, 0))
        frame.alpha_composite(corner.transpose(Image.FLIP_TOP_BOTTOM),
                              (0, corner.height))
        frame.alpha_composite(
            corner.transpose(Image.FLIP_LEFT_RIGHT).transpose(
                Image.FLIP_TOP_BOTTOM),
            (corner.width, corner.height),
        )
        out = os.path.join(exports, "T_Gothic_HudCornerFrame_Relief.png")
        frame.save(out)
        made.append(out)
        print("RELIEF ok %s %dx%d" % (out, frame.width, frame.height))
    if missing:
        print("RELIEF missing bakes (not exported yet): " + ", ".join(missing))
    print("RELIEF DONE made=%d missing=%d" % (len(made), len(missing)))
    return 0 if made else 1


if __name__ == "__main__":
    sys.exit(main())
