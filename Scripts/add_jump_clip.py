"""Add Jump clip to survivor_suited.glb (in place, idempotent).

Real-human jump key poses (no jump clip existed; airborne fell back to
Idle, which read as a stiff T-ish pose in PIE). One 1.42s clip whose
timeline C++ scrubs by vertical velocity instead of free-running:

  0.00 crouch-push   knees bent ~70deg, hips back/down, torso leaned
                     forward, arms swung back-down (countermovement)
  0.10 extension     legs extended trailing, toes pointed, arms swung
                     up-forward to head height, pelvis at full height
  0.32 rising        knees drawing up (left higher, running-jump
                     asymmetry), arms descending out to the sides
  0.58 apex          max tuck (knees ~90deg, shins folded, not a ball),
                     arms out-down for balance (deliberately not a T)
  0.85 descent       legs extending down, feet dorsiflexed ready,
                     arms forward-down
  1.15 touchdown     legs reaching down-forward, toes first, slight
                     stagger, arms forward for balance
  1.28 absorption    pelvis drops, knees/hips flex, torso leans,
                     arms swing down-back (landing cushion)
  1.42 recover       exact Aim pose, so landing blends into Aim/AimWalk

C++ (ANightmareDevCharacter::ComputeJumpClipTime) maps airborne
Vz/JumpZVelocity in [+1,-1] onto [0,1.15]; the landing timer then
plays [1.15,1.42]. Long falls clamp at the touchdown-reach pose.

Base pose is the Aim clip mid-frame (fingers keep the rifle grip;
non-keyed bones are collapsed to a single constant key so the clip
is exactly 1.42s). Segment directions are glTF world dirs
(x=left, y=up, z=forward), solved parent-first by aligning each
bone's +Y segment axis, same method as add_roll_tuck_clip.py.
Pelvis translation keys add the crouch/extension/landing height.

After running this, re-import on the agent node
(Scripts/import_skeletal_characters.py) so the
survivor_suitedJump AnimSequence asset exists for C++ to load.
"""
import copy, json, math, struct, sys
path = sys.argv[1] if len(sys.argv) > 1 else "ThirdParty/CC0/characters/survivor_suited.glb"
data = open(path, "rb").read()
assert data[:4] == b"glTF"
json_len = struct.unpack("<I", data[12:16])[0]
gltf = json.loads(data[20:20+json_len])
rest = data[20+json_len:]
bin_len = struct.unpack("<I", rest[:4])[0]
bin_data = bytearray(rest[8:8+bin_len]); tail = rest[8+bin_len:]
parent = {}
for i, n in enumerate(gltf["nodes"]):
    for c in n.get("children", []): parent[c] = i
name2idx = {n.get("name"): i for i, n in enumerate(gltf["nodes"])}

def qmul(a,b):
    x1,y1,z1,w1=a; x2,y2,z2,w2=b
    return (w1*x2+x1*w2+y1*z2-z1*y2, w1*y2-x1*z2+y1*w2+z1*x2,
            w1*z2+x1*y2-y1*x2+z1*w2, w1*w2-x1*x2-y1*y2-z1*z2)
def qinv(q): return (-q[0],-q[1],-q[2],q[3])
def qrot(q,v):
    u=q[:3]
    c=(u[1]*v[2]-u[2]*v[1], u[2]*v[0]-u[0]*v[2], u[0]*v[1]-u[1]*v[0])
    cc=(u[1]*c[2]-u[2]*c[1], u[2]*c[0]-u[0]*c[2], u[0]*c[1]-u[1]*c[0])
    return tuple(v[i]+2*(q[3]*c[i]+cc[i]) for i in range(3))
def norm(v):
    l=math.sqrt(sum(x*x for x in v)); return tuple(x/l for x in v)
def align_q(src,dst):
    src,dst=norm(src),norm(dst)
    axis=(src[1]*dst[2]-src[2]*dst[1], src[2]*dst[0]-src[0]*dst[2], src[0]*dst[1]-src[1]*dst[0])
    s=math.sqrt(sum(x*x for x in axis)); c=sum(src[i]*dst[i] for i in range(3))
    assert c > -0.9, ("segment dir near-opposite base dir", src, dst)
    if s<1e-8: return (0,0,0,1)
    axis=tuple(x/s for x in axis); half=math.atan2(s,c)/2
    return (axis[0]*math.sin(half),axis[1]*math.sin(half),axis[2]*math.sin(half),math.cos(half))
def acc_values(idx):
    a=gltf["accessors"][idx]; v=gltf["bufferViews"][a["bufferView"]]
    o=v.get("byteOffset",0)+a.get("byteOffset",0)
    n={"SCALAR":1,"VEC3":3,"VEC4":4}[a["type"]]
    return [struct.unpack_from("<"+"f"*n,bin_data,o+i*4*n) for i in range(a["count"])]

aim = next(a for a in gltf["animations"] if a["name"]=="Aim")
pose={}
for ch in aim["channels"]:
    vals=acc_values(aim["samplers"][ch["sampler"]]["output"])
    pose.setdefault(ch["target"]["node"],{})[ch["target"]["path"]]=vals[len(vals)//2]

# Parent-first bone order for the direction solve.
BONES = ["pelvis","spine_01","spine_02","spine_03","neck_01","head",
         "clavicle_l","upperarm_l","lowerarm_l","hand_l",
         "clavicle_r","upperarm_r","lowerarm_r","hand_r",
         "thigh_l","calf_l","foot_l","ball_l",
         "thigh_r","calf_r","foot_r","ball_r"]

def mirror(dirs):
    """Fill right-side dirs by mirroring left (x -> -x) unless given."""
    out=dict(dirs)
    for bone,d in dirs.items():
        if bone.endswith("_l"):
            out.setdefault(bone[:-2]+"_r", (-d[0],d[1],d[2]))
    return out

# (time, pelvis_up_offset_m, pelvis_fwd_offset_m, {bone: world dir})
# Last key has no dirs: exact Aim pose.
KEYS = [
 (0.00, -0.17, -0.03, mirror({
    "pelvis":(0,0.82,-0.57),"spine_01":(0,0.90,0.44),"spine_02":(0,0.84,0.54),
    "spine_03":(0,0.78,0.63),"neck_01":(0,0.92,0.39),"head":(0,0.98,0.20),
    "clavicle_l":(0.95,-0.28,0.12),"upperarm_l":(0.42,-0.52,-0.78),
    "lowerarm_l":(0.28,-0.88,-0.37),"hand_l":(0.24,-0.93,-0.28),
    "thigh_l":(0.10,-0.72,0.69),"calf_l":(0.06,-0.90,-0.43),
    "foot_l":(0.02,-0.30,0.95),"ball_l":(0.0,-0.55,0.83),
    "thigh_r":(-0.10,-0.78,0.62),"calf_r":(-0.06,-0.93,-0.36),
    "foot_r":(-0.02,-0.35,0.94),"ball_r":(0.0,-0.60,0.80)})),
 (0.10, 0.03, 0.02, mirror({
    "pelvis":(0,0.97,-0.24),"spine_01":(0,0.99,0.05),"spine_02":(0,1.0,0.0),
    "spine_03":(0,0.99,-0.08),"neck_01":(0,0.95,0.28),"head":(0,1.0,0.05),
    "clavicle_l":(0.97,-0.05,0.22),"upperarm_l":(0.32,0.28,0.90),
    "lowerarm_l":(0.20,0.72,0.66),"hand_l":(0.15,0.88,0.45),
    "thigh_l":(0.08,-0.96,-0.26),"calf_l":(0.06,-0.98,-0.20),
    "foot_l":(0.02,-0.90,0.44),"ball_l":(0.0,-0.95,0.30),
    "thigh_r":(-0.08,-0.94,-0.34),"calf_r":(-0.06,-0.97,-0.24),
    "foot_r":(-0.02,-0.92,0.39),"ball_r":(0.0,-0.96,0.28)})),
 (0.32, 0.01, 0.01, mirror({
    "pelvis":(0,0.90,-0.44),"spine_01":(0,0.97,0.24),"spine_02":(0,0.95,0.31),
    "spine_03":(0,0.93,0.36),"neck_01":(0,0.95,0.31),"head":(0,0.99,0.12),
    "clavicle_l":(0.98,-0.12,0.10),"upperarm_l":(0.72,-0.18,0.67),
    "lowerarm_l":(0.45,-0.35,0.82),"hand_l":(0.35,-0.45,0.82),
    "thigh_l":(0.12,-0.62,0.77),"calf_l":(0.08,-0.92,-0.38),
    "foot_l":(0.02,-0.55,0.83),"ball_l":(0.0,-0.70,0.71),
    "thigh_r":(-0.10,-0.88,0.42),"calf_r":(-0.07,-0.90,-0.43),
    "foot_r":(-0.02,-0.70,0.71),"ball_r":(0.0,-0.82,0.57)})),
 (0.58, 0.0, 0.01, mirror({
    "pelvis":(0,0.88,-0.48),"spine_01":(0,0.96,0.28),"spine_02":(0,0.94,0.34),
    "spine_03":(0,0.92,0.39),"neck_01":(0,0.94,0.34),"head":(0,0.99,0.14),
    "clavicle_l":(0.98,-0.20,0.02),"upperarm_l":(0.82,-0.52,0.24),
    "lowerarm_l":(0.62,-0.68,0.39),"hand_l":(0.50,-0.78,0.38),
    "thigh_l":(0.14,-0.42,0.90),"calf_l":(0.08,-0.86,-0.50),
    "foot_l":(0.02,-0.45,0.89),"ball_l":(0.0,-0.60,0.80),
    "thigh_r":(-0.12,-0.66,0.74),"calf_r":(-0.08,-0.88,-0.47),
    "foot_r":(-0.02,-0.55,0.83),"ball_r":(0.0,-0.70,0.71)})),
 (0.85, -0.01, 0.02, mirror({
    "pelvis":(0,0.90,-0.44),"spine_01":(0,0.96,0.28),"spine_02":(0,0.94,0.34),
    "spine_03":(0,0.92,0.39),"neck_01":(0,0.94,0.34),"head":(0,0.99,0.14),
    "clavicle_l":(0.98,-0.16,0.08),"upperarm_l":(0.52,-0.72,0.45),
    "lowerarm_l":(0.38,-0.68,0.62),"hand_l":(0.32,-0.72,0.61),
    "thigh_l":(0.10,-0.88,0.46),"calf_l":(0.07,-0.97,-0.18),
    "foot_l":(0.02,-0.38,0.92),"ball_l":(0.0,-0.45,0.89),
    "thigh_r":(-0.10,-0.92,0.36),"calf_r":(-0.07,-0.98,-0.12),
    "foot_r":(-0.02,-0.40,0.92),"ball_r":(0.0,-0.48,0.88)})),
 (1.15, -0.02, 0.03, mirror({
    "pelvis":(0,0.91,-0.41),"spine_01":(0,0.95,0.31),"spine_02":(0,0.93,0.36),
    "spine_03":(0,0.91,0.41),"neck_01":(0,0.94,0.34),"head":(0,0.99,0.14),
    "clavicle_l":(0.98,-0.14,0.12),"upperarm_l":(0.42,-0.68,0.58),
    "lowerarm_l":(0.30,-0.58,0.74),"hand_l":(0.26,-0.64,0.72),
    "thigh_l":(0.09,-0.95,0.30),"calf_l":(0.07,-0.99,-0.06),
    "foot_l":(0.02,-0.42,0.91),"ball_l":(0.0,-0.55,0.83),
    "thigh_r":(-0.09,-0.97,0.20),"calf_r":(-0.07,-0.99,-0.02),
    "foot_r":(-0.02,-0.45,0.89),"ball_r":(0.0,-0.58,0.81)})),
 (1.28, -0.20, -0.04, mirror({
    "pelvis":(0,0.80,-0.60),"spine_01":(0,0.88,0.47),"spine_02":(0,0.82,0.57),
    "spine_03":(0,0.76,0.65),"neck_01":(0,0.91,0.41),"head":(0,0.98,0.20),
    "clavicle_l":(0.95,-0.30,0.10),"upperarm_l":(0.44,-0.60,-0.67),
    "lowerarm_l":(0.30,-0.90,-0.32),"hand_l":(0.25,-0.94,-0.23),
    "thigh_l":(0.11,-0.66,0.75),"calf_l":(0.07,-0.88,-0.47),
    "foot_l":(0.02,-0.28,0.96),"ball_l":(0.0,-0.35,0.94),
    "thigh_r":(-0.11,-0.72,0.69),"calf_r":(-0.07,-0.92,-0.39),
    "foot_r":(-0.02,-0.30,0.95),"ball_r":(0.0,-0.38,0.92)})),
 (1.42, 0.0, 0.0, None),  # exact Aim pose
]
TIMES=[k[0] for k in KEYS]
assert TIMES==sorted(TIMES) and TIMES[0]==0.0

pelvis_idx=name2idx["pelvis"]
base_pelvis_t=tuple(pose[pelvis_idx]["translation"])
# Pelvis parent (Root) is rotated -90deg about X: pelvis local +Z is
# world up, local +Y is world backward. Verified by FK asserts below.
def pelvis_translation(up,fwd):
    return (base_pelvis_t[0], base_pelvis_t[1]-fwd, base_pelvis_t[2]+up)

def solve_key(dirs):
    """Local quats for BONES achieving the desired world segment dirs."""
    local_q={}; world_q={}
    def world_of(i):
        if i in world_q: return world_q[i]
        n=gltf["nodes"][i]
        q=pose.get(i,{}).get("rotation",n.get("rotation",[0,0,0,1]))
        return qmul(world_of(parent[i]),tuple(q)) if i in parent else tuple(q)
    for bone in BONES:
        i=name2idx[bone]
        old_world=world_of(i)
        cur_dir=qrot(old_world,(0,1,0))
        new_world=qmul(align_q(cur_dir,dirs[bone]),old_world)
        world_q[i]=new_world
        local_q[bone]=qmul(qinv(world_of(parent[i])),new_world)
    return local_q

key_local=[]   # per key: {bone: local quat}
for t,up,fwd,dirs in KEYS:
    if dirs is None:
        key_local.append({b:tuple(pose[name2idx[b]]["rotation"]) for b in BONES})
    else:
        assert set(dirs)==set(BONES), (t,set(BONES)-set(dirs),set(dirs)-set(BONES))
        key_local.append(solve_key(dirs))
# Quaternion sign continuity so LINEAR interpolation takes the short arc.
for bone in BONES:
    for k in range(1,len(KEYS)):
        prev,cur=key_local[k-1][bone],key_local[k][bone]
        if sum(prev[i]*cur[i] for i in range(4))<0:
            key_local[k][bone]=tuple(-x for x in cur)

def fk(local_q,pelvis_t):
    world={}
    def calc(i):
        if i in world: return world[i]
        n=gltf["nodes"][i]; name=n.get("name")
        t=pelvis_t if i==pelvis_idx else pose.get(i,{}).get("translation",n.get("translation",[0,0,0]))
        q=local_q.get(name,pose.get(i,{}).get("rotation",n.get("rotation",[0,0,0,1])))
        if i in parent:
            pp,pq=calc(parent[i]); pos=tuple(pp[k]+qrot(pq,t)[k] for k in range(3)); rot=qmul(pq,tuple(q))
        else: pos,rot=tuple(t),tuple(q)
        world[i]=(pos,rot); return world[i]
    return {gltf["nodes"][i].get("name"):calc(i) for i in range(len(gltf["nodes"]))}

def bend_deg(world,a,b):
    da=qrot(world[a][1],(0,1,0)); db=qrot(world[b][1],(0,1,0))
    return math.degrees(math.acos(max(-1.0,min(1.0,sum(da[i]*db[i] for i in range(3))))))

base_world=fk({},base_pelvis_t)
base_pelvis_y=base_world["pelvis"][0][1]
for (t,up,fwd,dirs),local_q in zip(KEYS,key_local):
    world=fk(local_q,pelvis_translation(up,fwd))
    P=lambda n:[round(x,3) for x in world[n][0]]
    knee_l,knee_r=bend_deg(world,"thigh_l","calf_l"),bend_deg(world,"thigh_r","calf_r")
    elbow_l=bend_deg(world,"upperarm_l","lowerarm_l")
    print(f"JUMPFK t={t:.2f} pelvis={P('pelvis')} head={P('head')} "
          f"hand_l={P('hand_l')} hand_r={P('hand_r')} "
          f"knee_l={P('calf_l')} foot_l={P('foot_l')} foot_r={P('foot_r')} "
          f"kneeBend=({knee_l:.0f},{knee_r:.0f}) elbowBendL={elbow_l:.0f}")
    # Sanity: upright, feet below pelvis, pelvis height follows offset.
    assert world["head"][0][1] > world["pelvis"][0][1] + 0.4
    assert world["foot_l"][0][1] < world["pelvis"][0][1] - 0.3
    assert world["foot_r"][0][1] < world["pelvis"][0][1] - 0.3
    assert abs(world["pelvis"][0][1]-(base_pelvis_y+up))<0.01, (t,world["pelvis"][0])
    assert abs(world["pelvis"][0][2]-(base_world["pelvis"][0][2]+fwd))<0.01
    if dirs:
        for bone in BONES:
            got=qrot(world[bone][1],(0,1,0)); want=norm(dirs[bone])
            assert sum(got[i]*want[i] for i in range(3))>0.999,(t,bone,got,want)
# Phase-specific pose checks (the defects this clip must not have).
w=[fk(lq,pelvis_translation(up,fwd)) for (_,up,fwd,_),lq in zip(KEYS,key_local)]
assert bend_deg(w[0],"thigh_l","calf_l")>55 and w[0]["hand_l"][0][2]<0, "crouch: knees bent, arms back"
assert bend_deg(w[1],"thigh_l","calf_l")<25 and w[1]["hand_l"][0][1]>1.75, "extension: legs straight, arms up"
assert bend_deg(w[3],"thigh_l","calf_l")>80, "apex: tucked"
assert abs(w[3]["hand_l"][0][0])>0.55 and qrot(w[3]["upperarm_l"][1],(0,1,0))[1]<-0.3, "apex arms out-down, not T"
assert w[5]["foot_l"][0][1]<0.25 and bend_deg(w[5],"thigh_l","calf_l")<30, "touchdown reach"
assert bend_deg(w[6],"thigh_l","calf_l")>55 and w[6]["pelvis"][0][1]<base_pelvis_y-0.15, "landing absorption"
for bone in ("pelvis","head","hand_l","hand_r","foot_l","foot_r"):
    for i in range(3):
        assert abs(w[7][bone][0][i]-base_world[bone][0][i])<1e-4,(bone,w[7][bone][0],base_world[bone][0])

def append_accessor(values, typ):
    while len(bin_data)%4: bin_data.append(0)
    offset=len(bin_data)
    for v in values: bin_data.extend(struct.pack("<"+"f"*len(v),*v))
    gltf["bufferViews"].append({"buffer":0,"byteOffset":offset,"byteLength":len(bin_data)-offset})
    gltf["accessors"].append({"bufferView":len(gltf["bufferViews"])-1,"componentType":5126,
        "count":len(values),"type":typ,
        **({"min":[min(v[0] for v in values)],"max":[max(v[0] for v in values)]} if typ=="SCALAR" else {})})
    return len(gltf["accessors"])-1

time_acc=append_accessor([(t,) for t in TIMES],"SCALAR")
single_time_acc=append_accessor([(0.0,)],"SCALAR")
gltf["animations"]=[a for a in gltf["animations"] if a["name"]!="Jump"]
anim=copy.deepcopy(aim); anim["name"]="Jump"
for ch in anim["channels"]:
    node=ch["target"]["node"]; bone=gltf["nodes"][node].get("name")
    sampler=anim["samplers"][ch["sampler"]]
    sampler["interpolation"]="LINEAR"
    if ch["target"]["path"]=="rotation" and bone in BONES:
        sampler["input"]=time_acc
        sampler["output"]=append_accessor([key_local[k][bone] for k in range(len(KEYS))],"VEC4")
    elif ch["target"]["path"]=="translation" and bone=="pelvis":
        sampler["input"]=time_acc
        sampler["output"]=append_accessor(
            [pelvis_translation(up,fwd) for (_,up,fwd,_) in KEYS],"VEC3")
    else:
        # Constant Aim mid-frame value: keeps grip fingers posed and
        # pins the clip length to the keyed 1.42s timeline.
        typ={"translation":"VEC3","rotation":"VEC4","scale":"VEC3"}[ch["target"]["path"]]
        sampler["input"]=single_time_acc
        sampler["output"]=append_accessor([tuple(pose[node][ch["target"]["path"]])],typ)
gltf["animations"].append(anim)
gltf["buffers"][0]["byteLength"]=len(bin_data)
json_bytes=json.dumps(gltf,separators=(",",":")).encode()
json_bytes+=b" "*((4-len(json_bytes)%4)%4)
bin_chunk=struct.pack("<I",len(bin_data))+b"BIN\x00"+bytes(bin_data)
out=b"glTF"+struct.pack("<II",2,12+8+len(json_bytes)+len(bin_chunk)+len(tail))
out+=struct.pack("<I",len(json_bytes))+b"JSON"+json_bytes+bin_chunk+tail
open(path,"wb").write(out)
print("WROTE",path,len(out),[a["name"] for a in gltf["animations"]])
