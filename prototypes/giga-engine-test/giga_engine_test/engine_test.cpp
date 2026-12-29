// Aordos engine speed test for the Arduino GIGA R1 WiFi + GIGA Display Shield.
// Runs a Roblox-style Luau script and draws it in 3D, with 100, 300 and 1000 parts.
// Open the Serial Monitor at 115200 to read the real frame times.
#include <Arduino.h>
#include "SDRAM.h"
#include "Arduino_H7_Video.h"
#include "dsi.h"
#include <Luau.h>
#include <cmath>
#include <cstring>
#include <algorithm>
#include "scene_bytecode.h"
#undef min
#undef max
#undef abs
#define MAXP 1024
#define FLIP 0              // set to 1 if the picture is upside down
struct V{float x,y,z;}; struct CF{float r[9];V p;}; struct Col{float r,g,b;};
struct Part{CF cf;V size;Col c;char name[16];bool on;};
enum{TPART=1,TCF,TCOL,TWS,TCAM,TRS,TSIG,TGAME,TRNG};
static const int W=400,H=240; static uint16_t zb[W*H];             // depth: main fast RAM
static uint16_t* const fb=(uint16_t*)0x30000000; // picture: second RAM bank (288 KB), free while the M4 core is unused

static Part* parts[MAXP]; static int np=0; static CF cam; static int hb=LUA_NOREF; static size_t used=0,peak=0;
static void* al(void*,void*p,size_t o,size_t n){used+=n-o;if(used>peak)peak=used;if(!n){if(p)SDRAM.free(p);return nullptr;}void*q=SDRAM.malloc(n);if(q&&p){memcpy(q,p,o<n?o:n);SDRAM.free(p);}return q;}
static CF ident(V p){return {{1,0,0,0,1,0,0,0,1},p};}
static V rot(const CF&c,V v){return{c.r[0]*v.x+c.r[1]*v.y+c.r[2]*v.z,c.r[3]*v.x+c.r[4]*v.y+c.r[5]*v.z,c.r[6]*v.x+c.r[7]*v.y+c.r[8]*v.z};}
static CF mul(const CF&a,const CF&b){CF o;for(int i=0;i<3;i++)for(int j=0;j<3;j++)o.r[i*3+j]=a.r[i*3]*b.r[j]+a.r[i*3+1]*b.r[3+j]+a.r[i*3+2]*b.r[6+j];V t=rot(a,b.p);o.p={t.x+a.p.x,t.y+a.p.y,t.z+a.p.z};return o;}
template<class T>T*mk(lua_State*L,int tag,const char*mt){T*o=(T*)lua_newuserdatatagged(L,sizeof(T),tag);luaL_getmetatable(L,mt);lua_setmetatable(L,-2);return o;}
static V tov(lua_State*L,int i){const float*v=luaL_checkvector(L,i);return{v[0],v[1],v[2]};}
#define U(T,i,t) ((T*)lua_touserdatatagged(L,i,t))
static int part_ix(lua_State*L){Part*p=*U(Part*,1,TPART);const char*k=luaL_checkstring(L,2);
 if(!strcmp(k,"Position"))lua_pushvector(L,p->cf.p.x,p->cf.p.y,p->cf.p.z);else if(!strcmp(k,"Size"))lua_pushvector(L,p->size.x,p->size.y,p->size.z);
 else if(!strcmp(k,"CFrame"))*mk<CF>(L,TCF,"CFrame")=p->cf;else if(!strcmp(k,"Name"))lua_pushstring(L,p->name);else luaL_error(L,"%s is not a valid member of Part",k);return 1;}
static int part_nx(lua_State*L){Part*p=*U(Part*,1,TPART);const char*k=luaL_checkstring(L,2);
 if(!strcmp(k,"CFrame"))p->cf=*U(CF,3,TCF);else if(!strcmp(k,"Position"))p->cf.p=tov(L,3);else if(!strcmp(k,"Size"))p->size=tov(L,3);else if(!strcmp(k,"Color"))p->c=*U(Col,3,TCOL);
 else if(!strcmp(k,"Name"))snprintf(p->name,16,"%s",luaL_checkstring(L,3));else if(!strcmp(k,"Parent"))p->on=true;else if(!strcmp(k,"Anchored")){}else luaL_error(L,"%s is not a valid member of Part",k);return 0;}
static int inst_new(lua_State*L){if(np>=MAXP)luaL_error(L,"too many parts");Part*p=(Part*)SDRAM.malloc(sizeof(Part));if(!p)luaL_error(L,"out of memory");memset(p,0,sizeof(Part));p->cf=ident({0,0,0});p->size={4,1,2};p->c={.64f,.64f,.65f};parts[np++]=p;*mk<Part*>(L,TPART,"Part")=p;return 1;}
static int v3new(lua_State*L){lua_pushvector(L,luaL_optnumber(L,1,0),luaL_optnumber(L,2,0),luaL_optnumber(L,3,0));return 1;}
static int cfnew(lua_State*L){V p=lua_isvector(L,1)?tov(L,1):V{(float)luaL_optnumber(L,1,0),(float)luaL_optnumber(L,2,0),(float)luaL_optnumber(L,3,0)};*mk<CF>(L,TCF,"CFrame")=ident(p);return 1;}
static int cfang(lua_State*L){float x=luaL_checknumber(L,1),y=luaL_checknumber(L,2),z=luaL_checknumber(L,3);float cx=cosf(x),sx=sinf(x),cy=cosf(y),sy=sinf(y),cz=cosf(z),sz=sinf(z);
 CF a={{1,0,0,0,cx,-sx,0,sx,cx},{0,0,0}},b={{cy,0,sy,0,1,0,-sy,0,cy},{0,0,0}},c={{cz,-sz,0,sz,cz,0,0,0,1},{0,0,0}};*mk<CF>(L,TCF,"CFrame")=mul(mul(a,b),c);return 1;}
static V nrm(V a){float l=1/sqrtf(a.x*a.x+a.y*a.y+a.z*a.z);return{a.x*l,a.y*l,a.z*l};} static V crs(V a,V b){return{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
static int cflook(lua_State*L){V e=tov(L,1),t=tov(L,2);V b=nrm({e.x-t.x,e.y-t.y,e.z-t.z}),r=nrm(crs({0,1,0},b)),u=crs(b,r);*mk<CF>(L,TCF,"CFrame")=CF{{r.x,u.x,b.x,r.y,u.y,b.y,r.z,u.z,b.z},e};return 1;}
static int cfmul(lua_State*L){CF a=*U(CF,1,TCF),b=*U(CF,2,TCF);*mk<CF>(L,TCF,"CFrame")=mul(a,b);return 1;}
static int c3rgb(lua_State*L){*mk<Col>(L,TCOL,"Color3")={(float)luaL_checknumber(L,1)/255,(float)luaL_checknumber(L,2)/255,(float)luaL_checknumber(L,3)/255};return 1;}
static int c3hsv(lua_State*L){float h=luaL_checknumber(L,1)*6,s=luaL_checknumber(L,2),v=luaL_checknumber(L,3);auto f=[&](float n){float k=fmodf(n+h,6);return v-v*s*std::max(0.f,std::min({k,4-k,1.f}));};*mk<Col>(L,TCOL,"Color3")={f(5),f(3),f(1)};return 1;}
static int ws_ix(lua_State*L){mk<int>(L,TCAM,"Camera");return 1;} static int cam_nx(lua_State*L){cam=*U(CF,3,TCF);return 0;}
static int connect(lua_State*L){luaL_checktype(L,2,LUA_TFUNCTION);hb=lua_ref(L,2);return 0;} static int sig_ix(lua_State*L){lua_pushcfunction(L,connect,"Connect");return 1;}
static int rs_ix(lua_State*L){mk<int>(L,TSIG,"Signal");return 1;} static int getsvc(lua_State*L){mk<int>(L,TRS,"RunService");return 1;} 
static int g_nc(lua_State*L){return getsvc(L);} static int sig_nc(lua_State*L){return connect(L);}
static int rng_new(lua_State*L){*mk<uint32_t>(L,TRNG,"Random")=(uint32_t)luaL_checknumber(L,1)*2654435761u+1;return 1;}
static int rng_nc(lua_State*L){uint32_t&s=*U(uint32_t,1,TRNG);s^=s<<13;s^=s>>17;s^=s<<5;int a=luaL_checkinteger(L,2),b=luaL_checkinteger(L,3);lua_pushinteger(L,a+(int)(s%(unsigned)(b-a+1)));return 1;}
static void meta(lua_State*L,const char*n,lua_CFunction ix,lua_CFunction nx,lua_CFunction nc,lua_CFunction mu){luaL_newmetatable(L,n);auto s=[&](const char*k,lua_CFunction f){if(f){lua_pushcfunction(L,f,k);lua_setfield(L,-2,k);}};s("__index",ix);s("__newindex",nx);s("__namecall",nc);s("__mul",mu);lua_pop(L,1);}
static void lib(lua_State*L,const char*n,std::initializer_list<std::pair<const char*,lua_CFunction>>f){lua_newtable(L);for(auto&p:f){lua_pushcfunction(L,p.second,p.first);lua_setfield(L,-2,p.first);}lua_setglobal(L,n);}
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
 const float F=W*.5f/tanf(.61f*1.1f),N=.5f;const V sun=nrm({.45f,.8f,.35f});drawn=0;
 static struct{float d;Part*p;}o[MAXP];int n=0;
 for(int i=0;i<np;i++){Part*p=parts[i];if(!p->on)continue;V d={p->cf.p.x-cam.p.x,p->cf.p.y-cam.p.y,p->cf.p.z-cam.p.z};float z=-(d.x*cam.r[2]+d.y*cam.r[5]+d.z*cam.r[8]),x=d.x*cam.r[0]+d.y*cam.r[3]+d.z*cam.r[6],y=d.x*cam.r[1]+d.y*cam.r[4]+d.z*cam.r[7];float R=.5f*sqrtf(p->size.x*p->size.x+p->size.y*p->size.y+p->size.z*p->size.z);
  if(z<-R||fabsf(x)*F-R*F*1.4f>z*W*.5f||fabsf(y)*F-R*F*1.4f>z*H*.5f)continue;o[n].d=R>60?1e6:z;o[n++].p=p;}
 std::sort(o,o+n,[](auto&a,auto&b){return a.d<b.d;});
 static const int8_t FN[6][3]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};static const uint8_t FV[6][4]={{1,3,7,5},{0,4,6,2},{2,6,7,3},{0,1,5,4},{4,5,7,6},{0,2,3,1}};
 for(int k=0;k<n;k++){Part*p=o[k].p;drawn++;V c[8];for(int i=0;i<8;i++){V l={(i&1?.5f:-.5f)*p->size.x,(i&2?.5f:-.5f)*p->size.y,(i&4?.5f:-.5f)*p->size.z};V w=rot(p->cf,l);w.x+=p->cf.p.x-cam.p.x;w.y+=p->cf.p.y-cam.p.y;w.z+=p->cf.p.z-cam.p.z;c[i]={w.x*cam.r[0]+w.y*cam.r[3]+w.z*cam.r[6],w.x*cam.r[1]+w.y*cam.r[4]+w.z*cam.r[7],-(w.x*cam.r[2]+w.y*cam.r[5]+w.z*cam.r[8])};}
  for(int f=0;f<6;f++){V nw=rot(p->cf,{(float)FN[f][0],(float)FN[f][1],(float)FN[f][2]});float hs=.5f*(f<2?p->size.x:f<4?p->size.y:p->size.z);V fc={p->cf.p.x+nw.x*hs-cam.p.x,p->cf.p.y+nw.y*hs-cam.p.y,p->cf.p.z+nw.z*hs-cam.p.z};if(nw.x*fc.x+nw.y*fc.y+nw.z*fc.z>=0)continue;
   float l=.55f+.5f*std::max(0.f,nw.x*sun.x+nw.y*sun.y+nw.z*sun.z);auto q=[&](float v){return std::min(1.f,v*l);};uint16_t col=((int)(q(p->c.r)*31)<<11)|((int)(q(p->c.g)*63)<<5)|(int)(q(p->c.b)*31);
   P2 v[6];int m=0;for(int i=0;i<4;i++){V a=c[FV[f][i]],b=c[FV[f][(i+1)&3]];auto put=[&](V t){float iz=1/t.z;v[m++]={W*.5f+t.x*F*iz,H*.5f-t.y*F*iz,iz*N};};if(a.z>=N)put(a);if((a.z>=N)!=(b.z>=N)){float t=(N-a.z)/(b.z-a.z);put({a.x+t*(b.x-a.x),a.y+t*(b.y-a.y),N});}}
   if(m>=3)poly(v,m,col);}}}

Arduino_H7_Video Display(480,800,GigaDisplayShield);
// Doubles the 400x240 picture to 800x480 and turns it for the upright panel.
__attribute__((optimize("O3"))) static void show(){
  uint16_t*out=(uint16_t*)dsi_getCurrentFrameBuffer();
  for(int x=0;x<W;x++){ int sx=FLIP?W-1-x:x; const uint16_t*s=fb+sx+(FLIP?0:(H-1)*W); int st=FLIP?W:-W; uint32_t*a=(uint32_t*)(out+x*2*480),*b=a+240;
    for(int y=0;y<H;y++){uint32_t c=*s;s+=st;c|=c<<16;a[y]=c;b[y]=c;} }
  SCB_CleanDCache(); dsi_drawCurrentFrameBuffer(); }
static lua_State* start(int count){
  lua_State*L=lua_newstate(al,nullptr); if(!L)return nullptr; luaL_openlibs(L);
 meta(L,"Part",part_ix,part_nx,0,0);meta(L,"CFrame",0,0,0,cfmul);meta(L,"Color3",0,0,0,0);meta(L,"Workspace",ws_ix,0,0,0);meta(L,"Camera",0,cam_nx,0,0);meta(L,"Signal",sig_ix,0,sig_nc,0);meta(L,"RunService",rs_ix,0,0,0);meta(L,"Game",0,0,g_nc,0);meta(L,"Random",0,0,rng_nc,0);
 lib(L,"Instance",{{"new",inst_new}});lib(L,"Vector3",{{"new",v3new}});lib(L,"CFrame",{{"new",cfnew},{"Angles",cfang},{"lookAt",cflook}});lib(L,"Color3",{{"fromRGB",c3rgb},{"fromHSV",c3hsv}});lib(L,"Random",{{"new",rng_new}});
 mk<int>(L,TWS,"Workspace");lua_setglobal(L,"workspace");mk<int>(L,TGAME,"Game");lua_setglobal(L,"game");lua_pushinteger(L,count);lua_setglobal(L,"COUNT");
  if(luau_load(L,"=Scene",(const char*)BC,sizeof BC,0)||lua_pcall(L,0,0,0)){Serial.print("Script error: ");Serial.println(lua_tostring(L,-1));lua_close(L);return nullptr;}
  return L; }
void setup(){ __HAL_RCC_D2SRAM1_CLK_ENABLE(); __HAL_RCC_D2SRAM2_CLK_ENABLE(); __HAL_RCC_D2SRAM3_CLK_ENABLE();
  Serial.begin(115200); for(uint32_t t=millis();!Serial&&millis()-t<3000;)delay(10); Display.begin(); cam=ident({0,10,60}); }
void loop(){
  static const int counts[]={100,300,1000};
  for(int count:counts){
    used=peak=0; np=0; hb=LUA_NOREF; lua_State*L=start(count); if(!L){delay(3000);continue;}
    uint32_t ts=0,tr=0,tb=0; const int N=150; uint32_t last=micros(),whole=micros();
    for(int i=0;i<N;i++){ uint32_t a=micros(); lua_getref(L,hb); lua_pushnumber(L,(a-last)*1e-6); last=a;
      if(lua_pcall(L,1,0,0)){Serial.print("Script error: ");Serial.println(lua_tostring(L,-1));break;} lua_gc(L,LUA_GCSTEP,8);
      uint32_t b=micros(); render(); uint32_t c=micros(); show(); uint32_t d=micros(); ts+=b-a; tr+=c-b; tb+=d-c; }
    whole=micros()-whole;
    Serial.print(count);Serial.print(" parts: ");Serial.print(N*1e6f/whole,1);Serial.print(" fps | script ");Serial.print(ts/1000.0f/N,2);Serial.print(" ms, 3D ");Serial.print(tr/1000.0f/N,2);Serial.print(" ms, to screen ");Serial.print(tb/1000.0f/N,2);Serial.print(" ms (includes waiting for the display) | Luau peak ");Serial.print((unsigned)(peak/1024));Serial.println(" KB");
    lua_close(L); for(int i=0;i<np;i++)SDRAM.free(parts[i]); np=0; } }
