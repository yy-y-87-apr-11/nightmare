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
 'glass':PBRMaterial(name='glass',alphaMode='BLEND',baseColorFactor=[0.35,0.5,0.55,0.35],roughnessFactor=.15,metallicFactor=.4),
 'dark':PBRMaterial(name='dark',baseColorFactor=[0.08,0.07,0.06,1],roughnessFactor=.85),
 'rust':PBRMaterial(name='rust',baseColorFactor=[0.42,0.20,0.10,1],roughnessFactor=.9,metallicFactor=.3),
 'white':PBRMaterial(name='white',baseColorFactor=[0.9,0.88,0.8,1],roughnessFactor=.65),
 'shelfpaint':PBRMaterial(name='shelfpaint',baseColorFactor=[0.75,0.72,0.65,1],baseColorTexture=tex('PaintedMetal004/PaintedMetal004_1K-JPG_Color.jpg')),
 'goodsred':PBRMaterial(name='goodsred',baseColorFactor=[1.4,0.35,0.25,1],baseColorTexture=tex('PaintedMetal004/PaintedMetal004_1K-JPG_Color.jpg')),
 'goodsteal':PBRMaterial(name='goodsteal',baseColorFactor=[0.25,1.1,1.0,1],baseColorTexture=tex('PaintedMetal004/PaintedMetal004_1K-JPG_Color.jpg')),
 'goodscream':PBRMaterial(name='goodscream',baseColorFactor=[1.5,1.35,1.0,1],baseColorTexture=tex('PaintedMetal004/PaintedMetal004_1K-JPG_Color.jpg')),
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
# hollow store: back/side walls, glass front, broken east window, open door
box('backlow',[12,.3,1.1],[0,8.85,.55],'brick',3); box('backglass',[12,.08,1.2],[0,8.85,1.7],'glass'); box('backtop',[12,.3,.7],[0,8.85,2.65],'brick',3)
box('westlow',[.3,10,1.1],[-5.85,4,.55],'brick',3); box('westglass',[.08,10,1.2],[-5.85,4,1.7],'glass'); box('westtop',[.3,10,.7],[-5.85,4,2.65],'brick',3)
box('eastlow',[.3,10,1.1],[5.85,4,.55],'brick',3); box('eastglass',[.08,10,1.2],[5.85,4,1.7],'glass'); box('easttop',[.3,10,.7],[5.85,4,2.65],'brick',3)
box('fronttop',[12,.3,.7],[0,-.85,2.65],'brick',3)
box('frontpillar',[.4,.3,2.3],[-5.8,-.85,1.15],'brick'); box('frontpillar',[.4,.3,2.3],[5.8,-.85,1.15],'brick')
box('frontpillar',[.3,.3,2.3],[-1.1,-.85,1.15],'teal'); box('frontpillar',[.3,.3,2.3],[1.1,-.85,1.15],'teal')
box('glasswest',[4.4,.08,2.3],[-3.45,-.85,1.15],'glass')
box('glasseasttop',[4.4,.08,.8],[3.45,-.85,1.9],'glass')
for sx,sz in [(1.6,1.2),(3.2,.9),(4.8,1.35)]:
    box('shard',[.7,.06,.5],[sx,-.85,sz],'glass',rot=(25,[0,0,1]))
box('dooropen',[.08,1.4,2.3],[-1.02,-.15,1.15],'teal'); box('doorwin',[.1,.9,1.0],[-1.02,-.15,1.6],'glass'); box('doorhandle',[.16,.08,.08],[-1.02,.42,1.05],'metal')
box('floor',[11.7,9.7,.1],[0,4,.05],'conc',4)
box('ceiling',[11.7,9.7,.1],[0,4,2.95],'white')
for x in [-3.5,0,3.5]:
    box('shelfunit',[2.6,.15,1.8],[x,5.85,.9],'shelfpaint',2)
    for zz in [.5,1.0,1.5]: box('goods',[2.4,.5,.35],[x,5.45,zz],['goodsred','goodsteal','goodscream'][int(zz*2)%3]); box('shelfboard',[2.6,.7,.06],[x,5.5,zz-.2],'metal')
box('counter',[3.2,1,1.05],[3.8,1.2,.52],'teal'); box('countertop',[3.4,1.15,.08],[3.8,1.2,1.08],'white')
box('fridge',[4.5,.8,2.1],[-3.2,8.2,1.05],'white'); box('fridgeglass',[4.2,.06,1.7],[-3.2,7.78,1.05],'glass')
box('cooler',[1.6,.8,1.9],[5,8.2,.95],'red')
for x in [-3,0,3]: box('ceillight',[1.8,.5,.06],[x,4,2.88],'white')
box('parapet',[12.6,10.6,.4],[0,4,3.2],'conc',4)
box('roof',[12.5,10.5,.15],[0,4,3.05],'metal',4)
box('stripe',[12.1,.15,.6],[0,-1.05,2.6],'red')

box('awning',[10,1.4,.15],[0,-1.7,2.85],'red',rot=(-12,[1,0,0]))
# canopy y=-4
box('canopy',[20,16,.2],[0,-2,4.5],'white',3)
box('canopyband',[20.2,.35,.45],[0,-9.8,4.65],'red')
box('canopyband',[20.2,.35,.45],[0,5.8,4.65],'red')
box('canopyband',[.35,16.2,.45],[-10,-2,4.65],'red')
box('canopyband',[.35,16.2,.45],[10,-2,4.65],'red')
box('canopyunder',[19.6,15.6,.1],[0,-2,4.38],'cream')
for x in [-9,9]:
 for y in [-9,5]:
    cyl('column',.22,4.5,[x,y,2.25],'rust'); box('colbase',[.8,.8,.4],[x,y,.2],'conc')
for x in [-3,2]:
    box('island',[3,1.5,.3],[x,-2,.15],'conc',2)
    for dx in [0]:
        box('pump',[.8,.6,1.8],[x+dx,-2,1.2],'cream')
        box('pumphead',[1,.7,.35],[x+dx,-2,2.2],'red')
        box('pumpscreen',[.5,.05,.5],[x+dx,-2.33,1.5],'glass')
        cyl('hose',.05,.9,[x+dx+.45,-2,1],'dark',12)
# sign
cyl('signpole',.22,6,[-9,-2,3],'rust')
box('sign',[4,.3,2],[-9,-2,6.5],'teal')
box('signtrim',[4.2,.3,.2],[-9,-2,7.55],'red'); box('signtrim',[4.2,.3,.2],[-9,-2,5.45],'red')
# lot + road
box('lot',[36,32,.5],[0,-1,-.25],'conc',8)
box('road',[60,7,.1],[0,-20.5,-.05],'asphalt',16)
for x in range(-25,26,5): box('roadline',[2.2,.18,.03],[x,-20.5,.02],'white')
out=os.path.expanduser('~/workspace/projects/nightmare/ThirdParty/CC0/models/bayou_station/bayou_station.gltf')
os.makedirs(os.path.dirname(out),exist_ok=True)
meshes=[]
for m in scene.dump(concatenate=False):
    v=np.asarray(m.vertices); m.vertices=np.stack([-v[:,0],v[:,2],v[:,1]],axis=1); meshes.append(m)
scene=trimesh.Scene(meshes)
scene.export(out)
print(out, os.path.getsize(out))
