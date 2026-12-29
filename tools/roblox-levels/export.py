import re,sys,math,xml.etree.ElementTree as ET
from rbxl import *
pal={}
for row in re.split(r'<tr>',open('BrickColor.yaml').read()):
    n=re.search(r'<td>(?:<code>)?(\d+)(?:</code>)?</td>',row); c=re.search(r'<code>(\d+), (\d+), (\d+)</code>',row)
    if n and c: pal[int(n.group(1))]=tuple(int(x)/255 for x in c.groups())
def parts_of(path):
    out=[]
    if open(path,'rb').read(8)==b'<roblox!':
        k,p,pa=load(path)
        for r,t in k.items():
            if t in('Part','WedgePart','CornerWedgePart','TrussPart','Seat','VehicleSeat','SpawnLocation','FlagStand','SkateboardPlatform') and in_workspace(r,k,pa):
                q=p.get(r,{}); cf=q.get('CFrame'); s=q.get('size') or q.get('Size')
                if not cf or not s: continue
                col=q.get('Color3uint8') or q.get('Color') or pal.get(q.get('BrickColor',194),(.64,.64,.65)); out.append((t,cf[1],cf[0],s,col,q.get('Transparency',0) or 0,q.get('shape',q.get('Shape',1))))
    else:
        root=ET.parse(path).getroot(); ws=[i for i in root.iter('Item') if i.get('class')=='Workspace'][0]
        for it in ws.iter('Item'):
            t=it.get('class')
            if t in('Part','WedgePart','CornerWedgePart','TrussPart','Seat','VehicleSeat','SpawnLocation','FlagStand'):
                P={e.get('name'):e for e in it.find('Properties')}; cf=P['CFrame']; g=lambda e,n: float(e.find(n).text)
                s=P.get('size'); s=P.get('Size') if s is None else s
                bcv=P.get('BrickColor'); c8=P.get('Color3uint8'); col=None
                if bcv is not None: col=pal.get(int(bcv.text))
                if col is None and c8 is not None: v=int(c8.text); col=((v>>16&255)/255,(v>>8&255)/255,(v&255)/255)
                sh=P.get('shape'); tr=P.get('Transparency')
                out.append((t,(g(cf,'X'),g(cf,'Y'),g(cf,'Z')),[g(cf,f'R{i}{j}') for i in range(3) for j in range(3)],(g(s,'X'),g(s,'Y'),g(s,'Z')),col or (.64,.64,.65),float(tr.text) if tr is not None else 0,int(sh.text) if sh is not None else 1))
    return out
if __name__=='__main__':
    P=[q for q in parts_of(sys.argv[1]) if q[5]<.6 and max(q[3])<3000]; f=lambda i:sorted(q[1][i] for q in P)
    X,Y,Z=f(0),f(1),f(2); a,b=int(len(P)*.04),int(len(P)*.96); cx,cz=(X[a]+X[b])/2,(Z[a]+Z[b])/2; cy=Y[len(P)//2]; rad=max(X[b]-X[a],Z[b]-Z[a])/2
    ang,hh,dd=[float(v) for v in sys.argv[3:6]]
    with open(sys.argv[2],'w') as o:
        o.write(f"static const float VIEW[6]={{{cx+math.cos(ang)*rad*dd:.2f}f,{cy+rad*hh:.2f}f,{cz+math.sin(ang)*rad*dd:.2f}f,{cx:.2f}f,{cy:.2f}f,{cz:.2f}f}};\nstruct RP{{float p[3],r[9],s[3];unsigned char c[3];}};\nstatic const RP LEVEL[]={{\n")
        for t,p,r,s,c,tr,sh in P: o.write("{{%s},{%s},{%s},{%s}},\n"%(','.join('%.3ff'%v for v in p),','.join('%.4ff'%v for v in r),','.join('%.3ff'%v for v in s),','.join(str(int(v*255)) for v in c)))
        o.write("};\n")
    print(len(P),'parts','radius %.0f'%rad,'shapes',{k:sum(1 for q in P if q[6]==k) for k in (0,1,2)},'palette',len(pal))
