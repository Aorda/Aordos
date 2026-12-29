#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <sys/stat.h>
extern uint32_t _sidata[],_sdata[],_edata[],_sbss[],_ebss[],_estack[]; extern char _heap0[],_heap1[]; extern void (*__init_array_start[])(void),(*__init_array_end[])(void);
int main(void); void _exit(int);
static int sh(int op,void*a){register int r0 __asm("r0")=op;register void*r1 __asm("r1")=a;__asm volatile("bkpt 0xAB":"+r"(r0):"r"(r1):"memory");return r0;}
void Reset_Handler(void){ *(volatile uint32_t*)0xE000ED88|=(0xF<<20); __asm("dsb;isb"); memcpy(_sdata,_sidata,(char*)_edata-(char*)_sdata); memset(_sbss,0,(char*)_ebss-(char*)_sbss); for(void(**f)(void)=__init_array_start;f<__init_array_end;f++)(*f)(); _exit(main()); }
void Fault(void){ sh(4,"FAULT\n"); _exit(1); }
__attribute__((section(".vec"),used)) const void*vec[16]={_estack,Reset_Handler,Fault,Fault,Fault,Fault,Fault,0,0,0,0,Fault,Fault,0,Fault,Fault};
static char*brk_=0; size_t heap_peak(void){return brk_?brk_-_heap0:0;}
void*_sbrk(ptrdiff_t n){ if(!brk_)brk_=_heap0; if((uintptr_t)brk_+n>(uintptr_t)_heap1){errno=ENOMEM;return (void*)-1;} char*p=brk_; brk_+=n; return p;}
int _write(int fd,const char*b,int n){ int a[3]={1,(int)b,n}; static int h=-1; if(h<0){int o[3]={(int)":tt",4,3}; h=sh(1,o);} int w[3]={h,(int)b,n}; sh(5,w); return n;}
void _exit(int c){ int a[2]={0x20026,c}; sh(0x20,a); sh(0x18,(void*)0x20026); for(;;);} 
int _read(int f,char*b,int n){return 0;} int _close(int f){return -1;} int _lseek(int f,int o,int w){return 0;} int _fstat(int f,struct stat*s){s->st_mode=S_IFCHR;return 0;} int _isatty(int f){return 1;} int _getpid(void){return 1;} int _kill(int p,int s){return -1;}
int _gettimeofday(void*t,void*z){return 0;} int _open(const char*p,int f,int m){return -1;} void _init(void){} void _fini(void){} 
int clock_gettime(int c,void*t){return 0;}
void*__dso_handle=0; int _times(void*b){return 0;} 
int semi(int op,void*a){return sh(op,a);}
