#include <cstdio>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include "level.h"
#define T0 ((volatile uint32_t*)0x40000000)
static uint32_t now(){return ~T0[1];}
struct V{float x,y,z;}; struct CF{float r[9];V p;}; struct Col{float r,g,b;};struct Part{CF cf;V size;Col c;char name[16];bool on;};
static const int W=400,H=240; static uint16_t fb[W*H],zb[W*H]; static Part* parts[12000]; static int np=0; static CF cam;
static V rot(const CF&c,V v){return{c.r[0]*v.x+c.r[1]*v.y+c.r[2]*v.z,c.r[3]*v.x+c.r[4]*v.y+c.r[5]*v.z,c.r[6]*v.x+c.r[7]*v.y+c.r[8]*v.z};}
static V nrm(V a){float l=1/sqrtf(a.x*a.x+a.y*a.y+a.z*a.z);return{a.x*l,a.y*l,a.z*l};} static V crs(V a,V b){return{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
static uint32_t pixels,drawn;
struct P2{float x,y,iz;};
__attribute__((optimize("O3"))) static void poly(const P2*p,int n,uint16_t col){
 float y0=1e9,y1=-1e9;for(int i=0;i<n;i++){y0=std::min(y0,p[i].y);y1=std::max(y1,p[i].y);} int ya=std::max(0,(int)ceilf(y0-.5f)),yb=std::min(H-1,(int)ceilf(y1-.5f)-1); if(ya>yb)return;
 float dx1=p[1].x-p[0].x,dy1=p[1].y-p[0].y,dx2=p[2].x-p[0].x,dy2=p[2].y-p[0].y,det=dx1*dy2-dx2*dy1;if(fabsf(det)<1e-3f)return;
 float gx=((p[1].iz-p[0].iz)*dy2-(p[2].iz-p[0].iz)*dy1)/det,gy=((p[2].iz-p[0].iz)*dx1-(p[1].iz-p[0].iz)*dx2)/det; const float S=65535.f*65536.f/2;
 for(int y=ya;y<=yb;y++){float yc=y+.5f,xl=1e9,xr=-1e9;for(int i=0;i<n;i++){const P2&a=p[i],&b=p[i+1==n?0:i+1];if((a.y<=yc)!=(b.y<=yc)){float x=a.x+(yc-a.y)*(b.x-a.x)/(b.y-a.y);xl=std::min(xl,x);xr=std::max(xr,x);}}
  int xa=std::max(0,(int)ceilf(xl-.5f)),xb=std::min(W-1,(int)ceilf(xr-.5f)-1);if(xa>xb)continue;
  float z=(p[0].iz+gx*(xa+.5f-p[0].x)+gy*(yc-p[0].y))*S; uint32_t zi=(uint32_t)std::max(0.f,std::min(z,4.29e9f));int32_t dz=(int32_t)(gx*S);uint16_t*zp=zb+y*W+xa,*cp=fb+y*W+xa;int c=xb-xa+1;pixels+=c;
  do{uint16_t q=zi>>16;if(q>*zp){*zp=q;*cp=col;}zp++;cp++;zi+=dz;}while(--c);}}
static void render(){
 for(int y=0;y<H;y++){float t=(float)y/H;int r=120+90*t,g=175+50*t,b=235+10*t;uint32_t c=((r>>3)<<11)|((g>>2)<<5)|(b>>3);c|=c<<16;uint32_t*q=(uint32_t*)(fb+y*W);for(int i=0;i<W/2;i++)q[i]=c;} memset(zb,0,sizeof zb);
 const float F=W*.5f/tanf(.61f*1.1f),N=6.f;const V sun=nrm({.45f,.8f,.35f});drawn=0;
 static struct{float d;Part*p;}o[12000];int n=0;
 for(int i=0;i<np;i++){Part*p=parts[i];if(!p->on)continue;V d={p->cf.p.x-cam.p.x,p->cf.p.y-cam.p.y,p->cf.p.z-cam.p.z};float z=-(d.x*cam.r[2]+d.y*cam.r[5]+d.z*cam.r[8]),x=d.x*cam.r[0]+d.y*cam.r[3]+d.z*cam.r[6],y=d.x*cam.r[1]+d.y*cam.r[4]+d.z*cam.r[7];float R=.5f*sqrtf(p->size.x*p->size.x+p->size.y*p->size.y+p->size.z*p->size.z);
  if(z<-R||fabsf(x)*F-R*F*1.4f>z*W*.5f||fabsf(y)*F-R*F*1.4f>z*H*.5f)continue;o[n].d=R>60?1e6:z;o[n++].p=p;}
 std::sort(o,o+n,[](auto&a,auto&b){return a.d<b.d;});
 static const int8_t FN[6][3]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};static const uint8_t FV[6][4]={{1,3,7,5},{0,4,6,2},{2,6,7,3},{0,1,5,4},{4,5,7,6},{0,2,3,1}};
 for(int k=0;k<n;k++){Part*p=o[k].p;drawn++;V c[8];for(int i=0;i<8;i++){V l={(i&1?.5f:-.5f)*p->size.x,(i&2?.5f:-.5f)*p->size.y,(i&4?.5f:-.5f)*p->size.z};V w=rot(p->cf,l);w.x+=p->cf.p.x-cam.p.x;w.y+=p->cf.p.y-cam.p.y;w.z+=p->cf.p.z-cam.p.z;c[i]={w.x*cam.r[0]+w.y*cam.r[3]+w.z*cam.r[6],w.x*cam.r[1]+w.y*cam.r[4]+w.z*cam.r[7],-(w.x*cam.r[2]+w.y*cam.r[5]+w.z*cam.r[8])};}
  for(int f=0;f<6;f++){V nw=rot(p->cf,{(float)FN[f][0],(float)FN[f][1],(float)FN[f][2]});float hs=.5f*(f<2?p->size.x:f<4?p->size.y:p->size.z);V fc={p->cf.p.x+nw.x*hs-cam.p.x,p->cf.p.y+nw.y*hs-cam.p.y,p->cf.p.z+nw.z*hs-cam.p.z};if(nw.x*fc.x+nw.y*fc.y+nw.z*fc.z>=0)continue;
   float l=.55f+.5f*std::max(0.f,nw.x*sun.x+nw.y*sun.y+nw.z*sun.z);auto q=[&](float v){return std::min(1.f,v*l);};uint16_t col=((int)(q(p->c.r)*31)<<11)|((int)(q(p->c.g)*63)<<5)|(int)(q(p->c.b)*31);
   P2 v[6];int m=0;for(int i=0;i<4;i++){V a=c[FV[f][i]],b=c[FV[f][(i+1)&3]];auto put=[&](V t){float iz=1/t.z;v[m++]={W*.5f+t.x*F*iz,H*.5f-t.y*F*iz,iz*N};};if(a.z>=N)put(a);if((a.z>=N)!=(b.z>=N)){float t=(N-a.z)/(b.z-a.z);put({a.x+t*(b.x-a.x),a.y+t*(b.y-a.y),N});}}
   if(m>=3)poly(v,m,col);}}}
extern "C" int semi(int,void*);
int main(){T0[2]=0xFFFFFFFF;T0[1]=0xFFFFFFFF;T0[0]=1; int n=sizeof LEVEL/sizeof*LEVEL; static Part store[12000];
 for(int i=0;i<n;i++){const RP&q=LEVEL[i];Part&p=store[i];memcpy(p.cf.r,q.r,36);p.cf.p={q.p[0],q.p[1],q.p[2]};p.size={q.s[0],q.s[1],q.s[2]};p.c={q.c[0]/255.f,q.c[1]/255.f,q.c[2]/255.f};p.on=true;parts[np++]=&p;}
 V e={VIEW[0],VIEW[1],VIEW[2]},t={VIEW[3],VIEW[4],VIEW[5]};V bk=nrm({e.x-t.x,e.y-t.y,e.z-t.z}),r=nrm(crs({0,1,0},bk)),u=crs(bk,r);cam=CF{{r.x,u.x,bk.x,r.y,u.y,bk.y,r.z,u.z,bk.z},e};
 uint32_t a=now();render();uint32_t b=now();printf("%d parts, drawn %u, %.2fM instructions, %u pixels\n",np,(unsigned)drawn,(b-a)*40e-6,(unsigned)pixels);
 int o[3]={(int)"level.raw",5,9};int h=semi(1,o);int w[3]={h,(int)fb,sizeof fb};semi(5,w);return 0;}
