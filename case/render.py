import pyvista as pv,numpy as np,trimesh,cadquery as cq
from parts import parts
from model import *
pv.global_theme.background='white'
def pm(shape,tol=.06):
    v,f=shape.tessellate(tol,.25); f=np.array(f)
    return pv.PolyData(np.array([(a.x,a.y,a.z) for a in v]),np.hstack([np.full((len(f),1),3),f]))
F=pv.read('front.stl'); L=pv.read('lid.stl'); P=parts()
col={'shield':'#1d3f6e','glass':'#0b0d10','giga':'#2f6f9f','giga headers':'#e8e4d8','keyboard':'#dfe1e4','keys':'#2b2e33','keyboard plug':'#c0392b','battery 105573':'#c9ced6','battery plug':'#f2f2f2','powerboost':'#2b59c3','microsd':'#2b59c3','amplifier':'#2b59c3','speaker':'#444444','switch':'#202020','coin holder (max bay)':'#333333'}
M={k:pm(cq.Compound.makeCompound(P[k].solids().vals())) for k in col}
back=('battery 105573','battery plug','powerboost','microsd','amplifier','coin holder (max bay)')
def add(pl,ex=0,shell=True,only=None,op=1):
    for k,m in M.items():
        if only and k not in only: continue
        q=m.copy()
        if ex: q.translate((0,0,{'keyboard':-1,'keys':-1,'keyboard plug':-1,'glass':-1,'shield':-1,'giga':-1,'giga headers':-1,'speaker':-1,'switch':-1}.get(k,-2.2)*ex),inplace=True)
        pl.add_mesh(q,color=col[k],smooth_shading=False,specular=.2)
def cam(pl,pos,foc,up,sc): pl.camera_position=[pos,foc,up]; pl.enable_parallel_projection(); pl.camera.parallel_scale=sc
c=(65,70,-15)
def lights(pl): pl.enable_anti_aliasing('ssaa')

SH='#4d545e'
def shot(name,size,shells,pos,up,scale,only=None,foc=c):
    pl=pv.Plotter(off_screen=True,window_size=size,lighting='none')
    pl.add_light(pv.Light(position=(-200,300,500),focal_point=c,intensity=.75)); pl.add_light(pv.Light(position=(400,50,300),focal_point=c,intensity=.45)); pl.add_light(pv.Light(position=(-300,200,-500),focal_point=c,intensity=.75)); pl.add_light(pv.Light(position=(300,-300,-300),focal_point=c,intensity=.35))
    for m,k in shells: pl.add_mesh(m,color=k,ambient=.18,diffuse=.85)
    add(pl,only=only); cam(pl,pos,foc,up,scale); lights(pl); pl.screenshot(name)
shot('v_iso.png',(1500,1250),[(F,SH),(L,SH)],(330,-190,360),(0,1,0.4),84)
shot('v_back.png',(1500,1250),[(F,SH),(L,'#5d6570')],(-300,250,-420),(0,1,0),88)
front_in=('shield','glass','giga','giga headers','keyboard','keys','keyboard plug','speaker','switch')
shot('v_open.png',(1300,1300),[(F,'#aab2bd')],(65,70,-500),(0,1,0),78,front_in)
shot('v_lid.png',(1300,1300),[(L,'#aab2bd')],(65,70,500),(0,1,0),78,back)
