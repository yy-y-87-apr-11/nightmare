import trimesh, numpy as np, os
from trimesh.visual import TextureVisuals
from trimesh.visual.material import PBRMaterial
from PIL import Image
base=os.path.expanduser('~/workspace/projects/nightmare/ThirdParty/CC0')
def tex(p): return Image.open(os.path.join(base,p))
mats={
 'brick':PBRMaterial(name='brick',baseColorFactor=[1.6,1.6,1.6,1],baseColorTexture=tex('Bricks059/Bricks059_1K-JPG_Color.jpg')),
 'conc':PBRMaterial(name='conc',baseColorTexture=tex('Concrete034/Concrete034_1K-JPG_Color.jpg')),
 'metal':PBRMaterial(name='metal',baseColorTexture=tex('MetalPlates013/MetalPlates013_1K-JPG_Color.jpg')),
 'paint':PBRMaterial(name='paint',baseColorTexture=tex('PaintedMetal004/PaintedMetal004_1K-JPG_Color.jpg')),
 'asphalt':PBRMaterial(name='asphalt',baseColorFactor=[2.2,2.2,2.2,1],baseColorTexture=tex('Asphalt025C/Asphalt025C_1K-JPG_Color.jpg')),
 'red':PBRMaterial(name='red',baseColorFactor=[0.55,0.08,0.05,1],roughnessFactor=.55,metallicFactor=.25),
 'cream':PBRMaterial(name='cream',baseColorFactor=[0.82,0.76,0.62,1],roughnessFactor=.7),
 'teal':PBRMaterial(name='teal',baseColorFactor=[0.03,0.32,0.30,1],roughnessFactor=.6,metallicFactor=.2),
 'glass':PBRMaterial(name='glass',baseColorFactor=[0.05,0.12,0.16,0.92],roughnessFactor=.15,metallicFactor=.4),
 'dark':PBRMaterial(name='dark',baseColorFactor=[0.08,0.07,0.06,1],roughnessFactor=.85),
 'rust':PBRMaterial(name='rust',baseColorFactor=[0.42,0.20,0.10,1],roughnessFactor=.9,metallicFactor=.3),
 'white':PBRMaterial(name='white',baseColorFactor=[0.9,0.88,0.8,1],roughnessFactor=.65),
}
scene=trimesh.Scene(); n=[0]
def box(name,ext,loc,mat,uv=1.0,rot=None):
    m=trimesh.creation.box(extents=ext)
    v=np.asarray(m.vertices); uvv=np.stack([v[:,0]+v[:,1],v[:,2]+v[:,1]],axis=1)*0.25*uv
    m.visual=TextureVisuals(uv=uvv,material=mats[mat])
    if rot: m.apply_transform(trimesh.transformations.rotation_matrix(np.radians(rot[0]),rot[1]))
    m.apply_translation(loc); scene.add_geometry(m,node_name=f"{name}_{n[0]}"); n[0]+=1
def cyl(name,r,h,loc,mat,sections=24):
    m=trimesh.creation.cylinder(radius=r,height=h,sections=sections)
    v=np.asarray(m.vertices); m.visual=TextureVisuals(uv=np.stack([v[:,0],v[:,2]],axis=1),material=mats[mat])
    m.apply_translation(loc); scene.add_geometry(m,node_name=f"{name}_{n[0]}"); n[0]+=1
# store: x width 16, y depth 7 at y=4, h4
box('store',[16,7,4],[0,4,2],'brick',3)
box('parapet',[16.6,7.6,.5],[0,4,4.25],'conc',4)
box('roof',[16.2,7.2,.25],[0,4,4.05],'metal',4)
box('stripe',[16.1,.15,.7],[0,.45,3.55],'red')
for x in [-6,-3.6,3.6,6]:
    box('window',[2,.12,2.2],[x,.42,1.7],'glass')
    box('winframe',[2.2,.08,.15],[x,.38,2.85],'teal'); box('winframe',[2.2,.08,.15],[x,.38,.55],'teal')
box('door',[1.6,.14,2.8],[0,.42,1.4],'teal'); box('doorwin',[1.1,.16,1.2],[0,.4,1.9],'glass')
box('awning',[10,1.6,.15],[0,-.3,3.15],'red',rot=(-12,[1,0,0]))
# canopy y=-4
box('canopy',[20,10,.45],[0,-4,5.6],'white',3)
box('canopyband',[20.2,.25,.75],[0,-9.1,5.35],'red')
box('canopyband',[20.2,.25,.75],[0,1.1,5.35],'red')
box('canopyband',[.25,10.2,.75],[-10.1,-4,5.35],'red')
box('canopyband',[.25,10.2,.75],[10.1,-4,5.35],'red')
box('canopyunder',[19.6,9.6,.12],[0,-4,5.05],'cream')
for x in [-8.5,8.5]:
 for y in [-7.5,-.5]:
    cyl('column',.28,5.1,[x,y,2.55],'rust'); box('colbase',[.9,.9,.5],[x,y,.25],'conc')
for x in [-4.5,4.5]:
    box('island',[3.4,1.4,.25],[x,-4,.12],'conc',2)
    for dx in [-.8,.8]:
        box('pump',[.75,.55,1.45],[x+dx,-4,.95],'cream')
        box('pumphead',[.8,.6,.45],[x+dx,-4,1.85],'red')
        box('pumpscreen',[.5,.05,.45],[x+dx,-4.31,1.35],'glass')
        cyl('hose',.05,.9,[x+dx+.45,-4,.9],'dark',12)
# sign
cyl('signpole',.22,8,[-11,-4,4],'rust')
box('sign',[4.6,.35,2.6],[-11,-4,8.2],'teal')
box('signtrim',[4.8,.3,.25],[-11,-4,9.6],'red'); box('signtrim',[4.8,.3,.25],[-11,-4,6.8],'red')
# lot + road
box('lot',[30,22,.18],[0,-1,-.09],'conc',8)
box('road',[60,7,.1],[0,-15.5,-.05],'asphalt',16)
for x in range(-25,26,5): box('roadline',[2.2,.18,.03],[x,-15.5,.02],'white')
out=os.path.expanduser('~/workspace/projects/nightmare/ThirdParty/CC0/models/bayou_station/bayou_station.gltf')
os.makedirs(os.path.dirname(out),exist_ok=True)
meshes=[]
for m in scene.dump(concatenate=False):
    v=np.asarray(m.vertices); m.vertices=np.stack([v[:,0],v[:,2],-v[:,1]],axis=1); meshes.append(m)
scene=trimesh.Scene(meshes)
scene.export(out)
print(out, os.path.getsize(out))
