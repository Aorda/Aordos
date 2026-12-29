import trimesh,numpy as np,manifold3d as m3
from parts import parts
import cadquery as cq
def man(t): return m3.Manifold(m3.Mesh(np.asarray(t.vertices,np.float32),np.asarray(t.faces,np.uint32)))
def tm(shape,tol=.1):
    v,f=shape.tessellate(tol,.4); t=trimesh.Trimesh([(a.x,a.y,a.z) for a in v],f); t.merge_vertices(); return t
F=man(trimesh.load('front.stl')); L=man(trimesh.load('lid.stl')); print('front/lid volumes',round(F.volume()/1000,1),round(L.volume()/1000,1),F.status(),L.status())
def safe(s):
    try:
        m=man(tm(s)); return m
    except Exception:
        b=s.BoundingBox(); global nb; nb+=1
        return man(trimesh.creation.box(bounds=[[b.xmin,b.ymin,b.zmin],[b.xmax,b.ymax,b.zmax]]))
nb=0
P=parts(); skip=('powerboost','microsd','amplifier','battery','coin','screw','keys','header plugs')
obs=[]
for k,p in P.items():
    if any(k.startswith(x) for x in skip): continue
    for s in p.solids().vals():
        if s.Volume()>1:
            m=safe(s)
            if m is not None and m.volume()>.5: obs.append((k,m))
lidparts=[('lid',L)]
for k in ('powerboost','microsd','amplifier','battery 905580','coin holder (max bay)'):
    for s in P[k].solids().vals():
        if s.Volume()>5: lidparts.append((k,safe(s)))
py,pz=0.0,-24.75
def move(m,th,dy,dz): return m.translate([0,-py,-pz]).rotate([-th,0,0]).translate([0,py+dy,pz+dz])
def hit(th,dy,dz,full=False):
    tot=0; w={}
    for n,m in lidparts:
        q=move(m,th,dy,dz)
        for k,o in [('front',F)]+obs:
            v=(q^o).volume()
            if v>.02: tot+=v; w[(n,k)]=round(v,2)
            if not full and tot>3: return tot,w
    return tot,w
print('box stand-ins',nb,'obstacles',len(obs))
print('closed',hit(0,0,0,True))
for th in (0.5,1,2,3,4,6,8,10,12,15,20):
    best=None
    for dy in (0,.2,.4,.6,.8,1.0,1.3):
        for dz in (0,-.2,-.4,-.6,-.8):
            h=hit(th,dy,dz)
            if best is None or h[0]<best[0]: best=(h[0],dy,dz,h[1])
            if h[0]<.02: break
        if best[0]<.02: break
    print('swing %4.1f deg'%th,'overlap %.2f mm3'%best[0],'shift',best[1:3],best[3])
