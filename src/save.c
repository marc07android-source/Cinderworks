#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdlib.h>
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

/* The maps and limits of versions 1-3. */
#define OLD_MW 96
#define OLD_MH 80
#define OLD_MAXB 700
#define OLD_MAXW 1500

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
  Pipe pipe[OLD_MH][OLD_MW];
  uint16_t bmap[OLD_MH][OLD_MW];
  Building b[OLD_MAXB];
  int nwires;
  Wire wire[OLD_MAXW];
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
  Pipe pipe[OLD_MH][OLD_MW];
  uint16_t bmap[OLD_MH][OLD_MW];
  Building b[OLD_MAXB];
  int nwires;
  Wire wire[OLD_MAXW];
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

/* The third release's layout (before bigger maps, adjustable limits and sandbox). */
#define V3_BUILDINGS (B_BOTTLER+1)
typedef struct {
  double money, earned;
  float rp, time, pollution;
  uint32_t researched;
  int inv[V3_BUILDINGS];
  int inv_pipe, inv_junction, inv_bridge;
  int sold[I_COUNT];
  int goal, land, autowire;
  int cam_x, cam_y, zoom;
  Pipe pipe[OLD_MH][OLD_MW];
  uint16_t bmap[OLD_MH][OLD_MW];
  Building b[OLD_MAXB];
  int nwires;
  Wire wire[OLD_MAXW];
  double saved_at;
  int weather;
  float weather_left;
  uint32_t rng;
  float fallout;
  int hist_cur, hist_filled;
  float hist_t, hist_cap;
  float hist_money[HIST_N], hist_rp[HIST_N];
  uint16_t hist_sold[HIST_N][I_COUNT];
  int meltdowns;
  float last_target;
} WorldV3;

/* ---- version 4: sectioned, variable length. Counts of buildings and items are stored so
   that appending new ones later does not break old saves. ---- */
#define META_MAGIC 0x344d5743u /* CWM4 */
typedef struct {
  uint32_t magic;
  char name[24];
  int32_t mode, land;
  double played, money, saved_at;
} MetaV4;
typedef struct {
  double money, earned;
  float rp, time, pollution;
  uint32_t researched;
  int32_t inv_pipe, inv_junction, inv_bridge;
  int32_t goal, land, autowire, cam_x, cam_y, zoom;
  double saved_at;
  int32_t weather; float weather_left; uint32_t rng; float fallout;
  int32_t hist_cur, hist_filled; float hist_t, hist_cap;
  int32_t meltdowns; float last_target;
  int32_t mode, lim_b, lim_w, lim_off, lim_rsp, built_total;
  double play_time, offline_time, power_total, items_total;
  int32_t n_b, n_i, mw, mh;       /* counts used when this was written */
} CoreV4;
typedef struct { uint32_t idx; Pipe p; } PipeRec;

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


/* ---- helpers ---- */
static uint32_t fnv(uint32_t h,const void *p,size_t n){
  const uint8_t *b=p; size_t i;
  for(i=0;i<n;i++){ h^=b[i]; h*=16777619u; }
  return h;
}
static uint32_t checksum(const void *p,size_t n){ return fnv(2166136261u,p,n); }
typedef struct { FILE *f; uint32_t sum; size_t n; int ok; } Out;
static void put(Out *o,const void *p,size_t n){
  if(!o->ok||!n) return;
  if(fwrite(p,1,n,o->f)!=n){ o->ok=0; return; }
  o->sum=fnv(o->sum,p,n); o->n+=n;
}
typedef struct { FILE *f; uint32_t sum; size_t left; int ok; } In;
static int get(In *in,void *p,size_t n){
  if(!in->ok) return 0;
  if(!n) return 1;
  if(n>in->left || fread(p,1,n,in->f)!=n){ in->ok=0; return 0; }
  in->sum=fnv(in->sum,p,n); in->left-=n; return 1;
}

/* written to a temp file first so a power cut cannot eat the old save */
static int keep_stamp;
int save_game(const char *path){
  Header h={MAGIC,4,0,0};
  char tmp[300]; FILE *f; Out o; MetaV4 m; CoreV4 c; int i,x,y,ok;
  uint32_t u;
  snprintf(tmp,sizeof(tmp),"%s.tmp",path);
  if(!keep_stamp) W.saved_at=wall_clock();
  f=fopen(tmp,"wb"); if(!f) return 0;
  if(fwrite(&h,sizeof(h),1,f)!=1){ fclose(f); remove(tmp); return 0; }
  o.f=f; o.sum=2166136261u; o.n=0; o.ok=1;
  memset(&m,0,sizeof(m)); m.magic=META_MAGIC; memcpy(m.name,W.name,sizeof(m.name)); m.name[sizeof(m.name)-1]=0;
  m.mode=W.mode; m.land=W.land; m.played=W.play_time+W.offline_time; m.money=W.money; m.saved_at=W.saved_at;
  put(&o,&m,sizeof(m));
  memset(&c,0,sizeof(c));
  c.money=W.money; c.earned=W.earned; c.rp=W.rp; c.time=W.time; c.pollution=W.pollution; c.researched=W.researched;
  c.inv_pipe=W.inv_pipe; c.inv_junction=W.inv_junction; c.inv_bridge=W.inv_bridge;
  c.goal=W.goal; c.land=W.land; c.autowire=W.autowire; c.cam_x=W.cam_x; c.cam_y=W.cam_y; c.zoom=W.zoom;
  c.saved_at=W.saved_at; c.weather=W.weather; c.weather_left=W.weather_left; c.rng=W.rng; c.fallout=W.fallout;
  c.hist_cur=W.hist_cur; c.hist_filled=W.hist_filled; c.hist_t=W.hist_t; c.hist_cap=W.hist_cap;
  c.meltdowns=W.meltdowns; c.last_target=W.last_target;
  c.mode=W.mode; c.lim_b=W.lim_b; c.lim_w=W.lim_w; c.lim_off=W.lim_off; c.lim_rsp=W.lim_rsp; c.built_total=W.built_total;
  c.play_time=W.play_time; c.offline_time=W.offline_time; c.power_total=W.power_total; c.items_total=W.items_total;
  c.n_b=B_COUNT; c.n_i=I_COUNT; c.mw=MW; c.mh=MH;
  put(&o,&c,sizeof(c));
  put(&o,W.inv,sizeof(int)*B_COUNT);
  put(&o,W.sold,sizeof(int)*I_COUNT);
  put(&o,W.hist_money,sizeof(W.hist_money)); put(&o,W.hist_rp,sizeof(W.hist_rp));
  put(&o,W.hist_sold,sizeof(uint16_t)*HIST_N*I_COUNT);
  /* pipes: only the occupied tiles */
  u=0; for(y=0;y<MH;y++) for(x=0;x<MW;x++) if(W.pipe[y][x].type) u++;
  put(&o,&u,sizeof(u));
  for(y=0;y<MH;y++) for(x=0;x<MW;x++) if(W.pipe[y][x].type){ PipeRec r; r.idx=(uint32_t)(y*MW+x); r.p=W.pipe[y][x]; put(&o,&r,sizeof(r)); }
  u=(uint32_t)W.bhi; put(&o,&u,sizeof(u)); put(&o,W.b,sizeof(Building)*(size_t)W.bhi);
  u=(uint32_t)W.nwires; put(&o,&u,sizeof(u)); put(&o,W.wire,sizeof(Wire)*(size_t)W.nwires);
  ok=o.ok;
  if(ok){ h.size=(uint32_t)o.n; h.sum=o.sum; ok=fseek(f,0,SEEK_SET)==0 && fwrite(&h,sizeof(h),1,f)==1 && fseek(f,0,SEEK_END)==0; }
  if(ok){
    PinBlock pb; memset(&pb,0,sizeof(pb));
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

int save_game_keep_clock(const char *path){ int r; keep_stamp=1; r=save_game(path); keep_stamp=0; return r; }
size_t save_v2_size(void){ return sizeof(WorldV2); } /* for the upgrade test */
static union { WorldV3 v3; WorldV2 v2; WorldV1 v1; } scratch;

/* reads the trailing pin and plan blocks, if the file has them */
static void read_blocks(FILE *f){
  pin_have=0; plan_have=0;
  if(fread(&pin_in,sizeof(pin_in),1,f)==1 && pin_in.magic==PIN_MAGIC && pin_in.sum==checksum(&pin_in,offsetof(PinBlock,sum))){
    pin_have=1;
    if(fread(&plan_in,sizeof(plan_in),1,f)==1 && plan_in.magic==PLAN_MAGIC && plan_in.sum==checksum(&plan_in,offsetof(PlanBlock,sum))) plan_have=1;
  }
}

/* ---- a version 4 file, parsed completely before anything of the live world is touched ---- */
static int read_v4(FILE *f,const Header *h){
  In in; MetaV4 m; CoreV4 c; int *inv=NULL,*sold=NULL; uint16_t *hs=NULL; PipeRec *pr=NULL; Building *bb=NULL; Wire *ww=NULL;
  uint32_t np=0,nb=0,nw=0,i; int ok=0, k;
  float hm[HIST_N], hr[HIST_N];
  in.f=f; in.sum=2166136261u; in.left=h->size; in.ok=1;
  if(!get(&in,&m,sizeof(m))||m.magic!=META_MAGIC||!get(&in,&c,sizeof(c))) goto done;
  if(c.n_b<=0||c.n_b>1000||c.n_i<=0||c.n_i>1000||c.mw<=0||c.mw>MW||c.mh<=0||c.mh>MH) goto done;
  if(c.lim_b<DEF_MAXB||c.lim_b>ABS_MAXB||c.lim_w<DEF_MAXW||c.lim_w>ABS_MAXW) goto done;
  inv=malloc(sizeof(int)*c.n_b); sold=malloc(sizeof(int)*c.n_i); hs=malloc(sizeof(uint16_t)*HIST_N*(size_t)c.n_i);
  if(!inv||!sold||!hs) goto done;
  if(!get(&in,inv,sizeof(int)*c.n_b)||!get(&in,sold,sizeof(int)*c.n_i)||!get(&in,hm,sizeof(hm))||!get(&in,hr,sizeof(hr))||!get(&in,hs,sizeof(uint16_t)*HIST_N*(size_t)c.n_i)) goto done;
  if(!get(&in,&np,sizeof(np))||np>(uint32_t)(c.mw*c.mh)) goto done;
  pr=malloc(sizeof(PipeRec)*(np+1)); if(!pr||!get(&in,pr,sizeof(PipeRec)*np)) goto done;
  if(!get(&in,&nb,sizeof(nb))||nb>(uint32_t)c.lim_b) goto done;
  bb=malloc(sizeof(Building)*(nb+1)); if(!bb||!get(&in,bb,sizeof(Building)*nb)) goto done;
  if(!get(&in,&nw,sizeof(nw))||nw>(uint32_t)c.lim_w) goto done;
  ww=malloc(sizeof(Wire)*(nw+1)); if(!ww||!get(&in,ww,sizeof(Wire)*nw)) goto done;
  if(!in.ok||in.left!=0||in.sum!=h->sum) goto done;
  for(i=0;i<np;i++) if(pr[i].idx>=(uint32_t)(c.mw*c.mh)||pr[i].p.type>P_BRIDGE) goto done;
  for(i=0;i<nb;i++) if(bb[i].type>=B_COUNT||bb[i].x>=MW||bb[i].y>=MH) goto done;
  { uint32_t keep=0; /* wires to nothing are dropped, not fatal */
    for(i=0;i<nw;i++) if(ww[i].a<nb && ww[i].b<nb && bb[ww[i].a].type && bb[ww[i].b].type) ww[keep++]=ww[i];
    nw=keep; }
  /* valid: commit */
  sim_new();
  if(!world_set_limits(c.lim_b,c.lim_w)){ ok=-1; goto done; }
  W.money=c.money; W.earned=c.earned; W.rp=c.rp; W.time=c.time; W.pollution=c.pollution; W.researched=c.researched;
  W.inv_pipe=c.inv_pipe; W.inv_junction=c.inv_junction; W.inv_bridge=c.inv_bridge;
  W.goal=c.goal; W.land=c.land; W.autowire=c.autowire; W.cam_x=c.cam_x; W.cam_y=c.cam_y; W.zoom=c.zoom;
  W.saved_at=c.saved_at; W.weather=c.weather; W.weather_left=c.weather_left; W.rng=c.rng; W.fallout=c.fallout;
  W.hist_cur=c.hist_cur; W.hist_filled=c.hist_filled; W.hist_t=c.hist_t; W.hist_cap=c.hist_cap;
  W.meltdowns=c.meltdowns; W.last_target=c.last_target;
  W.mode=c.mode; W.lim_off=c.lim_off; W.lim_rsp=c.lim_rsp; W.built_total=c.built_total;
  W.play_time=c.play_time; W.offline_time=c.offline_time; W.power_total=c.power_total; W.items_total=c.items_total;
  memcpy(W.name,m.name,sizeof(W.name)); W.name[sizeof(W.name)-1]=0;
  for(k=0;k<c.n_b && k<B_COUNT;k++) W.inv[k]=inv[k];
  for(k=0;k<c.n_i && k<I_COUNT;k++) W.sold[k]=sold[k];
  memcpy(W.hist_money,hm,sizeof(hm)); memcpy(W.hist_rp,hr,sizeof(hr));
  for(i=0;i<HIST_N;i++) for(k=0;k<c.n_i && k<I_COUNT;k++) W.hist_sold[i][k]=hs[i*(size_t)c.n_i+k];
  for(i=0;i<np;i++) W.pipe[pr[i].idx/c.mw][pr[i].idx%c.mw]=pr[i].p;
  memcpy(W.b,bb,sizeof(Building)*nb);
  memcpy(W.wire,ww,sizeof(Wire)*nw); W.nwires=(int)nw;
  world_recount();
  /* neighbours-per-building counters are derived data: rebuild them */
  for(i=0;i<nb;i++) W.b[i].nwire=0;
  for(i=0;i<nw;i++){ if(W.b[ww[i].a].nwire<255) W.b[ww[i].a].nwire++; if(W.b[ww[i].b].nwire<255) W.b[ww[i].b].nwire++; }
  ok=1;
done:
  free(inv); free(sold); free(hs); free(pr); free(bb); free(ww);
  return ok;
}

/* ---- older layouts: same coordinates, the map is just larger ---- */
static void adopt_old(const Pipe (*pipe)[OLD_MW],const Building *b,int nwires,const Wire *w){
  int ox=0, oy=0, x,y,i; /* old maps keep their coordinates: the land grows right and down */
  for(y=0;y<OLD_MH;y++) for(x=0;x<OLD_MW;x++) W.pipe[y+oy][x+ox]=pipe[y][x];
  memcpy(W.b,b,sizeof(Building)*OLD_MAXB);
  for(i=0;i<OLD_MAXB;i++) if(W.b[i].type){ W.b[i].x+=ox; W.b[i].y+=oy; }
  if(nwires<0||nwires>OLD_MAXW) nwires=0;
  memcpy(W.wire,w,sizeof(Wire)*nwires); W.nwires=nwires;
  W.cam_x+=ox; W.cam_y+=oy;
  world_recount();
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
  adopt_old(o->pipe,o->b,o->nwires,o->wire);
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
  W.saved_at=o->saved_at; W.weather=o->weather; W.weather_left=o->weather_left; W.rng=o->rng; W.fallout=o->fallout;
  W.hist_cur=o->hist_cur; W.hist_filled=o->hist_filled; W.hist_t=o->hist_t; W.hist_cap=o->hist_cap;
  memcpy(W.hist_money,o->hist_money,sizeof(o->hist_money));
  memcpy(W.hist_rp,o->hist_rp,sizeof(o->hist_rp));
  for(i=0;i<HIST_N;i++) memcpy(W.hist_sold[i],o->hist_sold[i],sizeof(o->hist_sold[i]));
  W.meltdowns=o->meltdowns; W.last_target=o->last_target;
  adopt_old(o->pipe,o->b,o->nwires,o->wire);
}
static void upgrade_v3(const WorldV3 *o){
  int i;
  sim_new();
  W.money=o->money; W.earned=o->earned; W.rp=o->rp; W.time=o->time; W.pollution=o->pollution;
  W.researched=o->researched;
  memcpy(W.inv,o->inv,sizeof(o->inv));
  W.inv_pipe=o->inv_pipe; W.inv_junction=o->inv_junction; W.inv_bridge=o->inv_bridge;
  memcpy(W.sold,o->sold,sizeof(o->sold));
  W.goal=o->goal; W.land=o->land; W.autowire=o->autowire;
  W.cam_x=o->cam_x; W.cam_y=o->cam_y; W.zoom=o->zoom;
  W.saved_at=o->saved_at; W.weather=o->weather; W.weather_left=o->weather_left; W.rng=o->rng; W.fallout=o->fallout;
  W.hist_cur=o->hist_cur; W.hist_filled=o->hist_filled; W.hist_t=o->hist_t; W.hist_cap=o->hist_cap;
  memcpy(W.hist_money,o->hist_money,sizeof(o->hist_money));
  memcpy(W.hist_rp,o->hist_rp,sizeof(o->hist_rp));
  for(i=0;i<HIST_N;i++) memcpy(W.hist_sold[i],o->hist_sold[i],sizeof(o->hist_sold[i]));
  W.meltdowns=o->meltdowns; W.last_target=o->last_target;
  adopt_old(o->pipe,o->b,o->nwires,o->wire);
}

/* returns the version loaded (0 = nothing usable). The world is replaced only for a valid file. */
static int read_file(const char *path){
  Header h; FILE *f=fopen(path,"rb"); int ver=0;
  if(!f) return 0;
  if(fread(&h,sizeof(h),1,f)==1 && h.magic==MAGIC){
    if(h.version==4){
      int r=read_v4(f,&h);
      if(r>0){ ver=4; read_blocks(f); }
    } else if(((h.version==3 && h.size==sizeof(WorldV3)) || (h.version==2 && h.size==sizeof(WorldV2)) || (h.version==1 && h.size==sizeof(WorldV1))) &&
       fread(&scratch,h.size,1,f)==1 && checksum(&scratch,h.size)==h.sum){
      read_blocks(f);
      ver=h.version;
      if(ver==1){ static WorldV1 o1; memcpy(&o1,&scratch.v1,sizeof(o1)); upgrade_v1(&o1); }
      else if(ver==2){ static WorldV2 o2; memcpy(&o2,&scratch.v2,sizeof(o2)); upgrade_v2(&o2); }
      else { static WorldV3 o3; memcpy(&o3,&scratch.v3,sizeof(o3)); upgrade_v3(&o3); }
      snprintf(W.name,sizeof(W.name),"World");
    }
  }
  fclose(f);
  return ver;
}
int load_game(const char *path){
  char tmp[300]; int ver;
  snprintf(tmp,sizeof(tmp),"%s.tmp",path);
  ver=read_file(path);
  if(!ver) ver=read_file(tmp);
  if(!ver) return 0;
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
  return ver<4?2:1;
}
int save_exists(const char *path){
  char tmp[300]; FILE *f;
  snprintf(tmp,sizeof(tmp),"%s.tmp",path);
  f=fopen(path,"rb"); if(!f) f=fopen(tmp,"rb");
  if(!f) return 0;
  fclose(f); return 1;
}

/* ---- several worlds: slot 0 is the original file name, the others get a suffix ---- */
const char *slot_path(const char *base,int slot,char *out,size_t n){
  if(slot<=0) snprintf(out,n,"%s",base); else snprintf(out,n,"%s.w%d",base,slot);
  return out;
}
void save_delete(const char *path){
  char tmp[300]; snprintf(tmp,sizeof(tmp),"%s.tmp",path);
  remove(path); remove(tmp);
}
/* name, mode and play time without loading the world */
int save_peek(const char *path,SaveInfo *si){
  Header h; FILE *f; char tmp[300];
  memset(si,0,sizeof(*si));
  f=fopen(path,"rb");
  if(!f){ snprintf(tmp,sizeof(tmp),"%s.tmp",path); f=fopen(tmp,"rb"); }
  if(!f) return 0;
  si->exists=1;
  if(fread(&h,sizeof(h),1,f)==1 && h.magic==MAGIC){
    if(h.version==4 && h.size>=sizeof(MetaV4)){
      MetaV4 m;
      if(fread(&m,sizeof(m),1,f)==1 && m.magic==META_MAGIC){
        si->valid=1; memcpy(si->name,m.name,sizeof(si->name)); si->name[sizeof(si->name)-1]=0;
        si->mode=m.mode; si->land=m.land; si->played=m.played; si->money=m.money; si->saved_at=m.saved_at;
      }
    } else if(h.version>=1 && h.version<=3){
      double money=0;
      if(fread(&money,sizeof(money),1,f)==1){ si->valid=1; snprintf(si->name,sizeof(si->name),"World"); si->money=money; }
    }
  }
  fclose(f);
  return si->valid;
}
