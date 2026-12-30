"""Prepare the CC0 MakeHuman survivor GLB for Unreal import.

Input : suited.glb from kunalkushwaha/vsim packages/assets/library
        (MakeHuman/MPFB2 output, CC0; see ThirdParty/CC0/SOURCES.md).
Output: ThirdParty/CC0/characters/survivor_suited.glb

Only metadata is changed, geometry/skin/animations/textures are untouched:
- materials: alphaMode BLEND -> removed (OPAQUE). The source marks every
  material BLEND, which imports as translucent in Unreal and sorts badly
  against the L4D2 fog/grade; the textures are fully opaque clothing/skin.
- animation names capitalized (idle->Idle, walk->Walk, run->Run,
  wave->Wave) so imported AnimSequence names match the C++ paths.
- Walk clip frontal-plane correction: the CMU retarget in the source
  file adducts upper arms/thighs across the body (hands and feet cross
  the midline, verified by FK: hand_l x=-0.19, foot_l x=-0.15 while
  thigh_l x=+0.12). Scaling the forward-axis (glTF +Z) component of
  each proximal bone's delta rotation (arms keep 0.45, thighs keep
  0.10) restores elbows/knees/hands/feet to their own sides while
  keeping the mocap sagittal swing. Guarded by an extras marker so
  re-running on an already-fixed file is a no-op for this step.
"""
import json
import math
import struct
import sys

src, dst = sys.argv[1], sys.argv[2]
data = open(src, "rb").read()
assert data[:4] == b"glTF", "not a GLB"
json_len = struct.unpack("<I", data[12:16])[0]
gltf = json.loads(data[20:20 + json_len])
rest = data[20 + json_len:]  # BIN chunk, copied verbatim

for mat in gltf.get("materials", []):
    mat.pop("alphaMode", None)
for anim in gltf.get("animations", []):
    anim["name"] = anim["name"].capitalize()


# --- Walk frontal-plane correction (see docstring) ---
if not gltf.get("extras", {}).get("nightmare_walk_fix"):
    bin_len = struct.unpack("<I", rest[0:4])[0]
    bin_data = bytearray(rest[8:8 + bin_len])
    tail = rest[8 + bin_len:]

    def acc_offset(acc_idx):
        acc = gltf["accessors"][acc_idx]
        view = gltf["bufferViews"][acc["bufferView"]]
        return view.get("byteOffset", 0) + acc.get("byteOffset", 0), acc["count"]

    def qmul(a, b):
        x1, y1, z1, w1 = a
        x2, y2, z2, w2 = b
        return (w1*x2 + x1*w2 + y1*z2 - z1*y2,
                w1*y2 - x1*z2 + y1*w2 + z1*x2,
                w1*z2 + x1*y2 - y1*x2 + z1*w2,
                w1*w2 - x1*x2 - y1*y2 - z1*z2)

    def qmat(q):
        x, y, z, w = q
        return ((1-2*(y*y+z*z), 2*(x*y-z*w), 2*(x*z+y*w)),
                (2*(x*y+z*w), 1-2*(x*x+z*z), 2*(y*z-x*w)),
                (2*(x*z-y*w), 2*(y*z+x*w), 1-2*(x*x+y*y)))

    def matvec(m, v):
        return tuple(sum(m[r][c] * v[c] for c in range(3)) for r in range(3))

    def matTvec(m, v):
        return tuple(sum(m[c][r] * v[c] for c in range(3)) for r in range(3))

    def matmul(a, b):
        return tuple(tuple(sum(a[r][k] * b[k][c] for k in range(3))
                           for c in range(3)) for r in range(3))

    parent = {}
    for i, node in enumerate(gltf["nodes"]):
        for c in node.get("children", []):
            parent[c] = i

    def rest_world_rot(i):
        chain = []
        while True:
            chain.append(i)
            if i not in parent:
                break
            i = parent[i]
        rot = ((1, 0, 0), (0, 1, 0), (0, 0, 1))
        for j in reversed(chain):
            rot = matmul(rot, qmat(gltf["nodes"][j].get("rotation", [0, 0, 0, 1])))
        return rot

    keep = {"upperarm_l": 0.45, "upperarm_r": 0.45,
            "thigh_l": 0.10, "thigh_r": 0.10}
    for anim in gltf.get("animations", []):
        if anim["name"] != "Walk":
            continue
        for ch in anim["channels"]:
            node = gltf["nodes"][ch["target"]["node"]]
            if ch["target"]["path"] != "rotation" or node.get("name") not in keep:
                continue
            rest_q = tuple(node.get("rotation", [0, 0, 0, 1]))
            rest_inv = (-rest_q[0], -rest_q[1], -rest_q[2], rest_q[3])
            parent_rot = rest_world_rot(parent[ch["target"]["node"]])
            sampler = anim["samplers"][ch["sampler"]]
            offset, count = acc_offset(sampler["output"])
            for k in range(count):
                q = struct.unpack_from("<4f", bin_data, offset + k * 16)
                delta = qmul(q, rest_inv)
                if delta[3] < 0:
                    delta = tuple(-c for c in delta)
                s = math.sqrt(sum(c * c for c in delta[:3]))
                if s < 1e-8:
                    continue
                angle = 2 * math.atan2(s, delta[3])
                vec = tuple(c / s * angle for c in delta[:3])
                world = list(matvec(parent_rot, vec))
                world[2] *= keep[node["name"]]  # glTF +Z = character forward
                vec = matTvec(parent_rot, world)
                theta = math.sqrt(sum(c * c for c in vec))
                if theta < 1e-8:
                    fixed_delta = (0.0, 0.0, 0.0, 1.0)
                else:
                    f = math.sin(theta / 2) / theta
                    fixed_delta = (vec[0]*f, vec[1]*f, vec[2]*f, math.cos(theta / 2))
                fixed = qmul(fixed_delta, rest_q)
                norm = math.sqrt(sum(c * c for c in fixed))
                fixed = tuple(c / norm for c in fixed)
                struct.pack_into("<4f", bin_data, offset + k * 16, *fixed)
    gltf.setdefault("extras", {})["nightmare_walk_fix"] = 1
    rest = struct.pack("<I", bin_len) + rest[4:8] + bytes(bin_data) + tail

json_bytes = json.dumps(gltf, separators=(",", ":")).encode()
json_bytes += b" " * ((4 - len(json_bytes) % 4) % 4)
out = b"glTF" + struct.pack("<II", 2, 12 + 8 + len(json_bytes) + len(rest))
out += struct.pack("<I", len(json_bytes)) + b"JSON" + json_bytes + rest
open(dst, "wb").write(out)
print("WROTE", dst, len(out),
      "anims", [a["name"] for a in gltf["animations"]],
      "mats", [(m.get("name"), m.get("alphaMode")) for m in gltf["materials"]])
