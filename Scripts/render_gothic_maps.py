"""Render planar Height+Normal maps from ZBrush-exported gothic motif OBJs.

ZBrush batch (GothicBatchTemplate.txt) builds/merges/DynaMesh/polishes each
motif and exports <Motif>_Low.obj. UI relief sprites need a front planar
projection (silhouette readable); ZBrush PUV/ZRemesher UV bake scrambles
that and hung in batch, so maps are rasterized here from the actual
ZBrush mesh: orthographic front view, z-buffer, interpolated normals.
Outputs T_Gothic_<Motif>_Height.png / _Normal.png in Exports, then
make_gothic_relief_sprites.py turns them into Relief sprites.
"""
import os, sys
import numpy as np
from PIL import Image

MOTIFS = ["PointedArch", "RoseWindow", "ThornVine", "BloodDrop", "HudCorner"]
SIZE = 1024

def load_obj(path):
    verts, norms, faces = [], [], []
    with open(path, "r", errors="ignore") as f:
        for line in f:
            if line.startswith("v "):
                verts.append([float(x) for x in line.split()[1:4]])
            elif line.startswith("vn "):
                norms.append([float(x) for x in line.split()[1:4]])
            elif line.startswith("f "):
                idx = []
                for tok in line.split()[1:]:
                    parts = tok.split("/")
                    vi = int(parts[0]) - 1
                    ni = int(parts[2]) - 1 if len(parts) > 2 and parts[2] else -1
                    idx.append((vi, ni))
                for k in range(1, len(idx) - 1):
                    faces.append((idx[0], idx[k], idx[k + 1]))
    return np.array(verts, np.float32), np.array(norms, np.float32), faces

def render(path, height_out, normal_out):
    v, vn, faces = load_obj(path)
    # Motif space: X right, Y up, Z toward viewer (relief front +Z).
    lo, hi = v.min(0), v.max(0)
    span = np.maximum(hi - lo, 1e-6)
    # Square canvas, fit longer axis, 4% margin.
    scale = (SIZE * 0.92) / max(span[0], span[1])
    cx, cy = (lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2
    px = (v[:, 0] - cx) * scale + SIZE / 2
    py = SIZE / 2 + (v[:, 1] - cy) * scale  # OBJ Y is flipped vs motif space
    pz = -v[:, 2]  # relief front faces -Z in exported OBJ
    zbuf = np.full((SIZE, SIZE), -1e9, np.float32)
    nbuf = np.zeros((SIZE, SIZE, 3), np.float32)
    nbuf[..., 2] = 1.0
    for tri in faces:
        vi = [t[0] for t in tri]
        xs, ys, zs = px[vi], py[vi], pz[vi]
        x0, x1 = int(max(0, np.floor(xs.min()))), int(min(SIZE - 1, np.ceil(xs.max())))
        y0, y1 = int(max(0, np.floor(ys.min()))), int(min(SIZE - 1, np.ceil(ys.max())))
        if x1 < x0 or y1 < y0:
            continue
        # Face normal (front-facing check + fallback shading)
        e1 = v[vi[1]] - v[vi[0]]; e2 = v[vi[2]] - v[vi[0]]
        fn = np.cross(e1, e2)
        ln = np.linalg.norm(fn)
        if ln < 1e-9:
            continue
        fn = fn / ln
        if fn[2] > 0.02:  # back face (front is -Z)
            continue
        if len(vn) and all(t[1] >= 0 for t in tri):
            ns = vn[[t[1] for t in tri]]
        else:
            ns = np.tile(fn, (3, 1))
        denom = (ys[1] - ys[2]) * (xs[0] - xs[2]) + (xs[2] - xs[1]) * (ys[0] - ys[2])
        if abs(denom) < 1e-9:
            continue
        gx, gy = np.meshgrid(np.arange(x0, x1 + 1), np.arange(y0, y1 + 1))
        w0 = ((ys[1] - ys[2]) * (gx - xs[2]) + (xs[2] - xs[1]) * (gy - ys[2])) / denom
        w1 = ((ys[2] - ys[0]) * (gx - xs[2]) + (xs[0] - xs[2]) * (gy - ys[2])) / denom
        w2 = 1 - w0 - w1
        inside = (w0 >= -0.001) & (w1 >= -0.001) & (w2 >= -0.001)
        if not inside.any():
            continue
        z = w0 * zs[0] + w1 * zs[1] + w2 * zs[2]
        sub = zbuf[y0:y1 + 1, x0:x1 + 1]
        hit = inside & (z > sub)
        if not hit.any():
            continue
        sub[hit] = z[hit]
        n = (w0[..., None] * ns[0] + w1[..., None] * ns[1] + w2[..., None] * ns[2])
        nl = np.linalg.norm(n, axis=2, keepdims=True)
        n = n / np.maximum(nl, 1e-6)
        nsub = nbuf[y0:y1 + 1, x0:x1 + 1]
        nn = n[hit].copy(); nn[:, 2] *= -1; nn[:, 1] *= -1; nsub[hit] = nn
    hit_mask = zbuf > -1e8
    plate = float(np.median(zbuf[hit_mask])) if hit_mask.any() else 0.0
    # Backplate front is near the low percentile of hit depths.
    plate = float(np.percentile(zbuf[hit_mask], 20)) if hit_mask.any() else 0.0
    zmax = float(zbuf[hit_mask].max()) if hit_mask.any() else 1.0
    h = np.zeros((SIZE, SIZE), np.float32)
    h[hit_mask] = 0.5 + 0.5 * np.clip((zbuf[hit_mask] - plate) / max(zmax - plate, 1e-6), 0, 1)
    Image.fromarray((h * 255).astype(np.uint8)).save(height_out)
    # Tangent-space normal, UE DirectX (green down = -Y in image space).
    nimg = np.empty((SIZE, SIZE, 3), np.uint8)
    nimg[..., 0] = ((nbuf[..., 0] * 0.5 + 0.5) * 255).astype(np.uint8)
    nimg[..., 1] = ((-nbuf[..., 1] * 0.5 + 0.5) * 255).astype(np.uint8)
    nimg[..., 2] = ((np.abs(nbuf[..., 2]) * 0.5 + 0.5) * 255).astype(np.uint8)
    Image.fromarray(nimg).save(normal_out)
    print(f"MAPS {os.path.basename(path)} verts={len(v)} faces={len(faces)} "
          f"hit={hit_mask.mean():.3f} zplate={plate:.3f} zmax={zmax:.3f}")

def main():
    exports = sys.argv[1] if len(sys.argv) > 1 else os.path.normpath(os.path.join(
        os.path.dirname(os.path.abspath(__file__)), "..", "ThirdParty", "ZBrushGothic", "Exports"))
    made, missing = 0, []
    for m in MOTIFS:
        obj = os.path.join(exports, f"{m}_Low.obj")
        if not os.path.isfile(obj):
            missing.append(m); continue
        render(obj, os.path.join(exports, f"T_Gothic_{m}_Height.png"),
               os.path.join(exports, f"T_Gothic_{m}_Normal.png"))
        made += 1
    if missing:
        print("MAPS missing OBJ: " + ", ".join(missing))
    print(f"MAPS DONE made={made} missing={len(missing)}")
    return 0 if made else 1

if __name__ == "__main__":
    sys.exit(main())
