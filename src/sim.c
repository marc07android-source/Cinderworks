#include <string.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "sim.h"

World W;
SimStats S;
const int DX[4]={1,0,-1,0}, DY[4]={0,1,0,-1};

static int *net;                 /* union-find root per building */
static uint8_t *netgen;          /* per root: does this network contain a generator */
static float *fa,*fb,*fc,*fd,*fe,*flow;  /* per-building scratch and last-tick power flow */
static int *tmpi;
static int scratch_cap;
static int net_dirty=1, order_dirty=1;
static uint16_t order[MW*MH];
static int norder;
static float income_acc, income_t;
static uint8_t split_face[B_COUNT];
static float ruin_x[16], ruin_y[16];

/* ---------------------------------------------------------------- pollution */
const TierDef TIERS[PT_COUNT]={
 /* name      from  price solar research tree farm */
 {"PRISTINE",  0,  1.05f, 1.10f, 1.10f, 1.25f},
 {"CLEAN",     5,  1.00f, 1.00f, 1.00f, 1.00f},
 {"HAZY",     20,  1.00f, 0.85f, 1.00f, 0.80f},
 {"SMOG",     40,  1.00f, 0.65f, 0.85f, 0.60f},
 {"TOXIC",    60,  1.00f, 0.40f, 0.70f, 0.35f},
 {"CRITICAL", 80,  1.00f, 0.20f, 0.50f, 0.00f},
};
const WeatherDef WEATHER[WX_COUNT]={
 /* name, effect, solar, wind, wash, price, truck speed */
 {"Clear",       "No effect.",                                       1.00f,1.00f,0,1.00f,1.0f},
 {"Cloudy",      "Solar -40%.",                                      0.60f,1.00f,0,1.00f,1.0f},
 {"Windy",       "Wind +35%. Blows away 3% pollution.",              1.00f,1.35f,3,1.00f,1.0f},
 {"Rain",        "Solar -45%, wind +10%. Washes out 5% pollution.",  0.55f,1.10f,5,1.00f,1.0f},
 {"Storm",       "Solar -70%, wind +60%. Washes out 6% pollution.",  0.30f,1.60f,6,1.00f,1.0f},
 {"Acid Rain",   "Solar -55%. Tree Farms stop. Needs 40% pollution.",0.45f,1.00f,2,1.00f,1.0f},
 {"Fog Monster", "Solar -75%, wind -50%, trucks half speed, prices -10%. Needs 80%.",0.25f,0.50f,0,0.90f,0.5f},
};
int pollution_tier(float p){
  int t=PT_COUNT-1; while(t>0 && p<TIERS[t].from) t--;
  return t;
}
Mods poll_mods(void){
  Mods m; const WeatherDef *wx=&WEATHER[W.weather>=0&&W.weather<WX_COUNT?W.weather:0];
  m.tier=pollution_tier(W.pollution);
  m.sale=(1.0f-0.005f*W.pollution)*TIERS[m.tier].price*wx->price;
  m.solar=TIERS[m.tier].solar*wx->solar;
  m.wind=wx->wind;
  m.research=TIERS[m.tier].research;
  m.farm=W.weather==WX_ACID?0:TIERS[m.tier].farm;
  m.truck=wx->truck;
  return m;
}
static uint32_t rnd(void){
  uint32_t x=W.rng?W.rng:0x9e3779b9u;
  x^=x<<13; x^=x>>17; x^=x<<5; W.rng=x; return x;
}
static void alert(const char *s){ snprintf(S.alert,sizeof(S.alert),"%s",s); S.events|=EV_ALERT; }
static void tick_weather(void){
  int weight[WX_COUNT]={50,18,14,12,6,0,0}, i, total=0, r;
  if(W.pollution>=40) weight[WX_ACID]=24;
  if(W.pollution>=80) weight[WX_FOG]=90;
  /* dirty weather lifts as soon as the air is clean enough again */
  if((W.weather==WX_ACID && W.pollution<35) || (W.weather==WX_FOG && W.pollution<75)) W.weather_left=0;
  W.weather_left-=TICK;
  if(W.weather_left>0) return;
  for(i=0;i<WX_COUNT;i++) total+=weight[i];
  r=(int)(rnd()%(uint32_t)total);
  for(i=0;i<WX_COUNT-1;i++){ if(r<weight[i]) break; r-=weight[i]; }
  if(i!=W.weather && i>=WX_ACID) alert(i==WX_ACID?"ACID RAIN - Tree Farms have stopped":"THE FOG MONSTER HAS ARRIVED");
  W.weather=i;
  W.weather_left=60.0f+(float)(rnd()%90);
}

/* ---------------------------------------------------------------- basics */
float sun_level(void){
  float t=fmodf(W.time,DAY_LEN)/DAY_LEN;
  if(t<DAY_PART){
    float e=t<0.05f? t/0.05f : (t>DAY_PART-0.05f? (DAY_PART-t)/0.05f : 1);
    return e;
  }
  return 0;
}
float wind_factor(void){
  return 0.8f+0.2f*sinf(W.time*0.07f)+0.1f*sinf(W.time*0.023f);
}
int unlocked(int m){
  int r=MACHINES[m].research;
  if(r==SANDBOX_ONLY) return W.mode==1;
  return r<0 || (W.researched>>r)&1;
}
int tool_unlocked(int t){ return t>=100 ? 1 : unlocked(t); }
int research_state(int n){
  if((W.researched>>n)&1) return 2;
  if(RESEARCH[n].req<0 || ((W.researched>>RESEARCH[n].req)&1)) return 1;
  return 0;
}
int research_buy(int n){
  if(research_state(n)!=1 || (!W.mode && W.rp<RESEARCH[n].cost)) return 0;
  if(RESEARCH[n].clean && W.pollution>=RESEARCH[n].clean && !W.mode) return 0;
  if(!W.mode) W.rp-=RESEARCH[n].cost;
  W.researched|=1u<<n;
  return 1;
}

static const int LAND_W[LAND_LEVELS]={34,48,62,78,96,128,164,210,MW};
static const int LAND_H[LAND_LEVELS]={22,34,48,64,80,104,136,176,MH};
static const int LAND_COST[LAND_LEVELS]={0,2500,20000,150000,900000,4000000,15000000,60000000,250000000};
void land_rect(int l,int *x0,int *y0,int *x1,int *y1){
  /* levels up to 96x80 sit where they always did (centred in the old map); bigger ones grow right and down */
  *x0=LAND_W[l]<=96?(96-LAND_W[l])/2:0; *y0=LAND_H[l]<=80?(80-LAND_H[l])/2:0;
  *x1=*x0+LAND_W[l]; *y1=*y0+LAND_H[l];
}
int land_cost(int l){ return l<LAND_LEVELS?LAND_COST[l]:0; }
int land_buy(void){
  if(W.land+1>=LAND_LEVELS || (!W.mode && W.money<LAND_COST[W.land+1])) return 0;
  if(!W.mode) W.money-=LAND_COST[W.land+1];
  W.land++;
  return 1;
}
int in_land(int x,int y){
  int a,b,c,d; land_rect(W.land,&a,&b,&c,&d);
  return x>=a&&x<c&&y>=b&&y<d;
}

void sim_relink(void){
  int t; for(t=0;t<B_COUNT;t++) split_face[t]=two_outputs(t);
  net_dirty=order_dirty=1; income_acc=income_t=0; memset(&S,0,sizeof(S)); S.crank=-1; }
int PINS[MAXPIN], npins, pins_shown=1;
/* ---- storage for buildings and wires ---- */
static int scratch_alloc(int nb){
  float *n[6]; int *ti; uint8_t *ng; int *nn; int k;
  if(nb<DEF_MAXB) nb=DEF_MAXB;
  if(nb==scratch_cap && net) return 1;
  nn=realloc(net,sizeof(int)*nb); if(!nn) return 0; net=nn;
  ng=realloc(netgen,nb); if(!ng) return 0; netgen=ng;
  ti=realloc(tmpi,sizeof(int)*nb); if(!ti) return 0; tmpi=ti;
  { float **dst[6]={&fa,&fb,&fc,&fd,&fe,&flow};
    for(k=0;k<6;k++){ n[k]=realloc(*dst[k],sizeof(float)*nb); if(!n[k]) return 0; *dst[k]=n[k]; memset(n[k],0,sizeof(float)*nb); } }
  scratch_cap=nb;
  return 1;
}
int world_set_limits(int nb,int nw){
  Building *b; Wire *w;
  if(nb<DEF_MAXB) nb=DEF_MAXB;
  if(nw<DEF_MAXW) nw=DEF_MAXW;
  if(nb>ABS_MAXB) nb=ABS_MAXB;
  if(nw>ABS_MAXW) nw=ABS_MAXW;
  if(nb<W.bhi || nw<W.nwires) return 0;
  if(nb==W.lim_b && nw==W.lim_w && W.b && W.wire) return 1;
  b=realloc(W.b,sizeof(Building)*nb); if(!b) return 0;
  W.b=b;
  if(nb>W.lim_b) memset(W.b+W.lim_b,0,sizeof(Building)*(nb-W.lim_b));
  w=realloc(W.wire,sizeof(Wire)*nw); if(!w) return 0;
  W.wire=w;
  if(nw>W.lim_w) memset(W.wire+W.lim_w,0,sizeof(Wire)*(nw-W.lim_w));
  if(!W.lim_b){ memset(W.b,0,sizeof(Building)*nb); }
  if(!W.lim_w){ memset(W.wire,0,sizeof(Wire)*nw); }
  W.lim_b=nb; W.lim_w=nw;
  if(!scratch_alloc(nb)) return 0;
  net_dirty=1;
  return 1;
}
void world_recount(void){
  int i,u,v,w,h;
  memset(W.bmap,0,sizeof(W.bmap));
  W.bhi=0; W.bfree=W.lim_b;
  for(i=0;i<W.lim_b;i++){
    const Building *b=&W.b[i];
    if(!b->type){ if(W.bfree==W.lim_b) W.bfree=i; continue; }
    W.bhi=i+1;
    footprint(b->type,b->rot,&w,&h);
    for(v=0;v<h;v++) for(u=0;u<w;u++) if(b->y+v<MH && b->x+u<MW) W.bmap[b->y+v][b->x+u]=i+1;
  }
  if(W.bfree>W.bhi) W.bfree=W.bhi;
  net_dirty=order_dirty=1;
}
void sim_new(void){
  Building *ob=W.b; Wire *ow=W.wire; int olb=W.lim_b, olw=W.lim_w;
  npins=0; pins_shown=1;
  memset(&W,0,sizeof(W));
  W.b=ob; W.wire=ow; W.lim_b=olb; W.lim_w=olw;
  if(ob) memset(ob,0,sizeof(Building)*olb);
  if(ow) memset(ow,0,sizeof(Wire)*olw);
  if(!W.b || W.lim_b!=DEF_MAXB || W.lim_w!=DEF_MAXW){ W.lim_b=olb; W.lim_w=olw; world_set_limits(DEF_MAXB,DEF_MAXW); }
  W.lim_off=DEF_OFFLINE_H; W.lim_rsp=100;
  W.money=1000; W.autowire=1; W.zoom=2;
  W.cam_x=48; W.cam_y=40; W.time=10;
  W.weather=WX_CLEAR; W.weather_left=120; W.rng=0x51f1a7u;
  snprintf(W.name,sizeof(W.name),"World");
  sim_relink();
}
void sim_new_sandbox(void){
  W.mode=1; W.money=SANDBOX_MONEY; W.rp=1e9f;
  W.researched=(NRESEARCH>=32)?0xffffffffu:((1u<<NRESEARCH)-1);
  W.land=LAND_LEVELS-1; W.goal=NGOALS;
  W.cam_x=48; W.cam_y=40;
  net_dirty=1;
}

/* ---------------------------------------------------------------- building */
void footprint(int type,int rot,int *w,int *h){
  const MachineDef *m=&MACHINES[type];
  if(rot&1){*w=m->h;*h=m->w;} else {*w=m->w;*h=m->h;}
}
int building_at(int x,int y){
  if(x<0||y<0||x>=MW||y>=MH) return -1;
  return (int)W.bmap[y][x]-1;
}
int can_place(int type,int x,int y,int rot){
  int w,h,i,j; footprint(type,rot,&w,&h);
  for(j=y;j<y+h;j++) for(i=x;i<x+w;i++){
    if(i<0||j<0||i>=MW||j>=MH||!in_land(i,j)) return 0;
    if(W.bmap[j][i]||W.pipe[j][i].type) return 0;
  }
  return 1;
}
int tool_cost(int t){
  if(t>=T_WIRE) return 0;
  if(t==T_PIPE) return PIPE_COST;
  if(t==T_JUNCTION) return JUNCTION_COST;
  if(t==T_BRIDGE) return BRIDGE_COST;
  if(t==T_WIRE) return 0;
  return MACHINES[t].cost;
}
int owned(int t){
  if(t==T_PIPE) return W.inv_pipe;
  if(t==T_JUNCTION) return W.inv_junction;
  if(t==T_BRIDGE) return W.inv_bridge;
  if(t>=100) return 0;
  return W.inv[t];
}
static int pay(int tool){
  int *inv = tool==T_PIPE?&W.inv_pipe : tool==T_JUNCTION?&W.inv_junction :
             tool==T_BRIDGE?&W.inv_bridge : &W.inv[tool];
  if(W.mode) return 1;
  if(*inv>0){(*inv)--; return 1;}
  if(W.money<tool_cost(tool)) return 0;
  W.money-=tool_cost(tool);
  return 1;
}

/* ---------------------------------------------------------------- wires */
int uses_power(int t){ return MACHINES[t].power>0 || MACHINES[t].kind==K_POWER || t==B_RCORE; }
float power_cap(int t){
  float c=MACHINES[t].power*4.0f;
  if(MACHINES[t].power>0 && c<6) c=6;
  return c;
}
/* No practical cap on wires per machine any more; the counter is a byte, so stop short of overflow. */
int wire_limit(int t){ return uses_power(t)?250:0; }
static float center_x(const Building *b){int w,h;footprint(b->type,b->rot,&w,&h);return b->x+w*0.5f;}
static float center_y(const Building *b){int w,h;footprint(b->type,b->rot,&w,&h);return b->y+h*0.5f;}
static float bdist(int a,int b){
  float x=center_x(&W.b[a])-center_x(&W.b[b]), y=center_y(&W.b[a])-center_y(&W.b[b]);
  return sqrtf(x*x+y*y);
}
float wire_reach(int ta,int tb){ return (ta==B_POLE||tb==B_POLE)?16.0f:12.0f; }
static float wire_range(int a,int b){ return wire_reach(W.b[a].type,W.b[b].type); }
int wire_find(int a,int b){
  int i; for(i=0;i<W.nwires;i++)
    if((W.wire[i].a==a&&W.wire[i].b==b)||(W.wire[i].a==b&&W.wire[i].b==a)) return i;
  return -1;
}
static void wire_del(int i){
  W.b[W.wire[i].a].nwire--; W.b[W.wire[i].b].nwire--;
  W.wire[i]=W.wire[--W.nwires];
  net_dirty=1;
}
static int wire_add(int a,int b){
  if(a==b||W.nwires>=W.lim_w) return 0;
  if(W.b[a].nwire>=wire_limit(W.b[a].type)||W.b[b].nwire>=wire_limit(W.b[b].type)) return 0;
  if(bdist(a,b)>wire_range(a,b)||wire_find(a,b)>=0) return 0;
  W.wire[W.nwires].a=a; W.wire[W.nwires].b=b; W.nwires++;
  W.b[a].nwire++; W.b[b].nwire++;
  net_dirty=1;
  return 1;
}
int wire_toggle(int a,int b){
  int i=wire_find(a,b);
  if(i>=0){wire_del(i);return 2;}
  return wire_add(a,b);
}

static int root(int i){ while(net[i]!=i){ net[i]=net[net[i]]; i=net[i]; } return i; }
static void build_nets(void){
  int i;
  for(i=0;i<NB;i++) net[i]=i;
  for(i=0;i<W.nwires;i++){
    int a=root(W.wire[i].a), b=root(W.wire[i].b);
    if(a!=b) net[a]=b;
  }
  for(i=0;i<NB;i++) net[i]=root(i);
  memset(netgen,0,NB>0?NB:1);
  for(i=0;i<NB;i++) if(W.b[i].type && MACHINES[W.b[i].type].kind==K_POWER && W.b[i].type!=B_POLE) netgen[net[i]]=1;
  net_dirty=0;
}
static int net_has_gen(int i){
  if(net_dirty) build_nets();
  return netgen[net[i]];
}
/* nearest building within range with a free slot that passes the filter */
static int nearest(int from,int filter){
  int j,best=-1; float bd=1e9f;
  for(j=0;j<NB;j++){
    float d; int t=W.b[j].type;
    if(!t||j==from||W.b[j].nwire>=wire_limit(t)) continue;
    if(filter==0 && t!=B_POLE) continue;
    if(filter==1 && !(MACHINES[t].kind==K_POWER && t!=B_POLE)) continue;
    if(filter==2 && !uses_power(t)) continue;
    d=bdist(from,j);
    if(d>wire_range(from,j)||d>=bd||wire_find(from,j)>=0) continue;
    if(filter==2 && !net_has_gen(j)) continue;
    bd=d; best=j;
  }
  return best;
}
static void auto_wire(int i){
  int t=W.b[i].type, j, k;
  if(!W.autowire||!uses_power(t)) return;
  if(t==B_POLE){
    j=nearest(i,0); if(j>=0) wire_add(i,j);
    j=nearest(i,1); if(j>=0) wire_add(i,j);
  }
  if(MACHINES[t].kind==K_POWER){
    if(t!=B_POLE){ j=nearest(i,0); if(j>=0) wire_add(i,j); }
    /* pick up unwired machines around the new pole or generator */
    for(k=0;k<NB;k++){
      int bt=W.b[k].type;
      if(!bt||k==i||MACHINES[bt].kind==K_POWER||!uses_power(bt)||W.b[k].nwire) continue;
      if(t==B_POLE && bdist(i,k)>9) continue;
      wire_add(i,k);
    }
  } else {
    j=nearest(i,0);
    if(j<0) j=nearest(i,1);
    if(j<0) j=nearest(i,2);
    if(j>=0) wire_add(i,j);
  }
}

int place_building(int type,int x,int y,int rot){
  int i,w,h,u,v;
  if(!unlocked(type)||!can_place(type,x,y,rot)) return -1;
  i=W.bfree; if(i<0) i=0;
  while(i<W.lim_b && W.b[i].type) i++;
  if(i>=W.lim_b||!pay(type)) return -1;
  if(i>=W.bhi) W.bhi=i+1;
  W.bfree=i+1; W.built_total++;
  memset(&W.b[i],0,sizeof(Building));
  W.b[i].type=type; W.b[i].rot=rot; W.b[i].x=x; W.b[i].y=y; W.b[i].recipe=-1;
  if(type==B_COAL_PLANT) W.b[i].fuel=22; /* starts charged */
  if(type==B_RCORE) RX_TEMP(&W.b[i])=20; /* cold and shut down */
  footprint(type,rot,&w,&h);
  for(v=0;v<h;v++) for(u=0;u<w;u++) W.bmap[y+v][x+u]=i+1;
  net_dirty=order_dirty=1;
  auto_wire(i);
  return i;
}
/* a melted core stays until sealed; a burning reactor must be shut down first */
int can_delete(int x,int y){
  int i=building_at(x,y);
  if(i<0) return 1;
  if(W.b[i].type==B_RUIN) return 0;
  if(W.b[i].type==B_RCORE && ((W.b[i].pad&RX_RUN) || RX_TEMP(&W.b[i])>50)) return 0;
  return 1;
}
void remove_at(int x,int y){
  int i=building_at(x,y);
  if(!can_delete(x,y)) return;
  if(i>=0){
    Building *b=&W.b[i];
    int w,h,u,v,k;
    for(k=W.nwires-1;k>=0;k--) if(W.wire[k].a==i||W.wire[k].b==i) wire_del(k);
    footprint(b->type,b->rot,&w,&h);
    for(v=0;v<h;v++) for(u=0;u<w;u++) W.bmap[b->y+v][b->x+u]=0;
    if(!W.mode) W.inv[b->type]++;
    memset(b,0,sizeof(*b));
    if(i<W.bfree) W.bfree=i;
    while(W.bhi>0 && !W.b[W.bhi-1].type) W.bhi--;
    net_dirty=order_dirty=1;
  } else if(x>=0&&y>=0&&x<MW&&y<MH&&W.pipe[y][x].type){
    Pipe *p=&W.pipe[y][x];
    if(p->type==P_PIPE) W.inv_pipe++;
    else if(p->type==P_JUNCTION) W.inv_junction++;
    else W.inv_bridge++;
    memset(p,0,sizeof(*p));
    order_dirty=1;
  }
}
int place_pipe(int x,int y,int ptype,int dir){
  Pipe *p;
  int tool = ptype==P_PIPE?T_PIPE : ptype==P_JUNCTION?T_JUNCTION:T_BRIDGE;
  if(x<0||y<0||x>=MW||y>=MH||!in_land(x,y)||W.bmap[y][x]) return 0;
  p=&W.pipe[y][x];
  if(p->type==ptype){ p->dir=dir; order_dirty=1; return 1; }
  if(!pay(tool)) return 0;
  if(p->type){
    if(p->type==P_PIPE) W.inv_pipe++;
    else if(p->type==P_JUNCTION) W.inv_junction++;
    else W.inv_bridge++;
  }
  p->type=ptype; p->dir=dir; order_dirty=1;
  return 1;
}

/* ---------------------------------------------------------------- items */
static int stack_count(const Building *b,int item){
  int k; for(k=0;k<3;k++) if(b->in[k].item==item && b->in[k].n>0) return b->in[k].n;
  return 0;
}
static int recipe_uses(const Recipe *r,int item){
  int k; for(k=0;k<3;k++) if(r->in[k].item==item) return r->in[k].n;
  return 0;
}
static int free_slot(const Building *b,int item){
  int k; for(k=0;k<3;k++) if(b->in[k].n==0 || b->in[k].item==item) return 1;
  return 0;
}
int any_side(int t){
  return t==B_DEPOT||t==B_HUGE_DEPOT||t==B_LIQ_DEPOT||t==B_LAB2||t==B_RUIN||t==B_CHIMNEY||t==B_SB_VOID;
}
int has_input(int t){
  int r;
  if(MACHINES[t].fuel || t==B_SCRUBBER || any_side(t)) return 1;
  for(r=0;r<NRECIPES;r++) if(RECIPES[r].machine==t && RECIPES[r].in[0].item) return 1;
  return 0;
}
static int is_depot(int t){ return t==B_DEPOT||t==B_HUGE_DEPOT||t==B_LIQ_DEPOT; }
static int depot_cap(int t){ return t==B_DEPOT?150:(t==B_HUGE_DEPOT?600:300); }
int can_accept(const Building *b,int item){
  const MachineDef *m=&MACHINES[b->type];
  int r,k,cap=0;
  if(b->type==B_SB_VOID) return 1;
  if(is_depot(b->type)){
    if(item==I_SPENT_ROD||item==I_EXHAUST) return 0; /* nobody buys these */
    return is_fluid(item)==(b->type==B_LIQ_DEPOT) && b->cargo<depot_cap(b->type);
  }
  if(b->type==B_LAB2) return ITEMS[item].rp>0 && (b->in[0].n==0 || (b->in[0].item==item && b->in[0].n<4));
  if(b->type==B_SCRUBBER) return (item==I_WATER||item==I_DISTILLED) && stack_count(b,item)<8 && free_slot(b,item);
  if(b->type==B_CHIMNEY) return is_fluid(item) && stack_count(b,item)<8 && free_slot(b,item);
  if(b->type==B_RUIN) return item==I_CONCRETE && b->cargo<CONCRETE_NEEDED;
  if(b->type==B_RCORE){
    int lim=item==I_FUEL_ROD?2:(item==I_DISTILLED?24:(item==I_BORIC?12:0));
    return stack_count(b,item)<lim && free_slot(b,item);
  }
  if(m->fuel) return (item==m->fuel||(m->fuel2&&item==m->fuel2)) && stack_count(b,item)<8;
  for(r=0;r<NRECIPES;r++){
    int n, ok=1;
    if(RECIPES[r].machine!=b->type) continue;
    n=recipe_uses(&RECIPES[r],item);
    if(!n) continue;
    for(k=0;k<3;k++) if(b->in[k].n>0 && !recipe_uses(&RECIPES[r],b->in[k].item)) ok=0;
    if(ok){ int c=n*2<4?4:n*2; if(c>cap) cap=c; }
  }
  return cap && stack_count(b,item)<cap && free_slot(b,item);
}
static void give(Building *b,int item){
  int k;
  if(b->type==B_SB_VOID){ W.items_total+=0; return; }
  if(is_depot(b->type)){
    W.items_total+=1;
    b->cargo++; b->cargo_value+=ITEMS[item].value; W.sold[item]++;
    if(W.hist_sold[W.hist_cur][item]<65535) W.hist_sold[W.hist_cur][item]++;
    return;
  }
  if(b->type==B_RUIN){ b->cargo++; return; }
  for(k=0;k<3;k++) if(b->in[k].n>0 && b->in[k].item==item){ b->in[k].n++; return; }
  for(k=0;k<3;k++) if(b->in[k].n==0){ b->in[k].item=item; b->in[k].n=1; return; }
}
static void take(Building *b,int item,int n){
  int k; for(k=0;k<3;k++) if(b->in[k].item==item && b->in[k].n>0){
    b->in[k].n-=n; if(b->in[k].n<=0){b->in[k].n=0;b->in[k].item=0;}
    return;
  }
}
/* does an item travelling in direction d enter building b through an input? */
static int input_side(const Building *b,int d){
  if(any_side(b->type)) return 1;
  return d==b->rot;
}
static int pipe_room(const Pipe *q,float over){
  if(q->n>=2) return 0;
  return q->n==0 || q->pos[q->n-1]-over>=PIPE_GAP-0.001f;
}
static void pipe_push(Pipe *q,int item,int dir,float pos){
  q->item[q->n]=item; q->idir[q->n]=dir; q->pos[q->n]=pos<0?0:pos; q->n++;
}
static void pipe_pop(Pipe *p){
  p->item[0]=p->item[1]; p->idir[0]=p->idir[1]; p->pos[0]=p->pos[1]; p->n--;
}

/* downstream tiles are updated first so full pipes keep full speed */
static void visit(int idx,uint8_t *seen){
  static uint16_t stack[MW*MH];
  static uint8_t stage[MW*MH];
  int sp=0;
  stack[sp++]=idx; seen[idx]=1; stage[idx]=0;
  while(sp){
    int c=stack[sp-1], x=c%MW, y=c/MW;
    Pipe *p=&W.pipe[y][x];
    if(stage[c]<4){
      int d=stage[c]++;
      int nx=x+DX[d], ny=y+DY[d], n;
      if(p->type==P_PIPE && d!=p->dir) continue;
      if(nx<0||ny<0||nx>=MW||ny>=MH||!W.pipe[ny][nx].type) continue;
      n=ny*MW+nx;
      if(!seen[n]){ seen[n]=1; stage[n]=0; stack[sp++]=n; }
    } else { order[norder++]=c; sp--; }
  }
}
static void build_order(void){
  static uint8_t seen[MW*MH];
  int i;
  memset(seen,0,sizeof(seen)); norder=0;
  for(i=0;i<MW*MH;i++) if(!seen[i] && W.pipe[i/MW][i%MW].type) visit(i,seen);
  order_dirty=0;
}

/* try to move the front item of p out in direction d. 1 = it left */
static int hand_off(Pipe *p,int x,int y,int d,float newpos){
  int nx=x+DX[d], ny=y+DY[d], bi;
  if(nx<0||ny<0||nx>=MW||ny>=MH) return 0;
  bi=(int)W.bmap[ny][nx]-1;
  if(bi>=0){
    Building *b=&W.b[bi];
    if(!input_side(b,d)||!can_accept(b,p->item[0])) return 0;
    give(b,p->item[0]); pipe_pop(p);
    return 1;
  } else {
    Pipe *q=&W.pipe[ny][nx];
    if(!q->type) return 0;
    if(q->type==P_PIPE && q->dir==((d+2)&3)) return 0;
    if(!pipe_room(q,newpos-1)) return 0;
    pipe_push(q,p->item[0],d,newpos-1);
    pipe_pop(p);
    return 1;
  }
}
static int junction_leads(int x,int y,int d){
  int nx=x+DX[d], ny=y+DY[d];
  if(nx<0||ny<0||nx>=MW||ny>=MH) return 0;
  if(W.bmap[ny][nx]) return 1;
  if(W.pipe[ny][nx].type==P_PIPE) return W.pipe[ny][nx].dir==d;
  return W.pipe[ny][nx].type!=P_NONE;
}
static void tick_pipes(void){
  int i;
  float step=PIPE_SPEED*TICK;
  if(order_dirty) build_order();
  for(i=0;i<norder;i++){
    int x=order[i]%MW, y=order[i]/MW, k;
    Pipe *p=&W.pipe[y][x];
    if(!p->n) continue;
    /* front item */
    {
      float np=p->pos[0]+step;
      if(np>=1.0f){
        int moved=0;
        if(p->type==P_JUNCTION){
          int t;
          for(t=0;t<4 && !moved;t++){
            int d=(p->rr+t)&3;
            if(d==((p->idir[0]+2)&3)||!junction_leads(x,y,d)) continue;
            if(hand_off(p,x,y,d,np)){ moved=1; p->rr=(d+1)&3; }
          }
        } else moved=hand_off(p,x,y,p->type==P_BRIDGE?p->idir[0]:p->dir,np);
        if(!moved) p->pos[0]=1.0f;
        else {
          if(p->n){ float q=p->pos[0]+step; p->pos[0]=q>1?1:q; }
          continue;
        }
      } else p->pos[0]=np;
    }
    for(k=1;k<p->n;k++){
      float np=p->pos[k]+step, lim=p->pos[k-1]-PIPE_GAP;
      if(np>lim) np=lim;
      if(np>p->pos[k]) p->pos[k]=np;
    }
  }
}

/* push one output item through the output face. k = output slot */
static int eject(int bi,int k){
  Building *b=&W.b[bi];
  int w,h,d=b->rot,len,t,item=b->out[k].item;
  int split = split_face[b->type];
  footprint(b->type,b->rot,&w,&h);
  len=(d&1)?w:h;
  for(t=0;t<len;t++){
    int s=(b->rr+t)%len, x, y, tx, ty, ni;
    /* s counts left to right when looking out of the output face */
    if(split && (s < len/2 ? 0:1)!=k) continue;
    if(d==0){x=b->x+w-1; y=b->y+s;}
    else if(d==1){x=b->x+w-1-s; y=b->y+h-1;}
    else if(d==2){x=b->x; y=b->y+h-1-s;}
    else {x=b->x+s; y=b->y;}
    tx=x+DX[d]; ty=y+DY[d];
    if(tx<0||ty<0||tx>=MW||ty>=MH) continue;
    ni=(int)W.bmap[ty][tx]-1;
    if(ni>=0){
      if(input_side(&W.b[ni],d) && can_accept(&W.b[ni],item)){
        give(&W.b[ni],item); b->out[k].n--; b->rr=s+1; return 1;
      }
    } else {
      Pipe *q=&W.pipe[ty][tx];
      if(!q->type) continue;
      if(q->type==P_PIPE && q->dir==((d+2)&3)) continue;
      if(!pipe_room(q,0)) continue;
      pipe_push(q,item,d,0); b->out[k].n--; b->rr=s+1; return 1;
    }
  }
  return 0;
}

/* ---------------------------------------------------------------- power */
static int fuel_ready(const Building *b){
  const MachineDef *m=&MACHINES[b->type];
  if(b->fuel<=0 && !stack_count(b,m->fuel)) return 0;
  if(m->fuel2 && b->progress<=0 && !stack_count(b,m->fuel2)) return 0;
  if(b->type==B_BIG_COAL && b->out[0].n>=30) return 0; /* exhaust has nowhere to go */
  return 1;
}
static void burn(Building *b,float *tank,int item,float per_unit,float used){
  *tank-=used;
  while(*tank<=0 && stack_count(b,item)>0){ take(b,item,1); *tank+=per_unit; }
}
static float gen_output(const Building *b,int index){
  const MachineDef *m=&MACHINES[b->type];
  if(b->status==ST_IRRADIATED) return 0;
  if(b->type==B_CRANK) return index==S.crank?m->gen:0;
  if(b->type==B_SOLAR) return m->gen*sun_level()*poll_mods().solar;
  if(b->type==B_WIND1||b->type==B_WIND2) return m->gen*wind_factor()*poll_mods().wind;
  if(m->fuel) return fuel_ready(b)?m->gen:0;
  return m->gen;
}
static int irradiated(const Building *b){
  int i;
  if(b->type==B_RUIN) return 0;
  for(i=0;i<S.ruins;i++){
    float x=center_x(b)-ruin_x[i], y=center_y(b)-ruin_y[i];
    if(x*x+y*y<RADIATION_RANGE*RADIATION_RANGE) return 1;
  }
  return 0;
}
static void tick_power(void){
  float *freec=fa, *fuelc=fb, *dem=fc, *ffree=fd, *ffuel=fe;
  int i;
  if(net_dirty) build_nets();
  memset(freec,0,sizeof(float)*(NB>0?NB:1)); memset(fuelc,0,sizeof(float)*(NB>0?NB:1)); memset(dem,0,sizeof(float)*(NB>0?NB:1));
  memset(flow,0,sizeof(float)*(NB>0?NB:1));
  S.gen_cap=S.gen_used=S.demand=0;
  for(i=0;i<NB;i++){
    Building *b=&W.b[i]; const MachineDef *m;
    if(!b->type) continue;
    m=&MACHINES[b->type];
    if(m->gen>0){
      float o=gen_output(b,i);
      if(m->fuel) fuelc[net[i]]+=o*TICK; else freec[net[i]]+=o*TICK;
      S.gen_cap+=o;
    } else if(m->power>0){
      float want=power_cap(b->type)-b->power, max=m->power*3*TICK;
      if(want>max) want=max;
      if(want>0) dem[net[i]]+=want;
    }
  }
  /* free sources are used first, fuel only covers what is left */
  for(i=0;i<NB;i++){
    float d=dem[i];
    ffree[i]=freec[i]>0 ? (d<freec[i]?d/freec[i]:1) : 0;
    d-=freec[i]; if(d<0)d=0;
    ffuel[i]=fuelc[i]>0 ? (d<fuelc[i]?d/fuelc[i]:1) : 0;
  }
  for(i=0;i<NB;i++){
    Building *b=&W.b[i]; const MachineDef *m; int n;
    if(!b->type) continue;
    m=&MACHINES[b->type]; n=net[i];
    if(m->gen>0){
      float o=gen_output(b,i), f=m->fuel?ffuel[n]:ffree[n];
      if(b->status!=ST_IRRADIATED){
        b->status = o<=0 ? (m->fuel?ST_NOINPUT:ST_IDLE) : (f>0?ST_WORKING:ST_IDLE);
        if(b->type==B_BIG_COAL && b->out[0].n>=30) b->status=ST_BLOCKED;
      }
      b->busy = b->status==ST_WORKING;
      S.gen_used+=o*f; flow[i]=o*f;
      /* Modular Turbines have a steam bypass: they always draw steam, even when
         nobody needs the power, so an idle grid can never stall the reactor loop */
      if(b->type==B_MTURBINE && o>0 && b->status!=ST_IRRADIATED){ f=1; b->busy=1; b->status=ST_WORKING; }
      if(m->fuel && o>0 && f>0){
        if(b->fuel<=0 && stack_count(b,m->fuel)>0){ take(b,m->fuel,1); b->fuel+=m->fuel_time; }
        burn(b,&b->fuel,m->fuel,m->fuel_time,f*TICK);
        if(m->fuel2){
          if(b->progress<=0 && stack_count(b,m->fuel2)>0){ take(b,m->fuel2,1); b->progress+=m->fuel2_time; }
          burn(b,&b->progress,m->fuel2,m->fuel2_time,f*TICK);
        }
        if(b->type==B_BIG_COAL){
          b->truck+=3.0f*f*TICK;
          while(b->truck>=1){ b->truck-=1; b->out[0].item=I_EXHAUST; b->out[0].n++; }
        }
      }
      if(b->type==B_BIG_COAL){ int t; for(t=0;t<2 && b->out[0].n>0;t++) if(!eject(i,0)) break; }
      if(b->busy) b->anim+=TICK*(0.3f+f);
    } else if(m->power>0){
      float want=power_cap(b->type)-b->power, max=m->power*3*TICK, total=freec[n]+fuelc[n], share;
      if(want>max) want=max;
      if(want<=0) continue;
      share=dem[n]>0 ? (total<dem[n]?total/dem[n]:1) : 0;
      b->power+=want*share; flow[i]=-want*share/TICK;
      S.demand+=m->power*(b->busy?1:0);
    }
  }
}

/* ---------------------------------------------------------------- machines */
static int draw_power(Building *b){
  float need=MACHINES[b->type].power*TICK;
  if(b->power+1e-4f<need) return 0;
  b->power-=need; if(b->power<0) b->power=0;
  return 1;
}
/* which recipes each machine can run, built once (the full list is long) */
static short rec_ix[B_COUNT][40]; static unsigned char rec_n[B_COUNT]; static int rec_built;
static void build_rec(void){
  int r; memset(rec_n,0,sizeof(rec_n));
  for(r=0;r<NRECIPES;r++){ int m=RECIPES[r].machine; if(m>0&&m<B_COUNT&&rec_n[m]<40) rec_ix[m][rec_n[m]++]=(short)r; }
  rec_built=1;
}
static int find_recipe(const Building *b){
  int j,k;
  if(!rec_built) build_rec();
  for(j=0;j<rec_n[b->type];j++){
    const Recipe *rc=&RECIPES[rec_ix[b->type][j]]; int ok=1;
    for(k=0;k<3;k++) if(rc->in[k].item && stack_count(b,rc->in[k].item)<rc->in[k].n) { ok=0; break; }
    if(ok) return rec_ix[b->type][j];
  }
  return -1;
}
static int output_room(const Building *b,const Recipe *rc){
  int k;
  for(k=0;k<2;k++) if(rc->out[k].item){
    /* relief valve: a full cooled-water side never stops a Heat Exchanger */
    if(b->type==B_HEATEX && k==1) continue;
    if(b->out[k].n>0 && b->out[k].item!=rc->out[k].item) return 0;
    if(b->out[k].n>rc->out[k].n) return 0;
  }
  return 1;
}
static void tick_machine(int i){
  Building *b=&W.b[i];
  const MachineDef *m=&MACHINES[b->type];
  int k, t;
  float speed=1;
  for(k=0;k<2;k++) for(t=0;t<2 && b->out[k].n>0;t++) if(!eject(i,k)) break;
  if(b->type==B_TREE_FARM){
    speed=poll_mods().farm;
    if(speed<=0){ b->status=ST_WEATHER; b->busy=0; return; }
  }
  if(b->recipe<0){
    int r=find_recipe(b);
    if(r<0){ b->status=ST_NOINPUT; b->busy=0; return; }
    if(!output_room(b,&RECIPES[r])){ b->status=ST_BLOCKED; b->busy=0; return; }
    if(RECIPES[r].out[0].item==I_MICROCHIP && W.pollution>=CLEANROOM_LIMIT){ b->status=ST_DIRTY; b->busy=0; return; }
    for(k=0;k<3;k++) if(RECIPES[r].in[k].item) take(b,RECIPES[r].in[k].item,RECIPES[r].in[k].n);
    b->recipe=r;
  }
  if(m->power>0 && !draw_power(b)){ b->status=ST_NOPOWER; b->busy=0; return; }
  b->status=ST_WORKING; b->busy=1; b->anim+=TICK;
  b->progress+=TICK*speed;
  if(b->progress>=RECIPES[b->recipe].time-0.002f){
    const Recipe *rc=&RECIPES[b->recipe];
    for(k=0;k<2;k++) if(rc->out[k].item){ b->out[k].item=rc->out[k].item; b->out[k].n+=rc->out[k].n; }
    if(b->type==B_HEATEX && b->out[1].n>16) b->out[1].n=16; /* the rest is vented */
    b->progress=0; b->recipe=-1;
  }
}
/* sandbox: an endless supply of whatever item is chosen (stored in cargo) */
static void tick_source(int i){
  Building *b=&W.b[i]; int t, moved=0;
  if(b->cargo<=0||b->cargo>=I_COUNT){ b->status=ST_NOINPUT; b->busy=0; return; }
  if(b->out[0].item!=b->cargo) b->out[0].n=0;
  b->out[0].item=b->cargo; if(b->out[0].n<8) b->out[0].n=8;
  for(t=0;t<2 && b->out[0].n>0;t++){ if(!eject(i,0)) break; moved=1; }
  b->status=moved?ST_WORKING:ST_BLOCKED; b->busy=moved; if(moved) b->anim+=TICK;
}
static void tick_depot(Building *b){
  float period=b->type==B_DEPOT?6.0f:(b->type==B_HUGE_DEPOT?4.0f:5.0f);
  int cap=depot_cap(b->type);
  Mods md=poll_mods();
  period/=md.truck;
  if(b->pay_t>0) b->pay_t-=TICK;
  if(!b->cargo){ b->status=ST_NOINPUT; b->busy=0; b->truck=0; return; }
  b->status=ST_WORKING; b->busy=1; b->anim+=TICK;
  b->truck+=TICK/period;
  if(b->cargo>=cap && b->truck<0.75f) b->truck+=TICK/period*2;
  if(b->truck>=1){
    float pay=b->cargo_value*md.sale;
    W.money+=pay; W.earned+=pay; income_acc+=pay;
    W.hist_money[W.hist_cur]+=pay;
    b->last_pay=pay; b->pay_t=1.6f;
    b->cargo=0; b->cargo_value=0; b->truck=0;
  }
}

/* ---------------------------------------------------------------- reactor */
int reactor_protected(int i){
  int j;
  if(net_dirty) build_nets();
  for(j=0;j<NB;j++) if(W.b[j].type==B_CONTROL && net[j]==net[i] && W.b[j].busy) return 1;
  return 0;
}
int reactor_toggle(int i){
  Building *b=&W.b[i];
  if(b->type!=B_RCORE) return 0;
  if(!(b->pad&RX_RUN) && RX_TEMP(b)>=RX_SCRAM_AT-10) return 0; /* let it cool */
  b->pad^=RX_RUN;
  return 1;
}
void reactor_override(int i){ if(W.b[i].type==B_RCORE) W.b[i].pad^=RX_OVERRIDE; }
static void meltdown(int i){
  Building *b=&W.b[i];
  int k;
  for(k=W.nwires-1;k>=0;k--) if(W.wire[k].a==i||W.wire[k].b==i) wire_del(k);
  b->type=B_RUIN; b->pad=0; b->cargo=0; b->cargo_value=0; b->recipe=-1;
  b->progress=b->fuel=b->power=b->truck=0; b->busy=1; b->status=ST_IDLE;
  memset(b->in,0,sizeof(b->in)); memset(b->out,0,sizeof(b->out));
  W.fallout+=40; W.pollution+=35; if(W.pollution>100) W.pollution=100;
  W.meltdowns++;
  net_dirty=order_dirty=1;
  alert("MELTDOWN! Seal the core with Concrete Blocks");
}
static void tick_reactor(int i){
  Building *b=&W.b[i];
  int k,t, over=b->pad&RX_OVERRIDE, run=b->pad&RX_RUN;
  float boost=over?1.2f:1.0f, temp=RX_TEMP(b);
  for(k=0;k<2;k++) for(t=0;t<2 && b->out[k].n>0;t++) if(!eject(i,k)) break;
  if(run && b->fuel<=0 && stack_count(b,I_FUEL_ROD)>0 && b->out[1].n<2){
    take(b,I_FUEL_ROD,1); b->fuel=ROD_SECONDS;
  }
  if(run && b->fuel>0){
    int starved;
    b->progress+=8.0f*boost*TICK;
    while(b->progress>=1 && b->out[0].n<16 && stack_count(b,I_DISTILLED)>0){
      take(b,I_DISTILLED,1); b->out[0].item=I_HOT_WATER; b->out[0].n++; b->progress-=1;
    }
    starved=b->progress>=1.5f;
    if(b->progress>2) b->progress=2;
    if(starved) temp+=4.0f*boost*TICK;
    else temp+=((over?65.0f:45.0f)-temp)*TICK*0.4f;
    b->fuel-=boost*TICK;
    if(b->fuel<=0){ b->fuel=0; b->out[1].item=I_SPENT_ROD; b->out[1].n++; }
    b->status=starved?ST_BLOCKED:ST_WORKING; b->busy=1; b->anim+=TICK;
  } else {
    temp-=3.0f*TICK; if(temp<20) temp=20;
    b->busy=0; b->status=run?ST_NOINPUT:ST_IDLE; b->progress=0;
  }
  if(temp>=60 && RX_TEMP(b)<60) alert("REACTOR OVERHEATING - check coolant");
  /* safety systems, in the order they trip */
  if(run && !over && temp>=RX_SCRAM_AT && reactor_protected(i)){
    b->pad&=~RX_RUN; alert("Control Room: reactor SCRAMMED");
  }
  if(temp>=RX_BORON_AT && stack_count(b,I_BORIC)>=4){
    take(b,I_BORIC,4); temp-=30; alert("Emergency boron injection");
  }
  RX_TEMP(b)=temp;
  if(temp>=60) S.hot_reactors++;
  if(temp>=100) meltdown(i);
}
static void tick_chimney(Building *b){
  int k;
  b->progress+=6.0f*TICK;
  for(k=0;k<3;k++) while(b->progress>=1 && b->in[k].n>0){
    b->cargo_value+=toxicity(b->in[k].item); b->recipe=b->in[k].item;
    b->progress-=1; b->truck=1.0f;
    if(--b->in[k].n==0) b->in[k].item=0;
  }
  if(b->progress>1) b->progress=1;
  b->cargo_value*=1.0f-TICK/3.0f;
  if(b->truck>0){ b->truck-=TICK; b->busy=1; b->status=ST_WORKING; b->anim+=TICK; }
  else { b->busy=0; b->status=ST_NOINPUT; }
}
/* a scrubber works far better on Distilled Water and leaves Residue behind */
static void tick_scrubber(int i){
  Building *b=&W.b[i];
  int t;
  for(t=0;t<2 && b->out[0].n>0;t++) if(!eject(i,0)) break;
  if(b->progress<=0){
    int use=stack_count(b,I_DISTILLED)?I_DISTILLED:(stack_count(b,I_WATER)?I_WATER:0);
    if(!use){ b->status=ST_NOINPUT; b->busy=0; return; }
    if(b->out[0].n>=10){ b->status=ST_BLOCKED; b->busy=0; return; }
    take(b,use,1); b->progress=1.0f; b->recipe=use;
    if(++b->cargo>=4){ b->cargo=0; b->out[0].item=I_RESIDUE; b->out[0].n++; }
  }
  if(!draw_power(b)){ b->busy=0; b->status=ST_NOPOWER; return; }
  b->progress-=TICK; b->busy=1; b->status=ST_WORKING; b->anim+=TICK;
}

static void check_goals(void){
  const GoalDef *g; int done=0,i,n=0;
  if(W.goal>=NGOALS) return;
  g=&GOALS[W.goal];
  switch(g->type){
    case G_PLACED: for(i=0;i<NB;i++) if(W.b[i].type==g->arg) n++; done=n>=g->amount; break;
    case G_MONEY: done=W.earned>=g->amount; break;
    case G_SOLD: done=W.sold[g->arg]>=g->amount; break;
    case G_RESEARCH: done=(W.researched>>g->arg)&1; break;
  }
  if(done){
    W.money+=g->reward;
    snprintf(S.message,sizeof(S.message),"GOAL COMPLETE  +$%d",g->reward);
    S.events|=EV_GOAL;
    W.goal++;
  }
}

void sim_tick(void){
  int i, n1=0, n2=0;
  float emit=0, scrub=0, mult=0, gross=0;
  Mods md;
  W.time+=TICK; W.play_time+=TICK;
  if(W.mode){ W.money=SANDBOX_MONEY; if(W.rp<1e9f) W.rp=1e9f; }
  tick_weather();
  /* melted cores first: they irradiate everything nearby */
  S.ruins=0;
  for(i=0;i<NB;i++) if(W.b[i].type==B_RUIN){
    if(W.b[i].cargo>=CONCRETE_NEEDED){
      int u,v,fw,fh; footprint(B_RUIN,0,&fw,&fh); for(v=0;v<fh;v++) for(u=0;u<fw;u++) W.bmap[W.b[i].y+v][W.b[i].x+u]=0;
      memset(&W.b[i],0,sizeof(Building)); net_dirty=order_dirty=1;
      if(i<W.bfree) W.bfree=i;
      alert("Core sealed. The site is safe again");
    } else if(S.ruins<16){ ruin_x[S.ruins]=center_x(&W.b[i]); ruin_y[S.ruins]=center_y(&W.b[i]); S.ruins++; }
  }
  for(i=0;i<NB;i++) if(W.b[i].type){
    if(S.ruins && irradiated(&W.b[i])) W.b[i].status=ST_IRRADIATED;
    else if(W.b[i].status==ST_IRRADIATED) W.b[i].status=ST_IDLE;
  }
  tick_power();
  tick_pipes();
  memset(S.emit_by,0,sizeof(S.emit_by));
  S.hot_reactors=0;
  for(i=0;i<NB;i++){
    Building *b=&W.b[i]; const MachineDef *m; float p=0;
    if(!b->type) continue;
    m=&MACHINES[b->type];
    if(b->status==ST_IRRADIATED){ b->busy=0; continue; }
    if(is_depot(b->type)) tick_depot(b);
    else if(b->type==B_LAB1){
      if(draw_power(b)){ n1++; b->busy=1; b->status=ST_WORKING; b->anim+=TICK; }
      else { b->busy=0; b->status=ST_NOPOWER; }
    } else if(b->type==B_LAB2){
      if(b->progress<=0 && b->in[0].n>0){ b->recipe=b->in[0].item; take(b,b->in[0].item,1); b->progress=2.0f; }
      if(b->progress<=0){ b->busy=0; b->status=ST_NOINPUT; }
      else if(!draw_power(b)){ b->busy=0; b->status=ST_NOPOWER; }
      else { b->progress-=TICK; if(b->progress<0.002f)b->progress=0; n2++; mult+=ITEMS[b->recipe].rp; b->busy=1; b->status=ST_WORKING; b->anim+=TICK; }
    } else if(b->type==B_SB_SOURCE) tick_source(i);
    else if(b->type==B_SB_VOID){ b->busy=1; b->status=ST_WORKING; b->anim+=TICK; }
    else if(b->type==B_SCRUBBER) tick_scrubber(i);
    else if(b->type==B_CHIMNEY) tick_chimney(b);
    else if(b->type==B_RCORE) tick_reactor(i);
    else if(b->type==B_CONTROL){
      if(draw_power(b)){ b->busy=1; b->status=ST_WORKING; b->anim+=TICK; }
      else { b->busy=0; b->status=ST_NOPOWER; }
    } else if(b->type==B_RUIN){ b->busy=1; b->anim+=TICK; p=25; }
    else if(b->type==B_TREE_FARM||(!m->fuel && (rec_built||(build_rec(),1)) && rec_n[b->type])) tick_machine(i);
    /* what each building does to the air */
    if(b->type==B_CHIMNEY) p=b->cargo_value*2.0f;
    else if(b->type==B_SCRUBBER){ if(b->busy) p=b->recipe==I_DISTILLED?-16.0f:-6.0f; }
    else if(b->type!=B_RUIN && b->busy) p=MACHINES[b->type].pollution;
    if(p>0){ emit+=p; S.emit_by[b->type]+=p; } else scrub-=p;
  }
  S.emit=emit; S.scrubbed=scrub;
  md=poll_mods();
  /* research with a soft cap, as in Industrialist */
  {
    float rate=0, cap=200.0f*n1;
    if(n1) rate+=sqrtf((float)n1);
    if(n2){ rate+=2.0f*(mult/n2)*sqrtf((float)n2); cap+=2000.0f*mult; }
    rate*=md.research*(W.lim_rsp>0?W.lim_rsp*0.01f:1.0f);
    gross=rate;
    S.rp_cap=cap; S.labs=n1+n2;
    if(W.rp>=cap) rate*=0.02f;
    S.rp_rate=rate;
    W.rp+=rate*TICK;
  }
  {
    float target=emit-scrub+W.fallout-WEATHER[W.weather].wash, k=0.03f;
    target = target<0 ? 0 : (target>100 ? 100 : target);
    S.pollution_target=target; W.last_target=target;
    if(target<W.pollution && WEATHER[W.weather].wash>0) k=0.05f;
    W.pollution+=(target-W.pollution)*TICK*k;
    W.fallout-=0.03f*TICK; if(W.fallout<0) W.fallout=0;
  }
  /* rolling history, used for offline gains */
  W.hist_rp[W.hist_cur]+=gross*TICK;
  if(S.labs) W.hist_cap+=(S.rp_cap-W.hist_cap)*TICK*0.2f; else W.hist_cap=0;
  W.hist_t+=TICK;
  if(W.hist_t>=HIST_LEN){
    W.hist_t=0;
    W.hist_cur=(W.hist_cur+1)%HIST_N;
    if(W.hist_filled<HIST_N-1) W.hist_filled++;
    W.hist_money[W.hist_cur]=0; W.hist_rp[W.hist_cur]=0;
    memset(W.hist_sold[W.hist_cur],0,sizeof(W.hist_sold[0]));
  }
  income_t+=TICK;
  if(income_t>=12){ S.income_rate=income_acc/income_t; income_acc=0; income_t=0; }
  W.power_total+=(double)S.gen_used*TICK;
  if(!W.mode) check_goals();
}

/* ---------------------------------------------------------------- offline */
/* The factory keeps producing at the average of its last 8 minutes of play.
   Research still obeys the soft cap. Nothing can melt down while you are away. */
void sim_offline(double seconds,OfflineReport *r){
  double window, money=0, rp=0, t;
  float cap=W.hist_cap;
  int i,k,n;
  memset(r,0,sizeof(*r));
  if(seconds<0) seconds=0; /* the console clock was set back */
  r->away=seconds;
  if(seconds<OFFLINE_MIN) return; /* too short to count */
  { double mx=(W.lim_off>0?W.lim_off:DEF_OFFLINE_H)*3600.0; t=seconds>mx?mx:seconds; }
  r->counted=t; W.offline_time+=t;
  n=W.hist_filled; if(n>HIST_N-1) n=HIST_N-1;
  window=n*HIST_LEN+W.hist_t;
  if(window<120) window=120; /* a few seconds of play must not set the rate */
  for(i=0;i<HIST_N;i++){ money+=W.hist_money[i]; rp+=W.hist_rp[i]; }
  r->money=money/window*t;
  W.money+=r->money; W.earned+=r->money;
  {
    double gross=rp/window, gain=0, left=t;
    if(gross>0){
      if(W.rp<cap){
        double need=(cap-W.rp)/gross;
        if(need>=left){ gain=gross*left; left=0; }
        else { gain=cap-W.rp; left-=need; }
      }
      if(left>0){ gain+=gross*0.02*left; r->rp_capped=1; }
    }
    r->rp=(float)gain; W.rp+=(float)gain;
  }
  for(k=1;k<I_COUNT;k++){
    double c=0; int add, j;
    for(i=0;i<HIST_N;i++) c+=W.hist_sold[i][k];
    add=(int)(c/window*t);
    if(add<=0) continue;
    W.sold[k]+=add;
    for(j=0;j<4;j++) if(add>r->count[j]){
      int q; for(q=3;q>j;q--){ r->count[q]=r->count[q-1]; r->item[q]=r->item[q-1]; }
      r->count[j]=add; r->item[j]=k; break;
    }
  }
  /* the air settles toward where it was heading */
  W.fallout-=(float)(0.03*seconds); if(W.fallout<0) W.fallout=0;
  S.pollution_target=W.last_target;
  W.pollution=W.last_target+(W.pollution-W.last_target)*(float)exp(-0.03*(seconds>600?600:seconds));
  W.time+=(float)fmod(seconds,DAY_LEN);
  W.weather=WX_CLEAR; W.weather_left=90;
}


/* ---------------------------------------------------------------- pins */
int pin_find(int recipe){ int i; for(i=0;i<npins;i++) if(PINS[i]==recipe) return i; return -1; }
int pin_toggle(int recipe){
  int i=pin_find(recipe);
  if(i>=0){ for(;i<npins-1;i++) PINS[i]=PINS[i+1]; npins--; return 0; }
  if(npins>=MAXPIN||recipe<0||recipe>=NRECIPES) return -1;
  PINS[npins++]=recipe; return 1;
}

/* ---------------------------------------------------------------- blueprints */
typedef struct { uint8_t type, rot, x, y; } BpB;
typedef struct { uint8_t x, y, type, dir; } BpP;
static struct { int n, np, nw, w, h, cb, cw; BpB *b; BpP p[MW*MH]; Wire *wr; } BP;
static int bp_reserve(void){
  if(BP.cb<W.bhi+1){ BpB *n=realloc(BP.b,sizeof(BpB)*(W.bhi+1)); if(!n) return 0; BP.b=n; BP.cb=W.bhi+1; }
  if(BP.cw<W.nwires+1){ Wire *n=realloc(BP.wr,sizeof(Wire)*(W.nwires+1)); if(!n) return 0; BP.wr=n; BP.cw=W.nwires+1; }
  return 1;
}

int zone_erase(int x0,int y0,int x1,int y1,int *nb,int *np,int *skipped){
  int i,x,y,t; *nb=*np=*skipped=0;
  if(x0>x1){t=x0;x0=x1;x1=t;}
  if(y0>y1){t=y0;y0=y1;y1=t;}
  if(x0<0) x0=0;
  if(y0<0) y0=0;
  if(x1>=MW) x1=MW-1;
  if(y1>=MH) y1=MH-1;
  for(i=0;i<NB;i++){
    const Building *b=&W.b[i]; int w,h;
    if(!b->type) continue;
    footprint(b->type,b->rot,&w,&h);
    if(b->x<x0||b->y<y0||b->x+w-1>x1||b->y+h-1>y1) continue;
    if(!can_delete(b->x,b->y)){ (*skipped)++; continue; }
    remove_at(b->x,b->y); (*nb)++;
  }
  for(y=y0;y<=y1;y++) for(x=x0;x<=x1;x++) if(W.pipe[y][x].type && !W.bmap[y][x]){ remove_at(x,y); (*np)++; }
  return *nb+*np;
}
int bp_valid(void){ return BP.n+BP.np>0; }
void bp_size(int *w,int *h){ *w=BP.w; *h=BP.h; }
void bp_counts(int *b,int *p){ *b=BP.n; *p=BP.np; }
int bp_nb(void){ return BP.n; }
int bp_np(void){ return BP.np; }
void bp_building(int i,int *type,int *rot,int *x,int *y){ *type=BP.b[i].type; *rot=BP.b[i].rot; *x=BP.b[i].x; *y=BP.b[i].y; }
void bp_pipe(int i,int *type,int *dir,int *x,int *y){ *type=BP.p[i].type; *dir=BP.p[i].dir; *x=BP.p[i].x; *y=BP.p[i].y; }

int bp_copy(int x0,int y0,int x1,int y1){
  int *map=tmpi; int i,x,y,t;
  if(x0>x1){t=x0;x0=x1;x1=t;}
  if(y0>y1){t=y0;y0=y1;y1=t;}
  if(x0<0) x0=0;
  if(y0<0) y0=0;
  if(x1>=MW) x1=MW-1;
  if(y1>=MH) y1=MH-1;
  BP.n=BP.np=BP.nw=0; BP.w=x1-x0+1; BP.h=y1-y0+1;
  if(!bp_reserve()) return 0;
  for(i=0;i<NB;i++){
    const Building *b=&W.b[i]; int w,h; map[i]=-1;
    if(!b->type||b->type==B_RUIN) continue;
    footprint(b->type,b->rot,&w,&h);
    if(b->x<x0||b->y<y0||b->x+w-1>x1||b->y+h-1>y1) continue;
    map[i]=BP.n; BP.b[BP.n].type=b->type; BP.b[BP.n].rot=b->rot; BP.b[BP.n].x=b->x-x0; BP.b[BP.n].y=b->y-y0; BP.n++;
  }
  for(y=y0;y<=y1;y++) for(x=x0;x<=x1;x++) if(W.pipe[y][x].type && !W.bmap[y][x]){
    BP.p[BP.np].x=x-x0; BP.p[BP.np].y=y-y0; BP.p[BP.np].type=W.pipe[y][x].type; BP.p[BP.np].dir=W.pipe[y][x].dir; BP.np++;
  }
  for(i=0;i<W.nwires;i++){
    int a=map[W.wire[i].a], b=map[W.wire[i].b];
    if(a>=0&&b>=0){ BP.wr[BP.nw].a=a; BP.wr[BP.nw].b=b; BP.nw++; }
  }
  return BP.n+BP.np;
}
/* quarter turn clockwise */
void bp_rotate(void){
  int i, oh=BP.h, t;
  for(i=0;i<BP.n;i++){
    int w,h,x=BP.b[i].x,y=BP.b[i].y; footprint(BP.b[i].type,BP.b[i].rot,&w,&h);
    BP.b[i].x=oh-y-h; BP.b[i].y=x; BP.b[i].rot=(BP.b[i].rot+1)&3;
  }
  for(i=0;i<BP.np;i++){
    int x=BP.p[i].x,y=BP.p[i].y;
    BP.p[i].x=oh-1-y; BP.p[i].y=x; BP.p[i].dir=(BP.p[i].dir+1)&3;
  }
  t=BP.w; BP.w=BP.h; BP.h=t;
}
double bp_cost(void){
  double c=0; int i;
  for(i=0;i<BP.n;i++) c+=tool_cost(BP.b[i].type);
  for(i=0;i<BP.np;i++) c+=tool_cost(BP.p[i].type==P_PIPE?T_PIPE:BP.p[i].type==P_JUNCTION?T_JUNCTION:T_BRIDGE);
  return c;
}
void bp_paste(int ox,int oy,BpResult *r){
  int *made=tmpi; int i, keep=W.autowire;
  r->placed=r->skipped=0;
  W.autowire=0; /* the copied wires are laid exactly as they were */
  for(i=0;i<BP.n;i++){
    int t=BP.b[i].type, x=ox+BP.b[i].x, y=oy+BP.b[i].y;
    made[i]=-1;
    if(unlocked(t) && can_place(t,x,y,BP.b[i].rot) && (owned(t)>0||W.money>=tool_cost(t))) made[i]=place_building(t,x,y,BP.b[i].rot);
    if(made[i]>=0) r->placed++; else r->skipped++;
  }
  for(i=0;i<BP.np;i++){
    int x=ox+BP.p[i].x, y=oy+BP.p[i].y, ok=0;
    if(x>=0&&y>=0&&x<MW&&y<MH && !W.pipe[y][x].type && !W.bmap[y][x]) ok=place_pipe(x,y,BP.p[i].type,BP.p[i].dir);
    if(ok) r->placed++; else r->skipped++;
  }
  for(i=0;i<BP.nw;i++){
    int a=made[BP.wr[i].a], b=made[BP.wr[i].b];
    if(a>=0&&b>=0) wire_add(a,b);
  }
  W.autowire=keep;
  net_dirty=order_dirty=1;
}

/* ---------------------------------------------------------------- power flow through a pole */
float flow_of(int i){ return (i>=0 && i<NB && flow)?flow[i]:0; }
/* The network is shared, but it helps to see where the power travels. Spread out from the pole
   along the wires (a tree, so loops are attributed to the nearer branch) and add up what each
   branch produces (+) or consumes (-) beyond the pole. */
int pole_flow(int pole,PoleLink *out,int max,float *in_total,float *out_total){
  int n=0,i,k,head,tail,*off,*adj,*par,*ord; float *sub;
  *in_total=*out_total=0;
  if(pole<0||pole>=NB||!W.b[pole].type||!flow) return 0;
  off=calloc(NB+2,sizeof(int)); adj=malloc(sizeof(int)*(2*(size_t)W.nwires+1));
  par=malloc(sizeof(int)*(NB+1)); ord=malloc(sizeof(int)*(NB+1)); sub=calloc(NB+1,sizeof(float));
  if(!off||!adj||!par||!ord||!sub){ free(off);free(adj);free(par);free(ord);free(sub); return 0; }
  for(i=0;i<W.nwires;i++){ off[W.wire[i].a+1]++; off[W.wire[i].b+1]++; }
  for(i=0;i<NB;i++) off[i+1]+=off[i];
  { int *fill=malloc(sizeof(int)*(NB+1)); if(!fill){ free(off);free(adj);free(par);free(ord);free(sub); return 0; }
    memcpy(fill,off,sizeof(int)*(NB+1));
    for(i=0;i<W.nwires;i++){ adj[fill[W.wire[i].a]++]=W.wire[i].b; adj[fill[W.wire[i].b]++]=W.wire[i].a; }
    free(fill); }
  for(i=0;i<NB;i++) par[i]=-2;
  head=tail=0; ord[tail++]=pole; par[pole]=-1;
  while(head<tail){
    int v=ord[head++];
    for(k=off[v];k<off[v+1];k++){ int u=adj[k]; if(par[u]==-2){ par[u]=v; ord[tail++]=u; } }
  }
  for(i=tail-1;i>0;i--){ int v=ord[i]; sub[v]+=flow[v]; if(par[v]>=0) sub[par[v]]+=sub[v]; }
  for(k=off[pole];k<off[pole+1];k++){
    int u=adj[k]; float f;
    if(par[u]!=pole) continue;
    f=sub[u];
    if(n<max){ out[n].other=u; out[n].type=W.b[u].type; out[n].kmf=f; n++; }
    if(f>0) *in_total+=f; else *out_total-=f;
  }
  free(off);free(adj);free(par);free(ord);free(sub);
  return n;
}
