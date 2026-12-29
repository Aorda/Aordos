"""Reads parts from a binary Roblox place file (.rbxl). Written from the public format notes at dom.rojo.space."""
import struct, lz4.block, sys, re, math
def deint(b,n,w): return [bytes(b[i+n*k] for k in range(w)) for i in range(n)]
def i32s(b,n):
    r=[]
    for x in deint(b,n,4): v=int.from_bytes(x,'big'); r.append((v>>1)^-(v&1))
    return r
def f32s(b,n):
    r=[]
    for x in deint(b,n,4): v=int.from_bytes(x,'big'); v=(v>>1)|((v&1)<<31); r.append(struct.unpack('>f',v.to_bytes(4,'big'))[0])
    return r
def refs(b,n):
    r=[];a=0
    for v in i32s(b,n): a+=v; r.append(a)
    return r
def rotid(i):
    ax=[(1,0,0),(0,1,0),(0,0,1),(-1,0,0),(0,-1,0),(0,0,-1)]; i-=1; X=ax[i//6]; Y=ax[i%6]; Z=(X[1]*Y[2]-X[2]*Y[1],X[2]*Y[0]-X[0]*Y[2],X[0]*Y[1]-X[1]*Y[0])
    return [X[0],Y[0],Z[0],X[1],Y[1],Z[1],X[2],Y[2],Z[2]]
def load(path):
    d=open(path,'rb').read(); assert d[:8]==b'<roblox!', 'not a binary place file'
    p=32; cls={}; props={}; parent={}
    while True:
        name=d[p:p+4]; c,u=struct.unpack('<II',d[p+4:p+12]); p+=16
        if c: b=lz4.block.decompress(d[p:p+c],uncompressed_size=u); p+=c
        else: b=d[p:p+u]; p+=u
        if name==b'END\0': break
        if name==b'INST':
            i,l=struct.unpack('<II',b[:8]); t=b[8:8+l].decode(); q=8+l; q+=1; n=struct.unpack('<I',b[q:q+4])[0]; q+=4; cls[i]=(t,refs(b[q:q+4*n],n))
        elif name==b'PROP':
            i,l=struct.unpack('<II',b[:8]); pn=b[8:8+l].decode(); q=8+l; ty=b[q]; q+=1; t,ids=cls[i]; n=len(ids); v=None; B=b[q:]
            if ty==1:
                v=[];k=0
                for _ in range(n): L=struct.unpack('<I',B[k:k+4])[0]; v.append(B[k+4:k+4+L]); k+=4+L
            elif ty==2: v=[bool(x) for x in B[:n]]
            elif ty==4: v=f32s(B,n)
            elif ty in(0xb,0x12): v=[int.from_bytes(x,'big') for x in deint(B,n,4)]
            elif ty==0xe: a=f32s(B,n);c2=f32s(B[4*n:],n);e=f32s(B[8*n:],n); v=list(zip(a,c2,e))
            elif ty==0x1a: v=[(B[k]/255,B[n+k]/255,B[2*n+k]/255) for k in range(n)]
            elif ty==0x10:
                R=[];k=0
                for _ in range(n):
                    o=B[k];k+=1
                    if o==0: R.append(list(struct.unpack('<9f',B[k:k+36])));k+=36
                    else: R.append(rotid(o))
                a=f32s(B[k:],n);c2=f32s(B[k+4*n:],n);e=f32s(B[k+8*n:],n); v=list(zip(R,zip(a,c2,e)))
            if v is not None:
                for r,x in zip(ids,v): props.setdefault(r,{})[pn]=x
        elif name==b'PRNT':
            n=struct.unpack('<I',b[1:5])[0]; 
            for c3,pa in zip(refs(b[5:],n),refs(b[5+4*n:],n)): parent[c3]=pa
    kind={r:t for t,ids in cls.values() for r in ids}
    return kind,props,parent
def in_workspace(r,kind,parent):
    while r in parent and parent[r]!=-1:
        r=parent[r]
    return kind.get(r)=='Workspace'
