#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stddef.h>
#include <time.h>
#include "sim.h"
#include "save.h"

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

/* pinned recipes ride after the world, so older saves and older builds both still work */
#define PIN_MAGIC 0x314e4950u /* PIN1 */
typedef struct { uint32_t magic; int32_t n, shown, pin[MAXPIN]; uint32_t sum; } PinBlock;
static PinBlock pin_in; static int pin_have;

double clock_skew;
double wall_clock(void){ return (double)time(NULL)+clock_skew; }

static uint32_t checksum(const void *p,size_t n){
  const uint8_t *b=p; uint32_t h=2166136261u; size_t i;
  for(i=0;i<n;i++){ h^=b[i]; h*=16777619u; }
  return h;
}
/* written to a temp file first so a power cut cannot eat the old save */
int save_game(const char *path){
  Header h={MAGIC,2,sizeof(World),0};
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
  if(fclose(f)) ok=0;
  if(!ok){ remove(tmp); return 0; }
  remove(path);
  return rename(tmp,path)==0;
}

static union { World v2; WorldV1 v1; } scratch;

static int read_into(const char *path){
  Header h; FILE *f=fopen(path,"rb"); int ver=0;
  if(!f) return 0;
  if(fread(&h,sizeof(h),1,f)==1 && h.magic==MAGIC &&
     ((h.version==2 && h.size==sizeof(World)) || (h.version==1 && h.size==sizeof(WorldV1))) &&
     fread(&scratch,h.size,1,f)==1 && checksum(&scratch,h.size)==h.sum){
    ver=h.version; pin_have=0;
    if(fread(&pin_in,sizeof(pin_in),1,f)==1 && pin_in.magic==PIN_MAGIC && pin_in.sum==checksum(&pin_in,offsetof(PinBlock,sum))) pin_have=1;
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
  } else memcpy(&W,&scratch.v2,sizeof(W));
  sim_relink();
  npins=0; pins_shown=1;
  if(ver==2 && pin_have){
    int i; pins_shown=pin_in.shown!=0;
    for(i=0;i<pin_in.n && i<MAXPIN;i++) if(pin_in.pin[i]>=0 && pin_in.pin[i]<NRECIPES && pin_find(pin_in.pin[i])<0) PINS[npins++]=pin_in.pin[i];
  }
  return ver==1?2:1;
}
int save_exists(const char *path){
  char tmp[300]; FILE *f;
  snprintf(tmp,sizeof(tmp),"%s.tmp",path);
  f=fopen(path,"rb"); if(!f) f=fopen(tmp,"rb");
  if(!f) return 0;
  fclose(f); return 1;
}
