"""Aordos handheld case. X right, Y up, Z toward the viewer; d = depth behind the front face (Z=-d). Interior corner = (0,0). mm."""
import cadquery as cq, math
W,H,T=130.2,139.7,27.9          # interior width, height, depth to inside of lid
WALL,FRONT,LID=2.4,2.0,2.2
Y0=59.0; SX=2.4                  # shield PCB bottom edge / left edge
KX,KY,KD=0.35,0.35,2.0           # keyboard corner and depth
def box(x0,x1,y0,y1,d0,d1): return cq.Workplane('XY').box(x1-x0,y1-y0,d1-d0,centered=False).translate((x0,y0,-d1))
def cyl(x,y,r,d0,d1): return cq.Workplane('XY').circle(r).extrude(d1-d0).translate((x,y,-d1))
def cone(x,y,r0,r1,d0,d1): return cq.Workplane('XY').circle(r1).workplane(offset=d1-d0).circle(r0).loft().translate((x,y,-d1))
def rrect(x0,x1,y0,y1,d0,d1,r): return box(x0,x1,y0,y1,d0,d1).edges('|Z').fillet(r)
def hexa(x,y,af,d0,d1): return cq.Workplane('XY').polygon(6,af/math.cos(math.pi/6)).extrude(d1-d0).rotate((0,0,0),(0,0,1),0).translate((x,y,-d1))
HOLES=[(SX+a,Y0+b) for a in (5,101) for b in (5,75)]      # shield mounting holes
PCBF,PCBB=5.7,7.3
# glass outline on the board (x from ports edge), y_s measured from the logo... flipped 180 deg in this layout
GL=(SX+1.35,SX+99.45,Y0+80-67.66,Y0+80-9.4)
SPK=(119.3,125.0); SW=(102.5,15.0); SDY=88.0; PBY=30.6; SDd=23.9
# ------------------------------------------------------------------ front shell
def front():
    o=rrect(-WALL,W+WALL,-WALL,H+WALL,0,T,8).faces('>Z').edges().chamfer(1.4)
    s=o.cut(rrect(0,W,0,H,FRONT,T+1,3.4))
    # screen opening (glass sits flush in it)
    s=s.cut(rrect(GL[0]-.7,GL[1]+.7,GL[2]-.7,GL[3]+.7,-1,FRONT+1,1.5))
    # keyboard opening with bevelled rim
    k=(KX+2.6,KX+125.4,KY+1.2,KY+51.0)
    s=s.cut(rrect(*k,-1,FRONT+1,3))
    s=s.cut(cq.Workplane('XY').sketch().rect(k[1]-k[0]+2.4,k[3]-k[2]+2.4).vertices().fillet(4.2).finalize().extrude(-1.2,taper=45).translate(((k[0]+k[1])/2,(k[2]+k[3])/2,0)))
    # shield bosses with captive M2.5 nut
    for x,y in HOLES:
        b=box(x-4.2,x+4.2,y-3.75,y+3.75,FRONT-.01,PCBF)
        s=s.union(b.intersect(box(0,W,0,H,0,T)))
    for x,y in HOLES: s=s.cut(hexa(x,y,5.25,3.4,PCBF+.1)).cut(cyl(x,y,1.45,2.4,PCBF))
    # keyboard pocket: stops at right and top
    s=s.union(box(128.75,W+.1,0,46,FRONT-.01,12)).union(box(36,86,52.75,54.2,FRONT-.01,12)).union(box(106,118,52.75,54.2,FRONT-.01,12))
    # speaker seat + grille
    ring=cyl(*SPK,11.6,FRONT-.01,6.6).cut(cyl(*SPK,10.25,0,9)).intersect(box(108.9,W+.1,0,H,0,T)).cut(box(105,131,SPK[1]-5,SPK[1]+5,FRONT,9))
    s=s.union(ring)
    for i in range(-3,4):
        for j in range(-3,4):
            gx,gy=i*2.7+(j%2)*1.35,j*2.34
            if math.hypot(gx,gy)<7.9: s=s.cut(cyl(SPK[0]+gx,SPK[1]+gy,.8,-1,FRONT+.5))
    # left wall: GIGA ports (jack, USB-A, USB-C), relief so connector shells can overhang
    L=-WALL-1
    s=s.cut(box(-.9,.01,76,119,9.5,T+1))
    s=s.cut(cq.Workplane('YZ').circle(4.3).extrude(4).translate((L,113.6,-15.8)))
    s=s.cut(box(L,.1,91.6,107.2,11.4,21.0))
    s=s.cut(box(L,.1,77.4,89.8,10.4,17.9).edges('|X').fillet(2.5))
    # right wall: PowerBoost micro-USB, microSD slot with thumb scoop, power switch
    R=W+WALL+1; yb=PBY-11.4
    s=s.cut(box(W-.1,R,yb-6,yb+6,17.0,25.2).edges('|X').fillet(2))
    ys=SDY-12.65
    s=s.cut(box(W-.1,R,ys-6.6,ys+6.6,20.0,22.9))
    s=s.cut(cq.Workplane('XY').sphere(12).translate((W+WALL+10.6,ys,-21.45)))
    pk=box(W-3,W+.1,SW[0]-13.2,SW[0]+13.2,SW[1]-5.2,SW[1]+5.2).cut(box(W-4,W,SW[0]-11.95,SW[0]+11.95,SW[1]-4.0,SW[1]+4.0))
    a0,b0=SW[0]-13.2,SW[1]-5.2
    wd=cq.Workplane('XZ').polyline([(W+.1,-(b0-3.1)),(W+.1,-(b0+.1)),(W-3,-(b0+.1)),(W-3,-b0)]).close().extrude(-26.4).translate((0,a0,0))
    s=s.union(wd).union(pk).cut(box(W-.01,R,SW[0]-6,SW[0]+6,SW[1]-3,SW[1]+3))
    s=s.cut(box(W-4,W-.0,SW[0]-11.95,SW[0]-7.6,SW[1]+3.9,SW[1]+6)).cut(box(W-4,W-.0,SW[0]+7.6,SW[0]+11.95,SW[1]+3.9,SW[1]+6))   # openings for the lid fingers
    # status LED and microphone holes
    s=s.cut(cyl(SX+83.3,Y0+80-75.5,1.0,-1,3)).cut(cyl(SX+79.5,Y0+80-75.5,.7,-1,3))
    # slots for the lid hooks
    for x in (20,65,106): s=s.cut(box(x-6.4,x+6.4,-1.75,.1,23.5,26.4))
    # name
    t=cq.Workplane('XY').text('AORDOS',7.5,-.6,fontPath='/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf',halign='left').translate((14,59.0,0))
    s=s.cut(t)
    return s
# ------------------------------------------------------------------ lid
BAT=(2.6,84.6,1.2,58.6)          # battery bay (inside)
def lid():
    s=rrect(-WALL,W+WALL,-WALL,H+WALL,T,T+LID,8).faces('<Z').edges().chamfer(1.2)
    lip=rrect(.3,W-.3,.3,H-.3,T-2.4,T+.1,3.1).cut(rrect(1.7,W-1.7,1.7,H-1.7,T-3,T+.05,2))
    lip=lip.cut(box(-1,2,70,121,0,T+.05)).cut(box(W-2.2,W+1,PBY-19,PBY-4,0,T+.05)).cut(box(W-2.2,W+1,SDY-21,SDY-4,0,T+.05)).cut(box(W-4,W+1,SW[0]-14,SW[0]+14,0,T+.05))
    lip=lip.cut(box(-1,W+1,-1,1.71,0,T+.05))
    s=s.union(lip)
    s=s.cut(cq.Workplane('YZ').polyline([(-WALL-1,-(T-.01)),(-.2,-(T-.01)),(-WALL-1,-(T+.75))]).close().extrude(W+20).translate((-10,0,0)))
    for x in (20,65,106): s=s.union(cq.Workplane('YZ').polyline([(-1.4,-24.0),(2.2,-24.0),(2.2,-26.6),(.9,-26.6),(-1.4,-24.7)]).close().extrude(12).translate((x-6,0,0))).union(box(x-6,x+6,.9,2.2,24.0,T+.1))
    # posts that clamp the shield; countersunk M2.5x20 goes through
    for x,y in HOLES:
        p=cyl(x,y,3.6,PCBB+.05,T+.1); 
        if x<20: p=p.intersect(box(.4,W,0,H,0,T+1))
        s=s.union(p)
    for x,y in HOLES: s=s.cut(cyl(x,y,1.5,0,T+9)).cut(cyl(x,y,2.75,23.3,T+9)).cut(cone(x,y,1.5,2.75,21.9,23.31))
    # GIGA support posts with locating tips (two board holes near the USB end)
    for gx,gy in ((14.0,2.55),(15.24,50.8)):
        X,Y=2.6+gx,123.1-gy
        s=s.union(cyl(X,Y,2.0,12.95,T+.1)).union(cyl(X,Y,1.35,11.8,13))
    # battery bay walls: they also hold the keyboard down (0.4 mm gap, for foam tape)
    x0,x1,y0,y1=BAT; t=1.5
    up,lo=14.4,12.2                                   # keyboard back: upper band / lower part, + 0.4
    s=s.union(box(x1,x1+t,y0+4,34,lo,T+.1)).union(box(x1,x1+t,38.0,51.5,up,T+.1)).union(box(x1,x1+t,33.9,38.1,16.5,T+.1))
    s=s.union(box(x0-t,x0,6,34,lo,T+.1)).union(box(x0-t,x0,38,51.5,up,T+.1)).union(box(x0-t,x0,33.9,38.1,16.5,T+.1))
    for a,b in ((x0-t,16),(38,54),(70,x1+t)): s=s.union(box(a,b,y1,y1+t,18.5,T+.1))
    s=s.union(box(125.0,128.4,41.5,48.5,up,T+.1))                       # keyboard support, upper right
    s=s.union(box(124.3,128.3,1.9,3.9,lo,T+.1)).union(cyl(90.0,12,2.0,lo,T+.1)).union(cyl(90.0,12,3.0,T-3,T+.1))
    # PowerBoost: two screws at the USB end, two rests
    def post(x,y,r=2.6,h=SDd): return cyl(x,y,r,h,T+.1)
    pb=lambda x,y:(129.8-x,PBY-y)
    scr=[pb(2.54,2.54),pb(2.54,20.32)]
    for q in (pb(33.91,5.18),pb(33.91,18.32)): s=s.union(post(*q)).union(cyl(*q,1.0,SDd-1.3,SDd+.1))
    # microSD module
    sd=lambda x,y:(106.94+y,SDY-x)
    scr+=[sd(2.54,20.32),sd(22.86,20.32)]
    for q in (sd(2.0,4.9),sd(23.4,4.9)): s=s.union(post(*q,1.6))
    # amplifier (screws at the speaker-terminal end)
    am=lambda x,y:(110.4+y,137.6-x)
    scr+=[am(21.59,2.29),am(21.59,12.95)]
    for q in (am(1.3,3.0),am(1.3,12.2)): s=s.union(post(*q,1.4))
    for q in scr: s=s.union(post(*q))
    for q in scr: s=s.cut(cyl(*q,1.05,SDd-1,T+.8))
    # coin cell holder bay
    cx0,cx1,cy0,cy1=87.7,124.0,31.8,59.4
    for b in ((cx0-1.2+.1,cx0+.1,cy0+3,cy0+12),(cx0-1.2+.1,cx0+.1,49,cy1),(92,99,cy1,cy1+1.2),(107.5,120,cy1,cy1+1.2)): s=s.union(box(*b,22.5,T+.1))
    # fingers that keep the switch against the wall
    for y in (SW[0]-9.8,SW[0]+9.8): s=s.union(box(W-3.4,W-.9,y-1.7,y+1.7,SW[1]-1.5,T+.1)).union(box(W-5.4,W-.9,y-1.7,y+1.7,T-5,T+.1))
    # vents over the processor, reset pinhole, feet
    for i in range(7): s=s.cut(rrect(34+i*8,37+i*8,84,110,T-1,T+LID+1,1.4))
    s=s.cut(cyl(5.6,71.9,1.3,T-9,T+9))
    for x in (8,W-8):
        for y in (14,H-22): s=s.cut(cyl(x,y,5.2,T+LID-.7,T+LID+1))
    return s
if __name__=='__main__':
    f=front(); l=lid()
    for n,p in (('front',f),('lid',l)):
        v=p.val(); b=v.BoundingBox(); print(n,'solids',len(p.solids().vals()),'valid',v.isValid(),'%.1f x %.1f x %.1f'%(b.xlen,b.ylen,b.zlen),'vol %.0f cm3'%(v.Volume()/1000))
        cq.exporters.export(p,n+'.step'); cq.exporters.export(p,n+'.stl',tolerance=.04,angularTolerance=.15)
