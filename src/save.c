#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stddef.h>
#include <time.h>
#ifdef __PSP__
#include <psprtc.h>
#endif
#include "sim.h"
#include "save.h"
#include "planner.h"

#define MAGIC 0x31575243u /* CRW1 */
typedef struct { uint32_t magic, version, size, sum; } Header;

/* The first release's save layout. Counts are frozen: do not use the enums. */
#define V1_BUILDINGS 37
#define V1_ITEMS 46
typedef struct {
  double money, earned;
  float rp, time, pollution;
  uint32_t researched;
  int inv[V1_BUILDINGS];
  int inv_pipe, inv_junction, inv_bridge;
  int sold[V1_ITEMS];
  int goal, land, autowire;
  int cam_x, cam_y, zoom;
  Pipe pipe[MH][MW];
  uint16_t bmap[MH][MW];
  Building b[MAXB];
  int nwires;
  Wire wire[MAXW];
} WorldV1;

/* The second release's layout (before the oil refinery and planner update).
   Counts are frozen so saves from that version still load. */
#define V2_BUILDINGS 56
#define V2_ITEMS 78
typedef struct {
  double money, earned;
  float rp, time, pollution;
  uint32_t researched;
  int inv[V2_BUILDINGS];
  int inv_pipe, inv_junction, inv_bridge;
  int sold[V2_ITEMS];
  int goal, land, autowire;
  int cam_x, cam_y, zoom;
  Pipe pipe[MH][MW];
  uint16_t bmap[MH][MW];
  Building b[MAXB];
  int nwires;
  Wire wire[MAXW];
  double saved_at;
  int weather;
  float weather_left;
  uint32_t rng;
  float fallout;
  int hist_cur, hist_filled;
  float hist_t, hist_cap;
  float hist_money[HIST_N], hist_rp[HIST_N];
  uint16_t hist_sold[HIST_N][V2_ITEMS];
  int meltdowns;
  float last_target;
} WorldV2;

/* pinned recipes ride after the world, so older saves and older builds both still work */
#define PIN_MAGIC 0x314e4950u /* PIN1 */
typedef struct { uint32_t magic; int32_t n, shown, pin[MAXPIN]; uint32_t sum; } PinBlock;
static PinBlock pin_in; static int pin_have;
/* the planner diagram rides after the pins */
#define PLAN_MAGIC 0x314e4c50u /* PLN1 */
typedef struct { uint32_t magic; PlanDoc doc; uint32_t sum; } PlanBlock;
static PlanBlock plan_in; static int plan_have;

double clock_skew;
#ifdef __PSP__
/* the PSP's real-time clock keeps running with the console switched off; ask it
   directly instead of trusting the C library's time() */
double wall_clock(void){
  u64 t; u32 res=sceRtcGetTickResolution();
  if(!res) res=1000000;
  if(sceRtcGetCurrentTick(&t)<0) return (double)time(NULL)+clock_skew;
  return (double)(t/res)-62135596800.0+clock_skew;   /* ticks count from year 0001; Unix time from 1970 */
}
#else
double wall_clock(void){ return (double)time(NULL)+clock_skew; }
#endif

static uint32_t checksum(const void *p,size_t n){
  const uint8_t *b=p; uint32_t h=2166136261u; size_t i;
  for(i=0;i<n;i++){ h^=b[i]; h*=16777619u; }
  return h;
}
/* written to a temp file first so a power cut cannot eat the old save */
int save_game(const char *path){
  Header h={MAGIC,3,sizeof(World),0};
  char tmp[300]; FILE *f; int ok;
  snprintf(tmp,sizeof(tmp),"%s.tmp",path);
  W.saved_at=wall_clock();
  h.sum=checksum(&W,sizeof(W));
  f=fopen(tmp,"wb"); if(!f) return 0;
  ok=fwrite(&h,sizeof(h),1,f)==1 && fwrite(&W,sizeof(W),1,f)==1;
  if(ok){
    PinBlock pb; int i; memset(&pb,0,sizeof(pb));
    pb.magic=PIN_MAGIC; pb.n=npins; pb.shown=pins_shown;
    for(i=0;i<npins;i++) pb.pin[i]=PINS[i];
    pb.sum=checksum(&pb,offsetof(PinBlock,sum));
    ok=fwrite(&pb,sizeof(pb),1,f)==1;
  }
  if(ok){
    PlanBlock lb; memset(&lb,0,sizeof(lb));
    lb.magic=PLAN_MAGIC; lb.doc=PLAN;
    lb.sum=checksum(&lb,offsetof(PlanBlock,sum));
    ok=fwrite(&lb,sizeof(lb),1,f)==1;
  }
  if(fclose(f)) ok=0;
  if(!ok){ remove(tmp); return 0; }
  remove(path);
  return rename(tmp,path)==0;
}

size_t save_v2_size(void){ return sizeof(WorldV2); } /* for the upgrade test */
static union { World v3; WorldV2 v2; WorldV1 v1; } scratch;

static int read_into(const char *path){
  Header h; FILE *f=fopen(path,"rb"); int ver=0;
  if(!f) return 0;
  if(fread(&h,sizeof(h),1,f)==1 && h.magic==MAGIC &&
     ((h.version==3 && h.size==sizeof(World)) || (h.version==2 && h.size==sizeof(WorldV2)) || (h.version==1 && h.size==sizeof(WorldV1))) &&
     fread(&scratch,h.size,1,f)==1 && checksum(&scratch,h.size)==h.sum){
    ver=h.version; pin_have=0; plan_have=0;
    if(fread(&pin_in,sizeof(pin_in),1,f)==1 && pin_in.magic==PIN_MAGIC && pin_in.sum==checksum(&pin_in,offsetof(PinBlock,sum))){
      pin_have=1;
      if(fread(&plan_in,sizeof(plan_in),1,f)==1 && plan_in.magic==PLAN_MAGIC && plan_in.sum==checksum(&plan_in,offsetof(PlanBlock,sum))) plan_have=1;
    }
  }
  fclose(f);
  return ver;
}
static void upgrade_v1(const WorldV1 *o){
  sim_new();
  W.money=o->money; W.earned=o->earned; W.rp=o->rp; W.time=o->time; W.pollution=o->pollution;
  W.last_target=o->pollution;
  W.researched=o->researched;
  memcpy(W.inv,o->inv,sizeof(o->inv));
  W.inv_pipe=o->inv_pipe; W.inv_junction=o->inv_junction; W.inv_bridge=o->inv_bridge;
  memcpy(W.sold,o->sold,sizeof(o->sold));
  W.goal=o->goal; W.land=o->land; W.autowire=o->autowire;
  W.cam_x=o->cam_x; W.cam_y=o->cam_y; W.zoom=o->zoom;
  memcpy(W.pipe,o->pipe,sizeof(o->pipe));
  memcpy(W.bmap,o->bmap,sizeof(o->bmap));
  memcpy(W.b,o->b,sizeof(o->b));
  W.nwires=o->nwires;
  memcpy(W.wire,o->wire,sizeof(o->wire));
}
static void upgrade_v2(const WorldV2 *o){
  int i;
  sim_new();
  W.money=o->money; W.earned=o->earned; W.rp=o->rp; W.time=o->time; W.pollution=o->pollution;
  W.researched=o->researched;
  memcpy(W.inv,o->inv,sizeof(o->inv));
  W.inv_pipe=o->inv_pipe; W.inv_junction=o->inv_junction; W.inv_bridge=o->inv_bridge;
  memcpy(W.sold,o->sold,sizeof(o->sold));
  W.goal=o->goal; W.land=o->land; W.autowire=o->autowire;
  W.cam_x=o->cam_x; W.cam_y=o->cam_y; W.zoom=o->zoom;
  memcpy(W.pipe,o->pipe,sizeof(o->pipe));
  memcpy(W.bmap,o->bmap,sizeof(o->bmap));
  memcpy(W.b,o->b,sizeof(o->b));
  W.nwires=o->nwires;
  memcpy(W.wire,o->wire,sizeof(o->wire));
  W.saved_at=o->saved_at; W.weather=o->weather; W.weather_left=o->weather_left; W.rng=o->rng; W.fallout=o->fallout;
  W.hist_cur=o->hist_cur; W.hist_filled=o->hist_filled; W.hist_t=o->hist_t; W.hist_cap=o->hist_cap;
  memcpy(W.hist_money,o->hist_money,sizeof(o->hist_money));
  memcpy(W.hist_rp,o->hist_rp,sizeof(o->hist_rp));
  for(i=0;i<HIST_N;i++) memcpy(W.hist_sold[i],o->hist_sold[i],sizeof(o->hist_sold[i]));
  W.meltdowns=o->meltdowns; W.last_target=o->last_target;
}
int load_game(const char *path){
  char tmp[300]; int ver;
  snprintf(tmp,sizeof(tmp),"%s.tmp",path);
  ver=read_into(path);
  if(!ver) ver=read_into(tmp);
  if(!ver) return 0;
  if(ver==1){
    static WorldV1 old; /* sim_new() must not touch the source */
    memcpy(&old,&scratch.v1,sizeof(old));
    upgrade_v1(&old);
  } else if(ver==2){
    static WorldV2 old2;
    memcpy(&old2,&scratch.v2,sizeof(old2));
    upgrade_v2(&old2);
  } else memcpy(&W,&scratch.v3,sizeof(W));
  sim_relink();
  pl_clear();
  if(plan_have && plan_in.doc.n>=0 && plan_in.doc.n<=PL_MAX){
    int i, ok=1;
    for(i=0;i<plan_in.doc.n;i++) if(plan_in.doc.nd[i].recipe<0||plan_in.doc.nd[i].recipe>=NRECIPES||!(plan_in.doc.nd[i].count>=0&&plan_in.doc.nd[i].count<=999)) ok=0;
    if(ok){ PLAN=plan_in.doc; if(PLAN.target>=PLAN.n||PLAN.target<-1) PLAN.target=-1; pl_solve(); }
  }
  npins=0; pins_shown=1;
  if(ver>=2 && pin_have){
    int i; pins_shown=pin_in.shown!=0;
    for(i=0;i<pin_in.n && i<MAXPIN;i++) if(pin_in.pin[i]>=0 && pin_in.pin[i]<NRECIPES && pin_find(pin_in.pin[i])<0) PINS[npins++]=pin_in.pin[i];
  }
  return ver<3?2:1;
}
int save_exists(const char *path){
  char tmp[300]; FILE *f;
  snprintf(tmp,sizeof(tmp),"%s.tmp",path);
  f=fopen(path,"rb"); if(!f) f=fopen(tmp,"rb");
  if(!f) return 0;
  fclose(f); return 1;
}
