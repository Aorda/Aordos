import trimesh,numpy as np
for n,up,bed in (('front',np.array([0,0,-1.]),0.0),('lid',np.array([0,0,1.]),30.1)):
    m=trimesh.load(n+'.stl'); c=m.triangles_center; d=-c[:,2]
    h=d-bed if n=='front' else bed-d
    dot=m.face_normals@up; ov=(dot<-.75)&(h>.3)
    sub=m.submesh([np.where(ov)[0]],append=True); parts=sub.split(only_watertight=False)
    print(n,'watertight',m.is_watertight,'bodies',len(m.split()),'| steep downward areas:')
    for p in sorted(parts,key=lambda p:-p.area)[:14]:
        b=p.bounds; print('   %.0f mm2  X %.1f-%.1f Y %.1f-%.1f d %.1f'%(p.area,b[0][0],b[1][0],b[0][1],b[1][1],-b[1][2]))
