import cadquery as cq, math
from model import *
def place(p,m): # m: 3x4 rows
    return cq.Workplane(obj=cq.Compound.makeCompound(p.solids().vals()).transformGeometry(cq.Matrix(m)))
def step(p): return cq.importers.importStep(p)
def parts():
    P={}
    sh=step('maker-models/ASX00039-step.step')
    sh=cq.Workplane(obj=cq.Compound.makeCompound([s for s in sh.solids().vals() if s.BoundingBox().zmin>-4.9]))   # glass is modelled separately (measured position)
    P['shield']=place(sh,[[1,0,0,SX],[0,-1,0,Y0+80],[0,0,-1,-PCBB]])
    P['glass']=box(*GL,0.3,PCBF-.1)
    P['giga']=place(step('maker-models/GIGA_R1_WIFI.step'),[[1,0,0,SX+.2],[0,-1,0,Y0+64.1],[0,0,-1,-12.77]])
    g=lambda x0,x1,y0,y1,d0,d1: box(SX+.2+x0,SX+.2+x1,Y0+64.1-y1,Y0+64.1-y0,d0,d1)
    P['giga headers']=g(17.5,88.9,49.5,52.1,12.8,21.27).union(g(24.5,93.7,1.25,3.85,12.8,21.27)).union(g(92.6,97.9,4.9,52.1,12.8,21.27))
    P['header plugs+wires']=g(17.5,88.9,49.3,52.3,21.3,27.3).union(g(24.5,93.7,1.05,4.05,21.3,27.3))
    kx=lambda a,b,c,d,e,f: box(KX+a,KX+b,KY+c,KY+d,KD+e,KD+f)
    kb=kx(0,128,0,52,.01,9.8).edges('|Z').fillet(4).union(kx(0,128,36,52,.01,12)).union(kx(8,34,1,6,9.7,11.6)).union(kx(94,120,1,6,9.7,11.6))
    P['keyboard']=kb.union(kx(0,1.75,45,59.4,3.1,9.5)).union(kx(126.25,128,45,59.4,3.1,9.5))
    keys=None
    for r in range(5):
        for c in range(14):
            b=kx(5.3+c*8.47,5.3+c*8.47+6.4,3.6+2.0+r*9.0-0.2,3.6+2.0+r*9.0+4.4,-1.2,.05); keys=b if keys is None else keys.add(b)
    P['keys']=cq.Workplane(obj=cq.Compound.makeCompound(keys.solids().vals())) if keys else None
    P['keyboard plug']=kx(19.75,32.5,52.1,66.1,5.68,10.97)
    P['battery 105573']=box(7,80,2.6,57.6,17.2,27.4)
    P['battery 955465']=box(7,72,3.0,57.0,17.9,27.4)
    P['battery 905580']=box(3.4,83.4,2.6,57.6,18.2,27.4)
    P['powerboost']=place(step('maker-models/2465.step'),[[-1,0,0,129.8],[0,-1,0,PBY],[0,0,1,-SDd]])
    P['microsd']=place(step('maker-models/4682.step'),[[0,1,0,106.94],[-1,0,0,SDY],[0,0,1,-SDd]])
    P['amplifier']=place(step('maker-models/2130.step'),[[0,1,0,110.4],[-1,0,0,137.6],[0,0,1,-SDd]])
    P['speaker']=cyl(*SPK,10,FRONT+.02,FRONT+5.8)
    P['switch']=box(W-.6,W-.02,SW[0]-11.65,SW[0]+11.65,SW[1]-3.75,SW[1]+3.75).union(box(W-8.1,W-.5,SW[0]-7.4,SW[0]+7.4,SW[1]-3.75,SW[1]+3.75)).union(box(W-12.5,W-8,SW[0]-5.5,SW[0]+5.5,SW[1]-2.6,SW[1]+2.6)).union(box(W-.5,W+5,SW[0]-5,SW[0]+5,SW[1]-2.3,SW[1]+2.3))
    P['coin holder (max bay)']=box(88.0,123.8,32.0,59.2,19.5,27.4)
    P['battery plug']=box(129.8-14.4,129.8-6.9,PBY-22.86-6.5,PBY-22.9,18.0,22.4)
    for i,(x,y) in enumerate(HOLES):
        P[f'screw{i+1}']=cyl(x,y,1.25,3.3,22.0).union(cone(x,y,1.25,2.4,21.95,23.3))
        P[f'nut{i+1}']=hexa(x,y,5.0,3.6,5.6).cut(cyl(x,y,1.25,0,9))
    return P
