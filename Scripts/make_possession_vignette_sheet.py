"""Strip the vein strokes from the possession overlay sheet, keep the
blood-red vignette only.

The Creeping Veins sheet (120 frames @30fps, 11x11 grid, cell
512x363) is a soft radial vignette plus 12 thin high-alpha vein
strokes per frame. The user asked for no vein strokes, just the
blood-red vignette, fainter. Per frame we rebuild every pixel from
the median RGBA of its elliptical-radius bin: the vignette is
radially smooth so the median reproduces it (including the
heartbeat close-in over the loop), while the thin strokes are a
minority in every bin and vanish. The bottom-left HUD-zone alpha
mask (sparse corner, ~0.16 at the corner) is reapplied after
reconstruction. Re-running on the output is stable: the median
ignores the masked corner and the same mask is reapplied.

Overall faintness is NOT baked here; UNightmareHudWidget tick sets
render opacity to roughly half the previous value.

Usage: python3 Scripts/make_possession_vignette_sheet.py
Rewrites Content/UI/CreepingVeins/T_CreepingVeinsSheet.png in place;
then run Scripts/import_creeping_veins.py in UnrealEditor-Cmd to
reimport the texture and rebuild the material.
"""
import os

import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SHEET = os.path.join(ROOT, "Content", "UI", "CreepingVeins",
                     "T_CreepingVeinsSheet.png")
COLS, ROWS, FRAMES = 11, 11, 120
BIN_W = 0.005
R_MAX = 1.45


def reconstruct(cell):
    h, w, _ = cell.shape
    yy, xx = np.mgrid[0:h, 0:w]
    dx = (xx - (w - 1) / 2.0) / (w / 2.0)
    dy = (yy - (h - 1) / 2.0) / (h / 2.0)
    radius = np.sqrt(dx * dx + dy * dy)
    bins = np.minimum((radius / BIN_W).astype(int), int(R_MAX / BIN_W) - 1)
    nb = int(R_MAX / BIN_W)
    flat_bins = bins.ravel()
    profile = np.zeros((nb, 4))
    for b in range(nb):
        sel = flat_bins == b
        if not sel.any():
            continue
        px = cell.reshape(-1, 4)[sel]
        profile[b, 3] = np.median(px[:, 3])
        lit = px[px[:, 3] > 10]
        if len(lit):
            profile[b, :3] = np.median(lit[:, :3], axis=0)
    # Fill empty/transparent bins by nearest lit profile, then smooth.
    lit_bins = np.where(profile[:, 3] > 1)[0]
    if len(lit_bins):
        for b in range(nb):
            if profile[b, 3] <= 1 and b < lit_bins.max():
                near = lit_bins[np.argmin(np.abs(lit_bins - b))]
                profile[b, :3] = profile[near, :3]
    kernel = np.ones(9) / 9.0
    for ch in range(4):
        profile[:, ch] = np.convolve(
            np.pad(profile[:, ch], 4, mode="edge"), kernel, mode="valid")
    out = profile[flat_bins].reshape(h, w, 4)
    # Bottom-left HUD-zone mask: sparse corner so the ledger stays
    # readable (factor 0.16 at the corner, fading out by 38% across
    # and 38% up from the bottom).
    u = xx / w
    v = yy / h
    fx = np.clip((0.38 - u) / 0.38, 0, 1)
    fy = np.clip((v - 0.62) / 0.38, 0, 1)
    m = fx * fy
    m = m * m * (3 - 2 * m)
    out[:, :, 3] *= (1.0 - 0.84 * m)
    return np.clip(out, 0, 255).astype(np.uint8)


def main():
    sheet = np.array(Image.open(SHEET).convert("RGBA")).astype(float)
    sh, sw, _ = sheet.shape
    cw, ch = sw // COLS, sh // ROWS
    out = np.zeros_like(sheet, dtype=np.uint8)
    for f in range(FRAMES):
        r, c = divmod(f, COLS)
        cell = sheet[r * ch:(r + 1) * ch, c * cw:(c + 1) * cw]
        out[r * ch:(r + 1) * ch, c * cw:(c + 1) * cw] = reconstruct(cell)
    # Cells past frame 119 stay transparent.
    Image.fromarray(out).save(SHEET)
    print("wrote", SHEET, out.shape)


if __name__ == "__main__":
    main()
