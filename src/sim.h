#ifndef SIM_H
#define SIM_H
#include <stdint.h>
#include "data.h"

#define MW 256
#define MH 256
/* Buildings and wires live on the heap; the limits are world settings. Coordinates are bytes
   and building numbers are 16-bit, which caps the absolute numbers below. */
#define ABS_MAXB 50000
#define ABS_MAXW 100000
#define DEF_MAXB 700
#define DEF_MAXW 1500
#define DEF_OFFLINE_H 12
#define MAXB DEF_MAXB      /* the default limit; tests size arrays with it */
#define MAXW DEF_MAXW
#define NB (W.bhi)         /* loop bound: one past the highest used building slot */
#define SANDBOX_MONEY 1e12
#define TICK (1.0f/30.0f)
#define PIPE_SPEED 6.0f      /* tiles per second */
#define PIPE_GAP 0.5f        /* 2 items per tile -> 12 items per second */
#define PIPE_COST 2
#define JUNCTION_COST 10
#define BRIDGE_COST 10
#define DAY_LEN 480.0f
#define DAY_PART 0.667f
#define LAND_LEVELS 9

enum { P_NONE, P_PIPE, P_JUNCTION, P_BRIDGE };
enum { ST_IDLE, ST_WORKING, ST_NOPOWER, ST_BLOCKED, ST_NOINPUT,
       ST_IRRADIATED, ST_WEATHER, ST_DIRTY };

/* ---- pollution tiers and weather ---- */
enum { PT_PRISTINE, PT_CLEAN, PT_HAZY, PT_SMOG, PT_TOXIC, PT_CRITICAL, PT_COUNT };
enum { WX_CLEAR, WX_CLOUDY, WX_WINDY, WX_RAIN, WX_STORM, WX_ACID, WX_FOG, WX_COUNT };
typedef struct { const char *name; float from, price, solar, research, farm; } TierDef;
typedef struct { const char *name, *effect; float solar, wind, wash, price, truck; } WeatherDef;
extern const TierDef TIERS[PT_COUNT];
extern const WeatherDef WEATHER[WX_COUNT];
typedef struct { int tier; float sale, solar, wind, research, farm, truck; } Mods;
#define CLEANROOM_LIMIT 40.0f /* Microchips cannot be assembled at or above this */

/* ---- reactor: stored in spare Building fields ---- */
#define RX_TEMP(b) ((b)->cargo_value)
#define RX_RUN 1
#define RX_OVERRIDE 2
#define RX_SCRAM_AT 80.0f
#define RX_BORON_AT 90.0f
#define ROD_SECONDS 40.0f
#define CONCRETE_NEEDED 100
#define RADIATION_RANGE 8.0f

/* ---- offline gains ---- */
#define HIST_N 48
#define HIST_LEN 10.0f          /* 48 x 10 s = one full day/night cycle */
#define OFFLINE_MAX (12*3600)
#define OFFLINE_MIN 60
typedef struct {
  double away, counted;         /* seconds */
  double money;
  float rp;
  int rp_capped;
  int item[4], count[4];        /* most sold while away */
} OfflineReport;

typedef struct {
  uint8_t type, dir, n, rr;
  uint8_t item[2], idir[2]; /* [0] is the front item */
  float pos[2];
} Pipe;

typedef struct {
  uint8_t type, rot, x, y;
  uint8_t nwire, status, rr, busy;
  Stack in[3];
  Stack out[2];
  int16_t recipe;
  int16_t pad;
  float progress, power, fuel, anim;
  float cargo_value, truck;  /* depots */
  int cargo;
  float last_pay, pay_t;
} Building;

typedef struct { uint16_t a, b; } Wire;

typedef struct {
  double money, earned;
  float rp, time, pollution;
  uint32_t researched;
  int inv[B_COUNT];
  int inv_pipe, inv_junction, inv_bridge;
  int sold[I_COUNT];
  int goal, land, autowire;
  int cam_x, cam_y, zoom;
  Pipe pipe[MH][MW];
  uint16_t bmap[MH][MW]; /* building index + 1 */
  Building *b;                  /* lim_b slots, allocated by world_set_limits() */
  int nwires;
  Wire *wire;                   /* lim_w slots */
  /* ---- v2 fields, after everything v1 had ---- */
  double saved_at;              /* wall clock, seconds */
  int weather;
  float weather_left;
  uint32_t rng;
  float fallout;                /* lingering radiation pollution */
  int hist_cur, hist_filled;
  float hist_t, hist_cap;
  float hist_money[HIST_N], hist_rp[HIST_N];
  uint16_t hist_sold[HIST_N][I_COUNT];
  int meltdowns;
  float last_target;            /* where pollution was heading */
  /* ---- v4: worlds, sandbox, limits, statistics ---- */
  int mode;                     /* 0 normal, 1 sandbox */
  char name[24];
  int lim_b, lim_w;             /* max machines / max wires */
  int lim_off;                  /* offline gains cap, hours */
  int lim_rsp;                  /* research speed, percent (0 = 100) */
  int bhi, bfree;               /* highest used slot + 1, lowest maybe-free slot */
  double play_time, offline_time, power_total, items_total;
  int built_total;
} World;

/* values recomputed every tick, never saved */
typedef struct {
  float gen_cap, gen_used, demand;
  float rp_rate, rp_cap, income_rate, pollution_target;
  int labs;
  int crank;         /* building being cranked this tick, -1 none */
  uint32_t events;
  char message[64];
  char alert[64];
  float emit, scrubbed;         /* pollution in and out */
  float emit_by[B_COUNT];
  int ruins, hot_reactors;
} SimStats;
#define EV_GOAL 1
#define EV_ALERT 2

extern World W;
extern SimStats S;
extern const int DX[4], DY[4];

void sim_new(void);
int  world_set_limits(int machines,int wires);   /* 0 if refused (too small for what is built, or no memory) */
void world_recount(void);                        /* after loading: bhi, bfree, map */
void sim_new_sandbox(void);                      /* call after sim_new() */
float flow_of(int building);                     /* kMF/s delivered (+ generated, - consumed) last tick */
typedef struct { int other, type; float kmf; } PoleLink;
int pole_flow(int pole,PoleLink *out,int max,float *in_total,float *out_total); /* branches of the pole's network */
void sim_relink(void);   /* call after loading */
void sim_tick(void);
float sun_level(void);
float wind_factor(void);

int unlocked(int machine);
int tool_unlocked(int tool);

/* ---- blueprints: copy a zone, paste it elsewhere ---- */
typedef struct { int placed, skipped; } BpResult;
int  bp_copy(int x0,int y0,int x1,int y1);   /* items captured, 0 = nothing */
/* mass delete: everything fully inside the zone goes to storage. Returns machines + pipes removed */
int  zone_erase(int x0,int y0,int x1,int y1,int *machines,int *pipes,int *skipped);
int  bp_valid(void);
void bp_size(int *w,int *h);
void bp_counts(int *buildings,int *pipes);
void bp_rotate(void);
double bp_cost(void);
void bp_paste(int ox,int oy,BpResult *r);
int  bp_nb(void), bp_np(void);
void bp_building(int i,int *type,int *rot,int *x,int *y);
void bp_pipe(int i,int *type,int *dir,int *x,int *y);

/* ---- pinned recipes, shown on screen while you build ---- */
#define MAXPIN 6
extern int PINS[MAXPIN], npins, pins_shown;
int  pin_find(int recipe);
int  pin_toggle(int recipe);  /* 1 pinned, 0 unpinned, -1 list full */
int research_state(int node); /* 0 locked, 1 available, 2 done */
int research_buy(int node);

void land_rect(int level, int *x0, int *y0, int *x1, int *y1);
int land_cost(int level);
int land_buy(void);
int in_land(int x, int y);

void footprint(int type, int rot, int *w, int *h);
int can_place(int type, int x, int y, int rot);
int place_building(int type, int x, int y, int rot); /* index or -1 */
void remove_at(int x, int y);
int building_at(int x, int y);
int place_pipe(int x, int y, int ptype, int dir);
int tool_cost(int tool);
int owned(int tool);

int wire_find(int a, int b);
int wire_limit(int type);
float wire_reach(int type_a,int type_b); /* longest wire between two machine types, in tiles (centre to centre) */
int wire_toggle(int a, int b); /* 1 added, 2 removed, 0 refused */
int uses_power(int type);
float power_cap(int type);
int can_accept(const Building *b, int item);
int any_side(int type);
int has_input(int type);
Mods poll_mods(void);
int pollution_tier(float p);
int reactor_toggle(int i);      /* start / SCRAM */
void reactor_override(int i);
int reactor_protected(int i);   /* a powered Control Room is on its network */
int can_delete(int x,int y);
void sim_offline(double seconds, OfflineReport *r);
#endif
