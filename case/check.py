from parts import *; import itertools,sys
P=parts(); S={'front':cq.importers.importStep('front.step').val(),'lid':cq.importers.importStep('lid.step').val()}
def bb(s): b=s.BoundingBox(); return (b.xmin,b.xmax,b.ymin,b.ymax,b.zmin,b.zmax)
def ov(a,b): return all(a[2*i]<b[2*i+1]-1e-3 and b[2*i]<a[2*i+1]-1e-3 for i in range(3))
def inter(A,B):
    v=0; where=[]
    for a in A:
        for b in B:
            if ov(bb(a),bb(b)):
                try:
                    c=a.intersect(b); w=c.Volume()
                    if w>.02: v+=w; q=bb(c); where.append((round(w,1),'X %.1f-%.1f Y %.1f-%.1f d %.1f-%.1f'%(q[0],q[1],q[2],q[3],-q[5],-q[4])))
                except Exception as e: where.append(('err',str(e)[:40]))
    return v,sorted(where,key=lambda t:-t[0] if t[0]!='err' else 0)[:5]
sol={k:[q for q in p.solids().vals() if len(p.solids().vals())<20 or q.Volume()>4] for k,p in P.items() if p is not None}
BB={}
def bb(s):
    k=s.hashCode()
    if k not in BB: b=s.BoundingBox(); BB[k]=(b.xmin,b.xmax,b.ymin,b.ymax,b.zmin,b.zmax)
    return BB[k]
print({k:len(v) for k,v in sol.items()},flush=True)
v,w=inter([S['front']],[S['lid']]); print('front vs lid %.2f'%v,w)
for k,s in sol.items():
    for n in S:
        v,w=inter([S[n]],s)
        if v>.05 or w: print(f'{n} vs {k}: {v:.2f} mm3',w)
skip={frozenset(x) for x in itertools.combinations(('battery 105573','battery 905580','battery 955465'),2)}
ks=list(sol)
for a,b in itertools.combinations(ks,2):
    if frozenset((a,b)) in skip or ('screw' in a and 'nut' in b): continue
    if {a,b}<={'giga','giga headers','header plugs+wires','shield'}: continue
    if 'keys' in (a,b): continue
    v,w=inter(sol[a],sol[b])
    if v>.05: print(f'PART {a} vs {b}: {v:.2f}',w[:3])
print('done',flush=True)

# every tiny component against the two shells, plus closest distances
small=[(k,q) for k in ('shield','giga','powerboost','microsd') for q in P[k].solids().vals() if q.Volume()<=4]
bad=0
for n in S:
    for k,q in small:
        if ov(bb(q),bb(S[n])):
            try:
                w=S[n].intersect(q).Volume()
                if w>.005: bad+=1; print('SMALL',n,k,round(w,3),[round(t,1) for t in bb(q)])
            except Exception as e: pass
print('small parts checked:',len(small),'hits:',bad)
import trimesh,numpy as np
def tm(sh):
    v,f=sh.tessellate(.1,.4); return trimesh.Trimesh([(a.x,a.y,a.z) for a in v],f)
for n in S:
    pq=trimesh.proximity.ProximityQuery(trimesh.load(n+'.stl'))
    for k in ('giga','keyboard','keyboard plug','powerboost','microsd','amplifier','switch','speaker','battery plug','battery 905580','battery 955465','glass','header plugs+wires'):
        pts=np.vstack([trimesh.sample.sample_surface(tm(q),400,seed=1)[0] for q in sorted(sol[k],key=lambda z:-z.Volume())[:12]])
        print('  %-5s to %-18s closest %.2f mm'%(n,k,pq.on_surface(pts)[1].min()))
