"""Add Aim / AimWalk clips to survivor_suited.glb (in place).

Aim = Idle legs/torso + two-handed rifle aim arms (IK-solved constant
arm rotations). AimWalk = Walk legs + same aim arms, so locomotion
keeps skeletal limb motion while the rifle stays shouldered (L4D2 hip
aim). Idempotent: existing Aim/AimWalk clips are replaced.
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
    u=q[:3]; dot=sum(u[i]*v[i] for i in range(3))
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
world={}
def calc(i):
    if i in world: return world[i]
    n=gltf["nodes"][i]
    t=pose.get(i,{}).get("translation",n.get("translation",[0,0,0]))
    q=pose.get(i,{}).get("rotation",n.get("rotation",[0,0,0,1]))
    if i in parent:
        pp,pq=calc(parent[i]); pos=tuple(pp[k]+qrot(pq,t)[k] for k in range(3)); rot=qmul(pq,q)
    else: pos,rot=tuple(t),tuple(q)
    world[i]=(pos,rot); return world[i]

# glTF: x = character left, y = up, z = forward. Right grip at chest,
# left support hand forward under the forestock.
targets={
 "upperarm_r":((-0.201,1.558,0.039),(-0.31,1.31,0.02)),
 "lowerarm_r":((-0.31,1.31,0.02),(-0.17,1.43,0.24)),
 "upperarm_l":((0.201,1.558,0.039),(0.18,1.33,0.20)),
 "lowerarm_l":((0.18,1.33,0.20),(0.08,1.36,0.46)),
}
local_q={}
world_q={}
for bone,(a,b) in targets.items():
    i=name2idx[bone]; _,old_world=calc(i)
    parent_world = world_q.get(gltf["nodes"][parent[i]].get("name"), calc(parent[i])[1])
    desired_dir=tuple(b[k]-a[k] for k in range(3))
    cur_dir=qrot(old_world,(0,1,0))
    new_world=qmul(align_q(cur_dir,desired_dir),old_world)
    world_q[bone]=new_world
    local_q[bone]=qmul(qinv(parent_world),new_world)
    print(bone,"seg_len",round(math.sqrt(sum(x*x for x in desired_dir)),3),"local_q",[round(x,4) for x in local_q[bone]])

def append_accessor(values, typ):
    while len(bin_data)%4: bin_data.append(0)
    offset=len(bin_data)
    for v in values: bin_data.extend(struct.pack("<"+"f"*len(v),*v))
    gltf["bufferViews"].append({"buffer":0,"byteOffset":offset,"byteLength":len(bin_data)-offset})
    gltf["accessors"].append({"bufferView":len(gltf["bufferViews"])-1,"componentType":5126,
        "count":len(values),"type":typ})
    return len(gltf["accessors"])-1

gltf["animations"]=[a for a in gltf["animations"] if a["name"] not in ("Aim","AimWalk")]
for src_name,new_name in (("Idle","Aim"),("Walk","AimWalk")):
    src=next(a for a in gltf["animations"] if a["name"]==src_name)
    anim=copy.deepcopy(src); anim["name"]=new_name
    for ch in anim["channels"]:
        bone=gltf["nodes"][ch["target"]["node"]].get("name")
        if ch["target"]["path"]=="rotation" and bone in local_q:
            sampler=anim["samplers"][ch["sampler"]]
            count=gltf["accessors"][sampler["input"]]["count"]
            sampler["output"]=append_accessor([local_q[bone]]*count,"VEC4")
    gltf["animations"].append(anim)
gltf["buffers"][0]["byteLength"]=len(bin_data)
json_bytes=json.dumps(gltf,separators=(",",":")).encode()
json_bytes+=b" "*((4-len(json_bytes)%4)%4)
bin_chunk=struct.pack("<I",len(bin_data))+b"BIN\x00"+bytes(bin_data)
out=b"glTF"+struct.pack("<II",2,12+8+len(json_bytes)+len(bin_chunk)+len(tail))
out+=struct.pack("<I",len(json_bytes))+b"JSON"+json_bytes+bin_chunk+tail
open(path,"wb").write(out)
print("WROTE",path,len(out),[a["name"] for a in gltf["animations"]])
