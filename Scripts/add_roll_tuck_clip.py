"""Add RollTuck clip to survivor_suited.glb (in place, idempotent).

Tucked-ball roll pose (knees to chest, shins folded back, arms hugging
shins, chin tucked, rounded back) instead of straight-limb somersault.
Copies the Idle clip (2.5s) and replaces rotation channels of the
spine/neck/head/arm/leg bones with keys: Idle -> tuck (hold) -> Idle,
timed proportionally so C++ plays it at 2.5/0.65 rate over the 0.65s
roll: tuck in by ~0.12s, hold, untuck by the end.

Segment directions are glTF world dirs (x=left, y=up, z=forward),
solved parent-first by aligning each bone's +Y segment axis.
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
    if s<1e-8: return (0,0,0,1)
    axis=tuple(x/s for x in axis); half=math.atan2(s,c)/2
    return (axis[0]*math.sin(half),axis[1]*math.sin(half),axis[2]*math.sin(half),math.cos(half))
def acc_values(idx):
    a=gltf["accessors"][idx]; v=gltf["bufferViews"][a["bufferView"]]
    o=v.get("byteOffset",0)+a.get("byteOffset",0)
    n={"SCALAR":1,"VEC3":3,"VEC4":4}[a["type"]]
    return [struct.unpack_from("<"+"f"*n,bin_data,o+i*4*n) for i in range(a["count"])]

idle = next(a for a in gltf["animations"] if a["name"]=="Idle")
pose={}
for ch in idle["channels"]:
    vals=acc_values(idle["samplers"][ch["sampler"]]["output"])
    pose.setdefault(ch["target"]["node"],{})[ch["target"]["path"]]=vals[len(vals)//2]

# Desired world segment directions, parent-first order.
DIRS = [
    ("spine_01", (0.0, 0.72, 0.69)),
    ("spine_02", (0.0, 0.42, 0.91)),
    ("spine_03", (0.0, 0.08, 1.00)),
    ("neck_01",  (0.0,-0.28, 0.96)),
    ("head",     (0.0,-0.68, 0.73)),
    ("clavicle_l",( 0.82,-0.18, 0.54)),
    ("upperarm_l",( 0.36,-0.90, 0.05)),
    ("lowerarm_l",(-0.20, 0.10,-0.97)),
    ("hand_l",    (-0.15,-0.55,-0.82)),
    ("clavicle_r",(-0.82,-0.18, 0.54)),
    ("upperarm_r",(-0.36,-0.90, 0.05)),
    ("lowerarm_r",( 0.20, 0.10,-0.97)),
    ("hand_r",    ( 0.15,-0.55,-0.82)),
    ("thigh_l",   ( 0.16, 0.58, 0.80)),
    ("calf_l",    ( 0.04,-0.94,-0.34)),
    ("foot_l",    ( 0.00,-0.30,-0.95)),
    ("thigh_r",   (-0.16, 0.58, 0.80)),
    ("calf_r",    (-0.04,-0.94,-0.34)),
    ("foot_r",    ( 0.00,-0.30,-0.95)),
]
local_q = {}   # bone -> tuck local quaternion
world_q = {}   # node idx -> tuck world quaternion (modified bones)
def world_of(i):
    if i in world_q: return world_q[i]
    n=gltf["nodes"][i]
    q=pose.get(i,{}).get("rotation",n.get("rotation",[0,0,0,1]))
    if i in parent:
        return qmul(world_of(parent[i]), tuple(q))
    return tuple(q)
for bone, desired in DIRS:
    i=name2idx[bone]
    old_world=world_of(i)
    cur_dir=qrot(old_world,(0,1,0))
    new_world=qmul(align_q(cur_dir,desired),old_world)
    world_q[i]=new_world
    local_q[bone]=qmul(qinv(world_of(parent[i])),new_world)

# FK verify with tuck pose applied.
def fk():
    world={}
    def calc(i):
        if i in world: return world[i]
        n=gltf["nodes"][i]
        t=pose.get(i,{}).get("translation",n.get("translation",[0,0,0]))
        name=n.get("name")
        q=local_q.get(name, pose.get(i,{}).get("rotation",n.get("rotation",[0,0,0,1])))
        if i in parent:
            pp,pq=calc(parent[i]); pos=tuple(pp[k]+qrot(pq,t)[k] for k in range(3)); rot=qmul(pq,tuple(q))
        else: pos,rot=tuple(t),tuple(q)
        world[i]=(pos,rot); return world[i]
    for name in ("pelvis","spine_03","neck_01","head","upperarm_l","lowerarm_l","hand_l",
                 "thigh_l","calf_l","foot_l","ball_l","hand_r","calf_r"):
        print("TUCKFK",name,[round(x,3) for x in calc(name2idx[name])[0]])
fk()

def append_accessor(values, typ):
    while len(bin_data)%4: bin_data.append(0)
    offset=len(bin_data)
    for v in values: bin_data.extend(struct.pack("<"+"f"*len(v),*v))
    gltf["bufferViews"].append({"buffer":0,"byteOffset":offset,"byteLength":len(bin_data)-offset})
    gltf["accessors"].append({"bufferView":len(gltf["bufferViews"])-1,"componentType":5126,
        "count":len(values),"type":typ,
        **({"min":[min(v[0] for v in values)],"max":[max(v[0] for v in values)]} if typ=="SCALAR" else {})})
    return len(gltf["accessors"])-1

# Clip time is Idle's 2.5s; C++ rate 2.5/0.65 maps keys to roll time:
# tuck by 0.12s (0.46), hold to 0.48s (1.85), untucked at 0.65s (2.5).
TIMES=[(0.0,),(0.46,),(1.85,),(2.5,)]
time_acc=append_accessor(TIMES,"SCALAR")
gltf["animations"]=[a for a in gltf["animations"] if a["name"]!="RollTuck"]
anim=copy.deepcopy(idle); anim["name"]="RollTuck"
for ch in anim["channels"]:
    bone=gltf["nodes"][ch["target"]["node"]].get("name")
    if ch["target"]["path"]=="rotation" and bone in local_q:
        idle_q=tuple(pose[ch["target"]["node"]]["rotation"])
        sampler=anim["samplers"][ch["sampler"]]
        sampler["input"]=time_acc
        sampler["output"]=append_accessor([idle_q,local_q[bone],local_q[bone],idle_q],"VEC4")
        sampler["interpolation"]="LINEAR"
gltf["animations"].append(anim)
gltf["buffers"][0]["byteLength"]=len(bin_data)
json_bytes=json.dumps(gltf,separators=(",",":")).encode()
json_bytes+=b" "*((4-len(json_bytes)%4)%4)
bin_chunk=struct.pack("<I",len(bin_data))+b"BIN\x00"+bytes(bin_data)
out=b"glTF"+struct.pack("<II",2,12+8+len(json_bytes)+len(bin_chunk)+len(tail))
out+=struct.pack("<I",len(json_bytes))+b"JSON"+json_bytes+bin_chunk+tail
open(path,"wb").write(out)
print("WROTE",path,len(out),[a["name"] for a in gltf["animations"]])
