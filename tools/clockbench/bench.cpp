#include "gamecore.h"
#include "gq_types.h"
extern "C" void sim_write(const char*, int);
extern "C" void* memcpy(void*d,const void*s,unsigned n){char*a=(char*)d;const char*b=(const char*)s;while(n--)*a++=*b++;return d;}
extern "C" void* memset(void*d,int v,unsigned n){char*a=(char*)d;while(n--)*a++=(char)v;return d;}
extern "C" int memcmp(const void*d,const void*s,unsigned n){const unsigned char*a=(const unsigned char*)d,*b=(const unsigned char*)s;for(;n--;a++,b++)if(*a!=*b)return *a-*b;return 0;}
static inline uint32_t cc(){uint32_t v;asm volatile("rsr %0, ccount":"=a"(v));return v;}
static void num(const char*t,uint32_t v){static char b[80];int n=0;while(t[n]){b[n]=t[n];n++;}char q[12];int k=0;do q[k++]='0'+v%10;while(v/=10);while(k)b[n++]=q[--k];b[n++]='\n';sim_write(b,n);}
static uint16_t strip[240*16] __attribute__((aligned(4)));
static uint32_t frame(){uint32_t a=cc();for(int s=1;s<14;s++)gc_render_strip(s,strip);return cc()-a;}
// the map strips out of order: none can take over rows of the one above, as when the clock redraws single dirty strips
static uint32_t lone(){uint32_t a=cc();for(int s=1;s<14;s+=2)gc_render_strip(s,strip);for(int s=2;s<14;s+=2)gc_render_strip(s,strip);return cc()-a;}
// one display step: the worst of 30 ticks of 33 ms (most include the signature of all strips)
static uint32_t tick(){uint32_t w=0;for(int i=0;i<30;i++){uint32_t a=cc();gc_tick(33);uint32_t d=cc()-a;if(d>w)w=d;}return w;}
int main(){
  uint32_t a=cc();for(volatile int i=0;i<1000;i++);num("loop1000 cc ",cc()-a);
  static const uint32_t seeds[3]={11,41,21};
  for(int k=0;k<3;k++){
    gc_init(GC_SCENE_VILLAGE,seeds[k],1);gc_set_depth(40);gc_set_clock(11,0,1);gc_debug(GQ_DBG_ADD_VILLAGERS,24);
    for(int m=0;m<9;m++){gc_debug(GQ_DBG_WOOD,500);gc_debug(GQ_DBG_FAITH,900);for(int i=0;i<40;i++)gc_tick(250);}
    num("day   ",frame());
    num("lone strips ",lone());
    num("tick  ",tick());
    gc_set_clock(23,0,1);gc_tick(100);
    num("night ",frame());
  }
}
