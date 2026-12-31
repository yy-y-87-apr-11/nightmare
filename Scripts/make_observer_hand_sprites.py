"""Render observer HUD hand-bone sprites from the CC0 Human Hand Bones GLB.

Source: Mint "Human Hand Bones" (CC0 1.0, commercial use, no credit
required), https://mint.gg/free-3d-models/human-hand-bones
The GLB is one fused static mesh (no skeleton), so finger poses are
vertex deformation: each finger bends along its own axis toward the
palm (+z) on a circular arc. Poses: open (idle/lit), curl (grabbing
left / channeling possess right), fist (punching item, both hands).
Palms face the SCREEN CENTRE, not the player's face (2026-12-31
user correction): left palm normal points right, right palm normal
points left, so both hands read as side silhouettes framing the
centre, Soul Sacrifice save/sacrifice layout. Fingers point up and
lean slightly toward the centre; curling bends the fingers toward
the centre. Right hand is mirrored.
Output: Content/UI/ObserverHands/T_Hand{Open,Curl,Fist}_{L,R}.png
Run: python3 Scripts/make_observer_hand_sprites.py [glb_path]
"""
import json
import os
import struct
import sys

import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "Content", "UI", "ObserverHands")
GLB = sys.argv[1] if len(sys.argv) > 1 else os.path.join(OUT, "human-hand-bones.glb")


def load_glb(path):
    d = open(path, "rb").read()
    ln = struct.unpack("<I", d[12:16])[0]
    j = json.loads(d[20:20 + ln])
    off = 20 + ln
    bln = struct.unpack("<I", d[off:off + 4])[0]
    buf = d[off + 8:off + 8 + bln]

    def acc(i):
        a = j["accessors"][i]
        bv = j["bufferViews"][a["bufferView"]]
        dt = {5126: np.float32, 5123: np.uint16, 5125: np.uint32}[a["componentType"]]
        n = {"SCALAR": 1, "VEC2": 2, "VEC3": 3}[a["type"]]
        return np.frombuffer(buf, dtype=dt, count=a["count"] * n,
                             offset=bv.get("byteOffset", 0) + a.get("byteOffset", 0)).reshape(-1, n)

    prim = j["meshes"][0]["primitives"][0]
    return (acc(prim["attributes"]["POSITION"]).astype(np.float64),
            acc(prim["indices"]).reshape(-1, 3).astype(np.int64))


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


# (knuckle base, fingertip, curl scale); thumb last. Model space:
# fingers +y, palm +z, thumb +x. Pedestal/forearm below y=-0.32 cut.
FINGERS = [((-0.30, 0.24, -0.06), (-0.47, 0.46, 0.02), 0.9),
           ((-0.19, 0.27, -0.08), (-0.27, 0.83, -0.10), 1.0),
           ((-0.02, 0.28, -0.09), (-0.02, 0.95, -0.12), 1.0),
           ((0.15, 0.27, -0.08), (0.23, 0.86, -0.10), 1.0),
           ((0.22, -0.04, 0.02), (0.47, 0.46, 0.20), 0.55)]


def curl(V, total):
    best = np.full(len(V), 1e9)
    out = V.copy()
    palm = np.array([0.0, 0.0, 1.0])
    for base, tip, scale in FINGERS:
        b = np.array(base)
        d = np.array(tip) - b
        length = np.linalg.norm(d)
        d /= length
        rel = V - b
        s = rel @ d
        lat = rel - np.outer(s, d)
        dist = np.linalg.norm(lat, axis=1) + np.maximum(-s, 0) * 2
        k = total * scale / length
        phi = k * np.maximum(s, 0)
        side = np.cross(d, palm)
        side /= np.linalg.norm(side)
        lat_side = lat @ side
        lat_palm = lat @ palm
        arc = (b + np.outer(np.sin(phi) / max(k, 1e-6), d)
               + np.outer((1 - np.cos(phi)) / max(k, 1e-6), palm)
               + np.outer(lat_side, side)
               + np.outer(lat_palm * np.cos(phi), palm)
               - np.outer(lat_palm * np.sin(phi), d))
        w = smooth(-0.03, 0.10, s)
        cand = V * (1 - w[:, None]) + arc * w[:, None]
        m = dist < best
        best[m] = dist[m]
        out[m] = cand[m]
    return out


def Rx(a):
    c, s = np.cos(a), np.sin(a)
    return np.array([[1, 0, 0], [0, c, -s], [0, s, c]], float)


def Ry(a):
    c, s = np.cos(a), np.sin(a)
    return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]], float)


def Rz(a):
    c, s = np.cos(a), np.sin(a)
    return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]], float)


def render(V, F, rot, size=640, base=(228, 218, 198)):
    """Painter render, camera at +z. Fixed bounds so poses align."""
    P = V @ rot.T
    tris = P[F]
    order = np.argsort(tris[:, :, 2].mean(1))
    img = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    dr = ImageDraw.Draw(img)
    sc = size * 0.38
    xy = P[:, :2] * sc + np.array([size / 2, size * 0.38])
    xy[:, 1] = size - xy[:, 1]
    a, b, c = tris[:, 0], tris[:, 1], tris[:, 2]
    fn = np.cross(b - a, c - a)
    fn /= np.maximum(np.linalg.norm(fn, axis=1, keepdims=True), 1e-9)
    dif = np.clip(fn @ np.array([0.35, 0.55, 0.76]), 0, 1)
    shade = 0.34 + 0.66 * dif
    for i in order:
        if fn[i, 2] < -0.02:
            continue
        col = tuple(int(min(255, base[k] * shade[i])) for k in range(3)) + (255,)
        dr.polygon([tuple(xy[t]) for t in F[i]], fill=col)
    return img


def main():
    V, F = load_glb(GLB)
    keep = np.where(V[:, 1] > -0.32)[0]
    remap = -np.ones(len(V), int)
    remap[keep] = np.arange(len(keep))
    Fk = remap[F[np.all(remap[F] >= 0, axis=1)]]
    Vk = V[keep]
    poses = {"Open": curl(Vk, 0.3), "Curl": curl(Vk, 2.0)}
    # Fist: thumb tucked (scale 0) -- curled, it hooks out toward the
    # centre like a claw in side profile.
    saved = FINGERS[4]
    globals()["FINGERS"] = FINGERS[:4] + [(saved[0], saved[1], 0.0)]
    poses["Fist"] = curl(Vk, 4.8)
    globals()["FINGERS"] = FINGERS[:4] + [saved]
    os.makedirs(OUT, exist_ok=True)
    for name, P in poses.items():
        for side in ("L", "R"):
            Q, FF = P.copy(), Fk
            if side == "R":
                Q[:, 0] *= -1
                FF = Fk[:, ::-1]
            # Palm (+z in model space) rotated to face the screen
            # centre: left palm -> +x (right), right palm -> -x.
            # 78deg, not a flat 90, so the finger bones keep a
            # readable sliver of depth instead of collapsing.
            yaw = np.deg2rad(78.0 if side == "L" else -78.0)
            if name == "Fist":  # fist thrust diagonally at the centre
                rot = Rz(np.deg2rad(-45.0 if side == "L" else 45.0)) @ Ry(yaw)
            else:  # fingers up, leaning slightly toward the centre
                rot = Rz(np.deg2rad(-8.0 if side == "L" else 8.0)) @ Ry(yaw)
            path = os.path.join(OUT, "T_Hand%s_%s.png" % (name, side))
            img = render(Q, FF, rot)
            bb = img.getbbox()
            if bb:  # crop to bone so HUD size = hand size
                pad = 18
                img = img.crop((max(0,bb[0]-pad), max(0,bb[1]-pad), min(img.width,bb[2]+pad), min(img.height,bb[3]+pad)))
            img.save(path)
            print("wrote", path)


if __name__ == "__main__":
    main()
