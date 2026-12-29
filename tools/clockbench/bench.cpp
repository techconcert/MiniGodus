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
// The redraw of one tick while the shaman walks and the camera stands still: average and worst of 300 such ticks. "whole strips" draws every
// marked strip over its whole width (what r9 did), "blocks" only the marked blocks, run by run as firmware/main.cpp does.
// -DBENCH_R9 measures a tree without gc_dirty_cols (only the first line).
static void walk(int blocks){
  uint32_t sum=0,worst=0;int n=0,px=gc_query(GQ_Q_SHAMAN_X),py=gc_query(GQ_Q_SHAMAN_Y),cx=gc_query(GQ_Q_CAM_X),cy=gc_query(GQ_Q_CAM_Y);
  for(int t=0;t<200000&&n<300;t++){
    if(t%30==29){int m=11*60+t/30%600;gc_set_clock(m/60,m%60,1);}
    if(t%900==0){gc_debug(GQ_DBG_WOOD,500);gc_debug(GQ_DBG_FAITH,900);}
    gc_clear_dirty();gc_tick(33);
    int x=gc_query(GQ_Q_SHAMAN_X),y=gc_query(GQ_Q_SHAMAN_Y),a=gc_query(GQ_Q_CAM_X),b=gc_query(GQ_Q_CAM_Y);
    int use=(x!=px||y!=py)&&a==cx&&b==cy;px=x;py=y;cx=a;cy=b;
    if(!use)continue;
    uint32_t mask=gc_dirty_mask(),c0=cc();
#ifndef BENCH_R9
    if(blocks){
      uint32_t todo[15];for(int k=0;k<15;k++)todo[k]=(mask&(1u<<k))?gc_dirty_cols(k):0;
      for(int k=1;k<14;k++)while(todo[k]){          // as the drawing loop of firmware/main.cpp
        int i=0;while(!((todo[k]>>i)&1))i++;
        int e=i+1;while((todo[k]>>e)&3)e++;
        uint32_t span=((1u<<(e-i))-1)<<i,near=(((1u<<(e-i+4))-1)<<i)>>2;
        for(int r=k;r<14;r++){
          uint32_t c=todo[r]&near,gap=span&~c;
          if((c&~span)||(gap&(gap>>1))||!((c>>i)&(c>>(e-1))&1))break;
          gc_render_part(r,strip,i*24,e*24);todo[r]&=~span;
        }
      }
    }else
#endif
      for(int s=1;s<14;s++)if(mask&(1u<<s))gc_render_strip(s,strip);
    uint32_t d=cc()-c0;sum+=d;n++;if(d>worst)worst=d;
  }
  num("  ticks ",n);if(n){num("  average ",sum/n);num("  worst ",worst);}
}
static void walks(uint32_t seed){
  for(int blocks=0;blocks<2;blocks++){
#ifdef BENCH_R9
    if(blocks)break;
#endif
    gc_init(GC_SCENE_VILLAGE,seed,1);gc_set_depth(40);gc_set_clock(11,0,1);gc_debug(GQ_DBG_ADD_VILLAGERS,24);
    for(int m=0;m<9;m++){gc_debug(GQ_DBG_WOOD,500);gc_debug(GQ_DBG_FAITH,900);for(int i=0;i<40;i++)gc_tick(250);}
    num(blocks?"walk, still camera, blocks ":"walk, still camera, whole strips ",seed);walk(blocks);
  }
}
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
  for(int k=0;k<3;k++)walks(seeds[k]);
}
