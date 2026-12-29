#include "lua.h"
#include "lualib.h"
#include "Luau/Compiler.h"
#include <cstdio>
#include <string>
#include <malloc.h>
extern "C" size_t heap_peak(void);
static size_t used=0,peak=0;
static void* al(void*,void*p,size_t o,size_t n){ used+=n-o; if(used>peak)peak=used; if(!n){free(p);return nullptr;} return realloc(p,n);}
static int pr(lua_State*L){int n=lua_gettop(L);for(int i=1;i<=n;i++){printf("%s%s",i>1?"\t":"",luaL_tolstring(L,i,nullptr));lua_pop(L,1);}printf("\n");return 0;}
static const char*src=R"LUA(
--!strict
type Part = {Name:string, Position:vector, Anchored:boolean}
local parts: {Part} = {}
for i=1,500 do table.insert(parts,{Name=`Part{i}`,Position=vector.create(i,i*2,0),Anchored=i%2==0}) end
local sum=vector.zero
for _,p in parts do if not p.Anchored then sum+=p.Position end end
print("Hello from Luau on a Cortex-M7", #parts, sum)
local co=coroutine.wrap(function() for i=1,3 do coroutine.yield(i) end end)
print(co(),co(),co())
local function fib(n:number):number return if n<2 then n else fib(n-1)+fib(n-2) end
print("fib(20) =",fib(20))
)LUA";
int main(){
  size_t h0=mallinfo().uordblks;
  lua_State*L=lua_newstate(al,nullptr); luaL_openlibs(L); lua_pushcfunction(L,pr,"print"); lua_setglobal(L,"print");
  printf("Luau started, using %u bytes\n",(unsigned)used); luaL_sandbox(L);
  size_t c0=heap_peak(); std::string bc=Luau::compile(src); printf("compiled on chip: %u bytes of bytecode, heap so far %u\n",(unsigned)bc.size(),(unsigned)heap_peak());
  if(luau_load(L,"=t",bc.data(),bc.size(),0)||lua_pcall(L,0,0,0)) printf("ERR %s\n",lua_tostring(L,-1));
  printf("script memory peak %u bytes\n",(unsigned)peak); return 0; }
