/* Screens, controls, HUD, recipe book. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "app.h"
#include "gfx.h"
#include "sim.h"
#include "render.h"
#include "save.h"
#include "planner.h"
#include <stdlib.h>

enum { SC_TITLE, SC_PLAY, SC_BUILD, SC_INSPECT, SC_MENU, SC_RESEARCH, SC_BOOK, SC_CALC, SC_STATS, SC_HELP, SC_CONFIRM, SC_ENV, SC_OFFLINE, SC_PLAN,
       SC_WORLDS, SC_NEWWORLD, SC_NAME, SC_WSET, SC_ITEMPICK };

#define C_TEXT RGB(226,224,236)
#define C_DIM  RGB(140,136,162)
#define C_ACC  RGB(255,172,84)
#define C_GOOD RGB(126,240,180)
#define C_BAD  RGB(255,108,104)
#define C_BLUE RGB(130,196,255)

static int screen, quit_flag;
static int del_slot=-1;
static void time_str(char *dst,size_t n,double s);
static void worlds_enter(void); static void wset_enter(void); static void ui2_input(float dt,const Pad *pad); static void ui2_draw(void);
static void itempick_open(int b); static void draw_pole(const Building *b,int bi);

static int has_save; /* cached: never poll the Memory Stick every frame */
static char save_path[256], base_path[256];
static unsigned prev_btn, pressed, held, released;
static float rep_t[4], ax_acc_x, ax_acc_y, clock_s;
static int dpad_step[4];
static View view;

static int tool, tool_rot;
static int dragging, last_x, last_y, cross_x, cross_y;
static int l_used, wire_from=-1, inspect_b=-1;
static int rng_b=-1; static float rng_t; /* reach ring shown for a moment after building a pole or generator */
static char toast[80]; static float toast_t; static int toast_bad;
static OfflineReport report;
static double last_wall;
static int env_page;
static float autosave_t;
static int zone_set, zone_x, zone_y;

static int menu_sel, build_tab, build_sel, res_sel, help_page, title_sel, confirm_kind;
static int back_from_book, help_back;

/* recipe book */
static int bk_sort_i, bk_sort_m, res_cat, res_sort;
static int bk_ord[256], bk_n, res_ord[96], res_n;
static int bk_mode, bk_item=I_COAL, bk_machine=B_COAL_DRILL, bk_focus, bk_link, bk_scroll;
#define NHIST 24
static struct { int mode,item,machine; } hist[NHIST];
static int nhist;
typedef struct { int mode, id, recipe; } Link;
#define MAXLINK 256
static Link links[MAXLINK];
static int nlink, bk_content_h, link_y[MAXLINK];
static int cur_recipe=-1; /* recipe whose card is being drawn */
/* calculator */
static int calc_item, calc_variant, calc_n=1, calc_scroll;

static void say(const char *s){ snprintf(toast,sizeof(toast),"%s",s); toast_t=2.4f; toast_bad=0; }
static void warn(const char *s){ say(s); toast_t=4.5f; toast_bad=1; }

/* ---------------------------------------------------------------- helpers */
static const char *money_str(double v){
  static char b[4][32]; static int k; char *s=b[k=(k+1)&3];
  if(W.mode && v>=SANDBOX_MONEY*0.5) snprintf(s,32,"INFINITE");
  else if(v>=1e12) snprintf(s,32,"$%.2fT",v/1e12);
  else if(v<10000) snprintf(s,32,"$%.0f",v);
  else if(v<1e6) snprintf(s,32,"$%.1fk",v/1e3);
  else if(v<1e9) snprintf(s,32,"$%.2fM",v/1e6);
  else snprintf(s,32,"$%.2fB",v/1e9);
  return s;
}
static const char *num(float v){
  static char b[8][24]; static int k; char *s=b[k=(k+1)&7];
  if(fabsf(v-floorf(v+0.5f))<0.005f) snprintf(s,24,"%.0f",v);
  else if(fabsf(v*10-floorf(v*10+0.5f))<0.05f) snprintf(s,24,"%.1f",v);
  else snprintf(s,24,"%.2f",v);
  return s;
}
static void panel(float x,float y,float w,float h){
  rect(x+3,y+4,w,h,RGBA(0,0,0,110));
  vgrad(x,y,w,h,RGBA(34,30,52,244),RGBA(16,14,28,248));
  frame(x,y,w,h,RGBA(150,132,190,150));
  hgrad(x+1,y+1,w/2,1,RGBA(255,170,90,220),RGBA(255,170,90,0));
}
static void row_hl(float x,float y,float w,float h){
  hgrad(x,y,w,h,RGBA(255,150,70,120),RGBA(255,150,70,20));
  rect(x,y,2,h,C_ACC);
}
static void titlebar(const char *s){
  vgrad(0,0,SCR_W,22,RGB(38,32,56),RGB(22,18,34));
  rect(0,22,SCR_W,1,RGBA(255,170,90,150));
  text2(8,4,C_ACC,2,s);
}
static void hintbar(const char *s){
  rect(0,SCR_H-13,SCR_W,13,RGBA(8,6,14,225));
  text(6,SCR_H-10,C_DIM,s);
}
static int nav(int sel,int n){
  if(n<=0) return 0;
  if(dpad_step[0]) sel=(sel+n-1)%n;
  if(dpad_step[1]) sel=(sel+1)%n;
  return sel;
}
/* settings that are not part of a factory (graphics level) */
static char cfg_path[310];
static int last_slot;
static void save_cfg(void){ FILE *f=fopen(cfg_path,"wb"); if(f){ fputc('D',f); fputc(gfx_level,f); fputc(last_slot,f); fclose(f); } }
static void load_cfg(void){ FILE *f=fopen(cfg_path,"rb"); if(f){ int a=fgetc(f), b=fgetc(f), c=fgetc(f);
  if(a=='C'&&(b==0||b==1)) gfx_set_level(b?2:0);        /* old file: only high or low */
  else if(a=='D'&&b>=0&&b<=2){ gfx_set_level(b); if(c>=0&&c<8) last_slot=c; }
  fclose(f); } }
#define NSLOTS 8
static int cur_slot; static SaveInfo slot_info[NSLOTS];
static void refresh_slots(void){
  int i; char p[300]; has_save=0;
  for(i=0;i<NSLOTS;i++){ slot_path(base_path,i,p,sizeof(p)); save_peek(p,&slot_info[i]); if(slot_info[i].exists) has_save=1; }
}
static void use_slot(int s){
  int changed=s!=last_slot;
  cur_slot=s; slot_path(base_path,s,save_path,sizeof(save_path)); last_slot=s;
  if(changed) save_cfg();
}
static int first_free_slot(void){ int i; for(i=0;i<NSLOTS;i++) if(!slot_info[i].exists) return i; return -1; }
static int do_save(void){
  int ok=save_game(save_path);
  if(ok) has_save=1;
  autosave_t=0;
  return ok;
}

/* tool list for each build tab */
#define TAB_SAND K_KINDS          /* only in sandbox worlds */
#define TAB_TOOLS (K_KINDS+1)
#define NTABS (K_KINDS+2)
static int tab_step(int t,int d){ do t=(t+d+NTABS)%NTABS; while(t==TAB_SAND && !W.mode); return t; }
static int tab_list(int tab,int *out){
  int n=0,m;
  if(tab==TAB_TOOLS){ out[n++]=T_PIPE; out[n++]=T_JUNCTION; out[n++]=T_BRIDGE; out[n++]=T_WIRE; out[n++]=T_COPY; out[n++]=T_PASTE; out[n++]=T_ERASE; return n; }
  for(m=1;m<B_COUNT;m++){
    int sb=MACHINES[m].research==SANDBOX_ONLY;
    if(m==B_RUIN) continue;
    if(tab==TAB_SAND ? sb : (!sb && MACHINES[m].kind==tab)) out[n++]=m;
  }
  return n;
}
static const char *tool_name(int t){
  if(t==T_PIPE) return "Pipe";
  if(t==T_JUNCTION) return "Junction";
  if(t==T_BRIDGE) return "Pipe Bridge";
  if(t==T_WIRE) return "Wire Tool";
  if(t==T_COPY) return "Copy Zone";
  if(t==T_PASTE) return "Paste Zone";
  if(t==T_ERASE) return "Erase Zone";
  return MACHINES[t].name;
}
static const char *tool_desc(int t){
  if(t==T_PIPE) return "Carries items and fluids, 12 per second. Hold X and move to lay a line. Side pipes merge in.";
  if(t==T_JUNCTION) return "Splits a line evenly between every pipe leading away from it.";
  if(t==T_BRIDGE) return "Lets two lines cross. Made for you when you drag straight across a pipe.";
  if(t==T_COPY) return "Mark two corners to copy every machine, pipe and wire inside. Then paste it anywhere, as often as you like.";
  if(t==T_PASTE) return "Places the last copied zone at the cursor. R turns it. Anything that does not fit or cost too much is skipped.";
  if(t==T_ERASE) return "Mark two corners to delete every machine, pipe and wire fully inside. It all goes to storage, so nothing is lost.";
  if(t==T_WIRE) return "Pick two machines to connect or disconnect them. A ring shows how far the wire can reach (MV Poles reach further). Power flows through everything wired together.";
  return t>0&&t<B_COUNT ? MACHINES[t].desc : "";
}


/* ---- list ordering: recipe book + research ---- */
static const char *IS_NAMES[]={"Default","A-Z","Price high","Price low","Research use"};
static const char *MS_NAMES[]={"Default","A-Z","Cost low","Cost high","Power use","Power made"};
static const char *RS_NAMES[]={"Default","A-Z","Cost low","Cost high"};
static float bk_key(int mode,int sort,int id){
  if(!mode) switch(sort){ case 2: return -ITEMS[id].value; case 3: return ITEMS[id].value; case 4: return -ITEMS[id].rp; }
  else switch(sort){ case 2: return (float)MACHINES[id].cost; case 3: return -(float)MACHINES[id].cost;
                     case 4: return -MACHINES[id].power; case 5: return -MACHINES[id].gen; }
  return 0;
}
static int bk_less(int mode,int sort,int a,int b){
  if(sort==1){
    int c=strcasecmp(mode?MACHINES[a].name:ITEMS[a].name, mode?MACHINES[b].name:ITEMS[b].name);
    if(c) return c<0;
  } else { float ka=bk_key(mode,sort,a), kb=bk_key(mode,sort,b); if(ka!=kb) return ka<kb; }
  return a<b;
}
static int machine_in_book(int m){ return MACHINES[m].research!=SANDBOX_ONLY || W.mode==1; }
static void bk_rebuild(void){
  int n=0,i,j,id, cnt=bk_mode?B_COUNT:I_COUNT, sort=bk_mode?bk_sort_m:bk_sort_i;
  for(id=1;id<cnt;id++){ if(bk_mode&&!machine_in_book(id)) continue;
    for(i=n;i>0&&bk_less(bk_mode,sort,id,bk_ord[i-1]);i--) bk_ord[i]=bk_ord[i-1];
    bk_ord[i]=id; n++; (void)j; }
  bk_n=n;
}
static int bk_pos(int id){ int i; for(i=0;i<bk_n;i++) if(bk_ord[i]==id) return i; return -1; }
static int res_less(int a,int b){
  if(res_sort==1){ int c=strcasecmp(RESEARCH[a].name,RESEARCH[b].name); if(c) return c<0; }
  else if(res_sort==2||res_sort==3){ int ca=RESEARCH[a].cost, cb=RESEARCH[b].cost; if(ca!=cb) return res_sort==2?ca<cb:ca>cb; }
  return a<b;
}
static void res_rebuild(void){
  int n=0,i,k;
  for(k=0;k<NRESEARCH&&n<96;k++){ if(res_cat&&RES_CAT[k]!=res_cat) continue;
    for(i=n;i>0&&res_less(k,res_ord[i-1]);i--) res_ord[i]=res_ord[i-1];
    res_ord[i]=k; n++; }
  res_n=n;
}
static int res_pos(int id){ int i; for(i=0;i<res_n;i++) if(res_ord[i]==id) return i; return -1; }

/* ---------------------------------------------------------------- book model */
static void book_push(void){
  if(nhist==NHIST){ memmove(hist,hist+1,sizeof(hist[0])*(NHIST-1)); nhist--; }
  hist[nhist].mode=bk_mode; hist[nhist].item=bk_item; hist[nhist].machine=bk_machine; nhist++;
}
static void book_goto(int mode,int id){
  bk_mode=mode; if(mode) bk_machine=id; else bk_item=id;
  bk_scroll=0; bk_link=0;
}
static void book_open(int mode,int id,int from){
  screen=SC_BOOK; back_from_book=from; nhist=0; bk_focus=0;
  if(id>0) book_goto(mode,id); else { bk_scroll=0; bk_link=0; }
}
static int variants(int item,int *out){
  int r,n=0; for(r=0;r<NRECIPES && n<8;r++) if(RECIPES[r].out[0].item==item||RECIPES[r].out[1].item==item) out[n++]=r;
  return n;
}
static void calc_open(int item){
  int v[8]; if(!variants(item,v)) { say("Nothing makes that"); return; }
  calc_item=item; calc_variant=0; calc_n=1; calc_scroll=0; screen=SC_CALC;
}

/* ---------------------------------------------------------------- play input */
static int cur_x(void){ return W.cam_x; }
static int cur_y(void){ return W.cam_y; }
/* footprint is centred on the cursor */
static void tool_origin(int *x,int *y){
  int w=1,h=1;
  if(tool>0&&tool<100) footprint(tool,tool_rot,&w,&h);
  *x=cur_x()-(w-1)/2; *y=cur_y()-(h-1)/2;
}
static void not_enough(int t){
  char s[80]; snprintf(s,sizeof(s),"Not enough money: %s costs $%d",tool_name(t),tool_cost(t)); say(s);
}
static int affordable(int t){ return owned(t)>0 || W.money>=tool_cost(t); }

static void paste_origin(int *ox,int *oy){
  int bw,bh; bp_size(&bw,&bh);
  *ox=cur_x()-bw/2; *oy=cur_y()-bh/2;
}
static void zone_click(void){
  int n,b,p; char s[80];
  if(!zone_set){ zone_set=1; zone_x=cur_x(); zone_y=cur_y(); say("Corner set. Move to the opposite corner and press X"); return; }
  n=bp_copy(zone_x,zone_y,cur_x(),cur_y()); zone_set=0;
  if(!n){ warn("Nothing in that zone"); return; }
  bp_counts(&b,&p);
  snprintf(s,sizeof(s),"Copied %d machines, %d pipes. X pastes, R turns it",b,p); say(s);
  tool=T_PASTE;
}
static void erase_click(void){
  int b,p,k; char s[80];
  if(!zone_set){ zone_set=1; zone_x=cur_x(); zone_y=cur_y(); say("Corner set. Move to the opposite corner and press X"); return; }
  zone_erase(zone_x,zone_y,cur_x(),cur_y(),&b,&p,&k); zone_set=0;
  if(!b&&!p&&!k){ warn("Nothing in that zone"); return; }
  if(k) snprintf(s,sizeof(s),"Deleted %d machines, %d pipes. %d locked",b,p,k);
  else snprintf(s,sizeof(s),"Deleted %d machines, %d pipes (in storage)",b,p);
  if(k) warn(s); else say(s);
}
static void paste_click(void){
  int ox,oy; BpResult r; char s[80];
  if(!bp_valid()){ warn("Nothing copied yet"); tool=T_COPY; return; }
  paste_origin(&ox,&oy);
  bp_paste(ox,oy,&r);
  if(!r.placed){ warn("Nothing fits there, or not enough money"); return; }
  if(r.skipped){ snprintf(s,sizeof(s),"Pasted %d. %d blocked or too expensive",r.placed,r.skipped); warn(s); }
  else { snprintf(s,sizeof(s),"Pasted %d",r.placed); say(s); }
}
static void wire_click(void){
  int b=building_at(cur_x(),cur_y());
  if(b<0||!uses_power(W.b[b].type)){ say("Choose a machine that uses or makes power"); return; }
  if(wire_from<0){ wire_from=b; return; }
  if(b==wire_from){ wire_from=-1; return; }
  switch(wire_toggle(wire_from,b)){
    case 1: say("Wired"); break;
    case 2: say("Wire removed"); break;
    default:
      if(W.b[wire_from].nwire>=wire_limit(W.b[wire_from].type)||W.b[b].nwire>=wire_limit(W.b[b].type)) say("That machine has too many wires");
      else if(W.nwires>=W.lim_w) say("Wire limit for the whole factory reached");
      else say("Too far away. The ring shows the reach");
  }
  wire_from=-1;
}
static void place_press(void){
  int x,y; tool_origin(&x,&y);
  if(tool==T_WIRE){ wire_click(); return; }
  if(tool==T_COPY){ zone_click(); return; }
  if(tool==T_ERASE){ erase_click(); return; }
  if(tool==T_PASTE){ paste_click(); return; }
  if(tool==T_PIPE||tool==T_JUNCTION||tool==T_BRIDGE){
    int pt=tool==T_PIPE?P_PIPE:tool==T_JUNCTION?P_JUNCTION:P_BRIDGE;
    if(building_at(x,y)>=0||!in_land(x,y)){ say("Cannot build there"); return; }
    if(!affordable(tool)){ not_enough(tool); return; }
    place_pipe(x,y,pt,tool_rot);
    return;
  }
  if(!can_place(tool,x,y,tool_rot)){ say(in_land(x,y)?"No room there":"Outside your plot. Buy land in the START menu"); return; }
  if(!affordable(tool)){ not_enough(tool); return; }
  { int nb=place_building(tool,x,y,tool_rot);
    if(nb<0) warn("Machine limit reached. Raise it in START > World Settings");
    else if(tool==B_SB_SOURCE){ itempick_open(nb); }
    else if(tool==B_POLE||MACHINES[tool].kind==K_POWER){ rng_b=nb; rng_t=5.0f; } }
}
/* cursor moved by one tile while X is held with the pipe tool */
static void drag_pipe(int fx,int fy,int tx,int ty){
  int d = tx>fx?0 : ty>fy?1 : tx<fx?2 : 3;
  Pipe *from=&W.pipe[fy][fx], *to=&W.pipe[ty][tx];
  tool_rot=d;
  if(from->type==P_PIPE){
    if(cross_x==fx && cross_y==fy){
      /* we are leaving a pipe we crossed */
      if((from->dir&1)!=(d&1)){
        if(affordable(T_BRIDGE)) place_pipe(fx,fy,P_BRIDGE,d); else not_enough(T_BRIDGE);
      } else from->dir=d;
      cross_x=-1;
    } else place_pipe(fx,fy,P_PIPE,d);
  }
  if(building_at(tx,ty)>=0||!in_land(tx,ty)) return;
  if(to->type==P_PIPE && (to->dir&1)!=(d&1)){ cross_x=tx; cross_y=ty; return; }
  if(to->type==P_JUNCTION||to->type==P_BRIDGE) return;
  if(!to->type && !affordable(T_PIPE)){ not_enough(T_PIPE); return; }
  place_pipe(tx,ty,P_PIPE,d);
}

static void move_cursor(int dx,int dy){
  int nx=W.cam_x+dx, ny=W.cam_y+dy;
  if(nx<0||ny<0||nx>=MW||ny>=MH) return;
  last_x=W.cam_x; last_y=W.cam_y;
  W.cam_x=nx; W.cam_y=ny;
  if(held&BTN_SQUARE) remove_at(nx,ny);
  else if(dragging){
    if(tool==T_PIPE) drag_pipe(last_x,last_y,nx,ny);
    else if(tool>0&&tool<100){
      /* paint machines in a row: only where one fits and is affordable */
      int x,y; tool_origin(&x,&y);
      if(can_place(tool,x,y,tool_rot)&&affordable(tool)) place_building(tool,x,y,tool_rot);
    }
  }
}

static void rotate_here(void){
  int b=building_at(cur_x(),cur_y());
  if(b>=0){
    Building *s=&W.b[b];
    int w,h,nw,nh; footprint(s->type,s->rot,&w,&h); footprint(s->type,(s->rot+1)&3,&nw,&nh);
    s->rot=(s->rot+((w==nw&&h==nh)?1:2))&3;
    sim_relink();
  } else if(W.pipe[cur_y()][cur_x()].type){
    Pipe *p=&W.pipe[cur_y()][cur_x()]; p->dir=(p->dir+1)&3; sim_relink();
  }
}
static void pick_here(void){
  int b=building_at(cur_x(),cur_y());
  if(b>=0){ tool=W.b[b].type; tool_rot=W.b[b].rot; if(!unlocked(tool)) tool=0; }
  else if(W.pipe[cur_y()][cur_x()].type){
    int t=W.pipe[cur_y()][cur_x()].type; tool=t==P_PIPE?T_PIPE:t==P_JUNCTION?T_JUNCTION:T_BRIDGE; tool_rot=W.pipe[cur_y()][cur_x()].dir;
  } else say("Point at something to copy it");
}


/* ---------------------------------------------------------------- PC mouse + keyboard */
int plat_pc=0;
static float pcx=60,pcy=60;            /* free camera centre, in tiles (PC only) */
static float pmx,pmy; static unsigned prev_keys;
static int tile_px(void){ return zoom_tile(W.zoom); }
static void clamp_cam(void){ if(pcx<0)pcx=0; if(pcx>MW)pcx=MW; if(pcy<0)pcy=0; if(pcy>MH)pcy=MH; }
static void snap_cam(void){ view.cx=pcx=W.cam_x+0.5f; view.cy=pcy=W.cam_y+0.5f; }
/* zoom one step, keeping the tile under (mx,my) where it is */
static void zoom_at(int dir,float mx,float my){
  int z=W.zoom+dir; float wx,wy;
  if(z<ZOOM_MIN||z>ZOOM_MAX) return;
  wx=(mx-SCR_W*0.5f)/tile_px()+pcx; wy=(my-SCR_H*0.5f)/tile_px()+pcy;
  W.zoom=z;
  pcx=wx-(mx-SCR_W*0.5f)/tile_px(); pcy=wy-(my-SCR_H*0.5f)/tile_px();
  clamp_cam(); view.cx=pcx; view.cy=pcy;
}
/* walk the build cursor to the tile under the mouse one step at a time,
   so a fast drag still lays every pipe and paints every machine */
static void pc_aim(float mx,float my){
  int tx=(int)floorf((mx-SCR_W*0.5f)/tile_px()+pcx), ty=(int)floorf((my-SCR_H*0.5f)/tile_px()+pcy), guard=0;
  if(tx<0)tx=0;
  if(ty<0)ty=0;
  if(tx>=MW)tx=MW-1;
  if(ty>=MH)ty=MH-1;
  while((W.cam_x!=tx||W.cam_y!=ty)&&guard++<400){
    int dx=tx-W.cam_x, dy=ty-W.cam_y, ox=W.cam_x, oy=W.cam_y;
    if(abs(dx)>=abs(dy)) move_cursor(dx>0?1:-1,0); else move_cursor(0,dy>0?1:-1);
    if(W.cam_x==ox&&W.cam_y==oy) break;
  }
}

static void play_input(float dt,const Pad *pad){
  int mx=dpad_step[3]?1:0, my=dpad_step[1]?1:0;
  if(dpad_step[2]) mx=-1;
  if(dpad_step[0]) my=-1;
  if(plat_pc){
    mx=my=0;                       /* WASD / arrows pan the view instead */
    if(pad->mouse_in) pc_aim(pad->mx,pad->my);
  } else if(held&BTN_L){
    if(dpad_step[0] && W.zoom<ZOOM_MAX){ W.zoom++; }
    if(dpad_step[1] && W.zoom>ZOOM_MIN){ W.zoom--; }
    if(held&(BTN_UP|BTN_DOWN|BTN_LEFT|BTN_RIGHT)) l_used=1;
    mx=my=0;
  }
  /* analog nub: fast travel */
  {
    float ax=fabsf(pad->ax)>0.28f?pad->ax:0, ay=fabsf(pad->ay)>0.28f?pad->ay:0;
    ax_acc_x+=ax*fabsf(ax)*dt*38; ax_acc_y+=ay*fabsf(ay)*dt*38;
    if(!ax) ax_acc_x=0;
    if(!ay) ax_acc_y=0;
  }
  if(pressed&BTN_CROSS){
    cross_x=-1;
    if(tool){ place_press(); dragging=tool<T_WIRE; }
    else {
      int b=building_at(cur_x(),cur_y());
      if(b>=0 && W.b[b].type!=B_CRANK){ inspect_b=b; screen=SC_INSPECT; return; }
      if(b<0) say("TRIANGLE opens the build menu");
    }
  }
  if(!(held&BTN_CROSS)) dragging=0;
  if(pressed&BTN_SQUARE){
    if(!can_delete(cur_x(),cur_y())) warn(W.b[building_at(cur_x(),cur_y())].type==B_RUIN?"Seal the melted core with Concrete first":"Shut the reactor down and let it cool first");
    else remove_at(cur_x(),cur_y());
  }
  if(mx) move_cursor(mx,0);
  if(my) move_cursor(0,my);
  while(ax_acc_x>=1){ move_cursor(1,0); ax_acc_x-=1; }
  while(ax_acc_x<=-1){ move_cursor(-1,0); ax_acc_x+=1; }
  while(ax_acc_y>=1){ move_cursor(0,1); ax_acc_y-=1; }
  while(ax_acc_y<=-1){ move_cursor(0,-1); ax_acc_y+=1; }

  if(pressed&BTN_R){
    if(tool==T_PASTE) bp_rotate();
    else if(tool) tool_rot=(tool_rot+1)&3; else rotate_here();
  }
  if(pressed&BTN_L) l_used=0;
  if((released&BTN_L) && !l_used) pick_here();
  if(pressed&BTN_CIRCLE){
    if(wire_from>=0) wire_from=-1;
    else if(zone_set) zone_set=0;
    else if(tool) tool=0;
    else {
      int b=building_at(cur_x(),cur_y());
      if(b>=0){ inspect_b=b; screen=SC_INSPECT; }
    }
  }
  if(pressed&BTN_TRIANGLE){ screen=SC_BUILD; dragging=0; }
  if(pressed&BTN_START){ screen=SC_MENU; menu_sel=0; }
  if(pressed&BTN_SELECT){
    int b=building_at(cur_x(),cur_y());
    if(b>=0) book_open(1,W.b[b].type,SC_PLAY);
    else if(tool>0&&tool<100) book_open(1,tool,SC_PLAY);
    else book_open(0,0,SC_PLAY);
  }
}

/* ---------------------------------------------------------------- menus input */
static const char *MENU_ITEMS[]={"Resume","Recipe Book","Planner","Research","Pollution & Weather","Buy Land","Statistics","World Settings","Auto-wire","Pinned Recipes","Graphics","How to Play","Save Game","Save & Quit to Title"};
#define NMENU 14

/* time passed while the game was closed or the PSP was asleep */
static int apply_offline(double away){
  if(away<OFFLINE_MIN) return 0;
  sim_offline(away,&report);
  screen=SC_OFFLINE; dragging=0;
  do_save(); /* bank it, and restart the clock */
  return 1;
}
static void continue_game(void){
  int r;
  if(!slot_info[cur_slot].exists){ int i; for(i=0;i<NSLOTS;i++) if(slot_info[i].exists){ use_slot(i); break; } }
  r=load_game(save_path);
  if(!r){ say("That save could not be read"); return; }
  screen=SC_PLAY; tool=0; wire_from=-1; autosave_t=0; zone_set=0;
  snap_cam();
  last_wall=wall_clock();
  if(r==2) say("Old save upgraded to the new format");
  else if(W.saved_at>0) apply_offline(last_wall-W.saved_at);
}
static int pl_sel;
static void plan_enter(void);
static void plan_input(float dt,const Pad *pad);
static void draw_plan(void);
static void create_world(int slot,int mode,const char *name){
  use_slot(slot);
  pl_clear(); sim_new(); if(mode) sim_new_sandbox();
  if(name&&name[0]) snprintf(W.name,sizeof(W.name),"%s",name); else snprintf(W.name,sizeof(W.name),"%s %d",mode?"Sandbox":"World",slot+1);
  tool=0; wire_from=-1; zone_set=0; autosave_t=0; last_wall=wall_clock();
  help_page=0; help_back=SC_PLAY; screen=SC_HELP; snap_cam();
}
static void new_game(void){
  int s=first_free_slot();
  if(s<0){ warn("All 8 world slots are used. Delete one under Worlds"); return; }
  create_world(s,0,NULL);
}
static int title_count(void){ return has_save?4:3; }

static void input_screen(float dt,const Pad *pad){
  switch(screen){
    case SC_TITLE: {
      int has=has_save;
      title_sel=nav(title_sel,title_count());
      if(pressed&(BTN_CROSS|BTN_START)){
        int c=has?title_sel:title_sel+1;
        if(c==0) continue_game();
        else if(c==1) new_game();
        else if(c==2) worlds_enter();
        else { help_page=0; help_back=SC_TITLE; screen=SC_HELP; }
      }
    } break;
    case SC_CONFIRM:
      if(confirm_kind==2){
        if(pressed&BTN_CROSS){
          char p[300]; slot_path(base_path,del_slot,p,sizeof(p)); save_delete(p); refresh_slots();
          if(cur_slot==del_slot){ int i; for(i=0;i<NSLOTS;i++) if(slot_info[i].exists){ use_slot(i); break; } }
          screen=SC_WORLDS;
        }
        if(pressed&BTN_CIRCLE) screen=SC_WORLDS;
        break;
      }
      if(pressed&BTN_CROSS) new_game();
      if(pressed&BTN_CIRCLE) screen=SC_TITLE;
      break;
    case SC_WORLDS: case SC_NEWWORLD: case SC_NAME: case SC_WSET: case SC_ITEMPICK: ui2_input(dt,pad); break;
    case SC_PLAY: play_input(dt,pad); break;
    case SC_BUILD: {
      int list[B_COUNT], n;
      if((pressed&BTN_L)||dpad_step[2]){ build_tab=tab_step(build_tab,-1); build_sel=0; }
      if((pressed&BTN_R)||dpad_step[3]){ build_tab=tab_step(build_tab,1); build_sel=0; }
      n=tab_list(build_tab,list);
      build_sel=nav(build_sel,n);
      if(pressed&BTN_CROSS){
        int t=list[build_sel];
        if(!tool_unlocked(t)) say("Locked. Unlock it under START > Research");
        else if(t==T_PASTE && !bp_valid()){ tool=T_COPY; zone_set=0; wire_from=-1; screen=SC_PLAY; warn("Nothing copied yet. Mark a zone first"); }
        else { tool=t; wire_from=-1; zone_set=0; screen=SC_PLAY; }
      }
      if((pressed&BTN_SELECT)&&list[build_sel]<100) book_open(1,list[build_sel],SC_BUILD);
      if(pressed&(BTN_CIRCLE|BTN_TRIANGLE)) screen=SC_PLAY;
    } break;
    case SC_INSPECT: {
      Building *b=&W.b[inspect_b];
      if(!b->type || (pressed&BTN_CIRCLE)){ screen=SC_PLAY; break; }
      if(b->type==B_SB_SOURCE && (pressed&BTN_CROSS)){ itempick_open(inspect_b); break; }
      if(b->type==B_POLE){ if(pressed&(BTN_CROSS|BTN_SELECT)) screen=SC_PLAY; break; }
      if(pressed&(BTN_CROSS|BTN_SELECT)) book_open(1,b->type,SC_INSPECT);
      if(b->type==B_RCORE){
        if(pressed&BTN_TRIANGLE){
          int running=b->pad&RX_RUN, k, cool=0;
          for(k=0;k<3;k++) if(b->in[k].item==I_DISTILLED) cool=b->in[k].n;
          if(!running && cool<8 && !(b->pad&RX_OVERRIDE)) warn("Interlock: pipe in Distilled Water first");
          else if(!reactor_toggle(inspect_b)) warn("Too hot to restart. Let it cool");
          else say(running?"SCRAM - reactor shut down":"Reactor started");
        }
        if(pressed&BTN_SQUARE){ reactor_override(inspect_b); if(b->pad&RX_OVERRIDE) warn("SAFETY OVERRIDE ON: no auto SCRAM"); else say("Safety systems restored"); }
      } else if(b->type!=B_RUIN){
        if(pressed&BTN_SQUARE){
          memset(b->in,0,sizeof(b->in)); memset(b->out,0,sizeof(b->out)); b->recipe=-1; b->progress=0; say("Emptied");
        }
        if(pressed&BTN_TRIANGLE){ tool=b->type; tool_rot=b->rot; screen=SC_PLAY; }
      }
    } break;
    case SC_MENU:
      menu_sel=nav(menu_sel,NMENU);
      if(pressed&(BTN_CIRCLE|BTN_START)) screen=SC_PLAY;
      if(pressed&BTN_CROSS) switch(menu_sel){
        case 0: screen=SC_PLAY; break;
        case 1: book_open(0,0,SC_MENU); break;
        case 2: plan_enter(); break;
        case 3: screen=SC_RESEARCH; break;
        case 4: screen=SC_ENV; env_page=0; break;
        case 5:
          if(W.land+1>=LAND_LEVELS) say("You already own all the land");
          else if(land_buy()) say("Plot expanded"); else say("Not enough money");
          break;
        case 6: screen=SC_STATS; break;
        case 7: wset_enter(); break;
        case 8: W.autowire=!W.autowire; break;
        case 9: pins_shown=!pins_shown; say(pins_shown?"Pinned recipes shown":"Pinned recipes hidden"); break;
        case 10: gfx_set_level((gfx_level+1)%3); save_cfg(); say(gfx_level==2?"Low graphics: flat blocks, fastest":gfx_level==1?"Medium graphics: machines, no animation":"High graphics"); break;
        case 11: help_page=0; help_back=SC_MENU; screen=SC_HELP; break;
        case 12: say(do_save()?"Game saved":"Save FAILED - check the Memory Stick"); break;
        case 13: if(do_save()){ refresh_slots(); screen=SC_TITLE; title_sel=0; } else say("Save FAILED - not quitting"); break;
      }
      break;
    case SC_RESEARCH:
      res_rebuild();
      if(pressed&BTN_L) res_cat=(res_cat+RC_COUNT-1)%RC_COUNT;
      if(pressed&BTN_R) res_cat=(res_cat+1)%RC_COUNT;
      if(pressed&BTN_TRIANGLE) res_sort=(res_sort+1)%4;
      if(pressed&(BTN_L|BTN_R|BTN_TRIANGLE)) res_rebuild();
      if(res_n){ int p=res_pos(res_sel); if(p<0) p=0; res_sel=res_ord[nav(p,res_n)]; }
      else { if(pressed&(BTN_CIRCLE)) screen=SC_MENU; break; }
      if(pressed&BTN_CROSS){
        int st=research_state(res_sel);
        if(st==2) say("Already researched");
        else if(st==0) say("Research the earlier step first");
        else if(research_buy(res_sel)) say("Unlocked!");
        else if(RESEARCH[res_sel].clean && W.pollution>=RESEARCH[res_sel].clean) warn("Air too dirty for this research");
        else say("Not enough research points");
      }
      if(pressed&BTN_CIRCLE) screen=SC_MENU;
      if(pressed&BTN_START) screen=SC_PLAY;
      break;
    case SC_BOOK: {
      bk_rebuild();
      if(pressed&(BTN_L|BTN_R)){ bk_mode=!bk_mode; bk_scroll=0; bk_link=0; bk_focus=0; nhist=0; bk_rebuild(); }
      if(pressed&BTN_TRIANGLE){
        if(bk_mode) bk_sort_m=(bk_sort_m+1)%6; else bk_sort_i=(bk_sort_i+1)%5;
        bk_scroll=0; bk_rebuild();
      }
      if(!bk_focus){
        int *idp = bk_mode?&bk_machine:&bk_item, id=*idp, old=id, p=bk_pos(id);
        if(bk_n){ if(p<0) p=0; id=bk_ord[nav(p,bk_n)]; }
        *idp=id;
        if(id!=old){ bk_scroll=0; bk_link=0; }
        if((pressed&BTN_CROSS)||dpad_step[3]){ if(nlink) bk_focus=1; }
        if(pressed&BTN_CIRCLE) screen=back_from_book;
      } else {
        if(nlink){
          bk_link=nav(bk_link,nlink);
          if(pressed&BTN_CROSS){ book_push(); book_goto(links[bk_link].mode,links[bk_link].id); }
        }
        if(dpad_step[2]) bk_focus=0;
        if(pressed&BTN_CIRCLE){
          if(nhist){ nhist--; bk_mode=hist[nhist].mode; bk_item=hist[nhist].item; bk_machine=hist[nhist].machine; bk_scroll=0; bk_link=0; }
          else bk_focus=0;
        }
      }
      if(pressed&BTN_SQUARE){
        if(!bk_mode) calc_open(bk_item);
        else {
          int r; for(r=0;r<NRECIPES;r++) if(RECIPES[r].machine==bk_machine){ calc_open(RECIPES[r].out[0].item); break; }
          if(r==NRECIPES) say("This machine has no recipe to plan");
        }
      }
      if(pressed&BTN_SELECT){
        int r=-1;
        if(nlink && bk_focus) r=links[bk_link].recipe;
        else if(nlink) r=links[0].recipe;
        if(r<0) say("Press X, move onto a recipe, then SELECT to pin it");
        else switch(pin_toggle(r)){
          case 1: say("Pinned. It stays on screen while you build"); break;
          case 0: say("Unpinned"); break;
          default: warn("Pin limit reached. Unpin one first");
        }
      }
      if(pressed&BTN_START) screen=back_from_book;
    } break;
    case SC_PLAN: plan_input(dt,pad); break;
    case SC_CALC: {
      int v[8], nvn=variants(calc_item,v);
      if(dpad_step[2] && calc_n>1) calc_n--;
      if(dpad_step[3] && calc_n<99) calc_n++;
      if((pressed&BTN_L)&&nvn){ calc_variant=(calc_variant+nvn-1)%nvn; calc_scroll=0; }
      if((pressed&BTN_R)&&nvn){ calc_variant=(calc_variant+1)%nvn; calc_scroll=0; }
      if(dpad_step[0]&&calc_scroll>0) calc_scroll--;
      if(dpad_step[1]) calc_scroll++;
      if(pressed&BTN_SQUARE){
        Plan p; plan_build(v[calc_variant],1,&p);
        if(p.whole) calc_n=p.whole; else say("No small whole-number ratio for this one");
      }
      if((pressed&BTN_TRIANGLE)&&nvn){
        int i; pl_clear(); pl_build_chain(v[calc_variant],calc_n);
        if(PLAN.n){ pl_sel=0; plan_enter(); say("Sent to the planner"); }
        (void)i;
      }
      if(pressed&(BTN_CIRCLE|BTN_SELECT)) screen=SC_BOOK;
    } break;
    case SC_STATS: if(pressed&(BTN_CIRCLE|BTN_CROSS)) screen=SC_MENU; break;
    case SC_ENV:
      if((pressed&(BTN_L|BTN_R|BTN_CROSS))||dpad_step[2]||dpad_step[3]) env_page=!env_page;
      if(pressed&BTN_CIRCLE) screen=SC_MENU;
      if(pressed&BTN_START) screen=SC_PLAY;
      break;
    case SC_OFFLINE: if(pressed&(BTN_CROSS|BTN_CIRCLE|BTN_START)) screen=SC_PLAY; break;
    case SC_HELP:
      if(dpad_step[2]&&help_page>0) help_page--;
      if(dpad_step[3]&&help_page<3) help_page++;
      if(pressed&BTN_CROSS){ if(help_page<3) help_page++; else screen=help_back; }
      if(pressed&BTN_CIRCLE) screen=help_back;
      break;
  }
}

static int playing_screen(void);
static void pc_choose(int t){
  tool=t; wire_from=-1; zone_set=0;
  if(!tool_unlocked(t)){ tool=0; say("Locked. Unlock it under M > Research"); }
  else if(t==T_PASTE && !bp_valid()){ tool=T_COPY; warn("Nothing copied yet. Mark a zone first"); }
}
/* turn mouse and keys into the pad buttons the rest of the game understands */
static unsigned pc_buttons(const Pad *pad){
  unsigned b=pad->buttons, kp=pad->keys&~prev_keys;
  int play=screen==SC_PLAY;
  prev_keys=pad->keys;
  if(pad->mbtn&1) b|=BTN_CROSS;
  if(pad->mbtn&2) b|=play?BTN_SQUARE:BTN_CIRCLE;
  if(kp&KEY_ESC){
    if(play && !(tool||wire_from>=0||zone_set)) b|=BTN_START; else b|=BTN_CIRCLE;
  }
  if(play){
    if(kp&KEY_C) pc_choose(T_COPY);
    if(kp&KEY_V) pc_choose(T_PASTE);
    if(kp&KEY_PLUS) zoom_at(1,SCR_W*0.5f,SCR_H*0.5f);
    if(kp&KEY_MINUS) zoom_at(-1,SCR_W*0.5f,SCR_H*0.5f);
  }
  return b;
}
static void pc_camera(const Pad *pad,float dt){
  float sp=(pad->keys&KEY_SHIFT?900.f:450.f)/tile_px()*dt;
  if(pad->buttons&BTN_LEFT) pcx-=sp;
  if(pad->buttons&BTN_RIGHT) pcx+=sp;
  if(pad->buttons&BTN_UP) pcy-=sp;
  if(pad->buttons&BTN_DOWN) pcy+=sp;
  if((pad->mbtn&4) && pad->mouse_in){ pcx-=(pad->mx-pmx)/tile_px(); pcy-=(pad->my-pmy)/tile_px(); }
  pmx=pad->mx; pmy=pad->my;
  if(pad->wheel && pad->mouse_in){ int n=abs(pad->wheel); while(n--) zoom_at(pad->wheel>0?1:-1,pad->mx,pad->my); }
  clamp_cam(); view.cx=pcx; view.cy=pcy;
}

void app_input(const Pad *pad,float dt){
  static const unsigned DIR[4]={BTN_UP,BTN_DOWN,BTN_LEFT,BTN_RIGHT};
  int i;
  held=plat_pc?pc_buttons(pad):pad->buttons; pressed=held&~prev_btn; released=prev_btn&~held; prev_btn=held;
  for(i=0;i<4;i++){
    dpad_step[i]=0;
    if(pressed&DIR[i]){ dpad_step[i]=1; rep_t[i]=0.24f; }
    else if(held&DIR[i]){ rep_t[i]-=dt; if(rep_t[i]<=0){ dpad_step[i]=1; rep_t[i]+=0.065f; if(rep_t[i]<0) rep_t[i]=0.065f; } }
  }
  if(plat_pc){
    if(screen==SC_PLAY) pc_camera(pad,dt);
    else if(pad->wheel) dpad_step[pad->wheel>0?0:1]=1;   /* wheel scrolls menus */
    pmx=pad->mx; pmy=pad->my;
  }
  {
    /* the PSP's sleep switch stops the game but not the clock */
    double now=wall_clock(), gap=now-last_wall;
    last_wall=now;
    if(gap>=OFFLINE_MIN && playing_screen()){ apply_offline(gap); return; }
  }
  input_screen(dt,pad);
}

/* ---------------------------------------------------------------- tick */
static int playing(void){ return screen!=SC_TITLE && screen!=SC_CONFIRM && screen!=SC_WORLDS && screen!=SC_NEWWORLD && screen!=SC_NAME && !(screen==SC_HELP&&help_back==SC_TITLE); }
static int playing_screen(void){ return playing(); }
void app_tick(void){
  if(!playing()) return;
  S.crank=-1;
  if(screen==SC_PLAY && !tool && (held&BTN_CROSS)){
    int b=building_at(cur_x(),cur_y());
    if(b>=0 && W.b[b].type==B_CRANK) S.crank=b;
  }
  /* the help pages pause the factory, everything else keeps running */
  if(screen==SC_HELP||screen==SC_OFFLINE) return;
  sim_tick();
  if(S.events&EV_ALERT){ warn(S.alert); S.events&=~EV_ALERT; }
  if(S.events&EV_GOAL){ say(S.message); S.events&=~EV_GOAL; }
  autosave_t+=TICK;
  if(autosave_t>60 && screen==SC_PLAY && !dragging){ say(do_save()?"Autosaved":"Autosave failed"); }
}

/* ---------------------------------------------------------------- HUD */
static void chip(float x,float y,float w,const char *label,const char *val,uint32_t vc){
  vgrad(x,y,w,20,RGBA(32,28,50,230),RGBA(14,12,24,230));
  frame(x,y,w,20,RGBA(140,124,180,110));
  text(x+4,y+2,C_DIM,label);
  text(x+4,y+11,vc,val);
}
static uint32_t tier_color(int t){
  static const uint32_t c[PT_COUNT]={RGB(130,255,190),RGB(200,236,160),RGB(250,224,110),RGB(255,170,80),RGB(255,112,90),RGB(255,80,170)};
  return c[t];
}
static const char *status_str(const Building *s){
  const MachineDef *m=&MACHINES[s->type];
  if(s->status==ST_IRRADIATED) return "irradiated";
  if(s->type==B_RUIN) return "SEAL WITH CONCRETE";
  if(s->type==B_RCORE) return (s->pad&RX_RUN)?(s->status==ST_BLOCKED?"NO COOLANT":s->status==ST_NOINPUT?"needs fuel rod":"running"):"shut down";
  if(m->power>0 && !s->nwire) return "not wired";
  if(s->type==B_CRANK) return "hold X to crank";
  if(s->type==B_POLE) return "power pole";
  switch(s->status){
    case ST_WORKING: return "working";
    case ST_NOPOWER: return "low power";
    case ST_BLOCKED: return "output blocked";
    case ST_NOINPUT: return "waiting for input";
    case ST_WEATHER: return W.weather==WX_ACID?"acid rain":"too polluted to grow";
    case ST_DIRTY: return "air too dirty (40%+)";
  }
  return "idle";
}
static uint32_t status_color(const Building *s){
  if(s->type==B_RUIN) return C_BAD;
  if(s->status==ST_WORKING) return C_GOOD;
  if(s->status==ST_NOINPUT||s->status==ST_IDLE) return C_DIM;
  return C_BAD;
}
/* one pinned recipe as a single compact line; returns its width */
static int pin_row(int x,int y,int ri,int draw){
  const Recipe *rc=&RECIPES[ri]; const MachineDef *m=&MACHINES[rc->machine];
  int k, cx=x, first=1; char b[16];
  if(draw) text(cx,y,C_ACC,m->name);
  cx+=text_w(m->name)+8;
  for(k=0;k<3;k++) if(rc->in[k].item){
    if(!first){ if(draw) text(cx,y,C_DIM,"+"); cx+=8; }
    snprintf(b,sizeof(b),"%d",rc->in[k].n); if(draw) text(cx,y,C_TEXT,b); cx+=text_w(b)+2;
    if(draw){ draw_item(rc->in[k].item,cx+4,y+3,4.5f); }
    cx+=12; first=0;
  }
  if(draw){ text(cx,y,C_ACC,">"); }
  cx+=10;
  for(k=0;k<2;k++) if(rc->out[k].item){
    snprintf(b,sizeof(b),"%d",rc->out[k].n); if(draw) text(cx,y,C_GOOD,b); cx+=text_w(b)+2;
    if(draw){ draw_item(rc->out[k].item,cx+4,y+3,4.5f); }
    cx+=12;
  }
  snprintf(b,sizeof(b),"%ss",num(rc->time)); if(draw) text(cx,y,C_DIM,b); cx+=text_w(b);
  return cx-x;
}
static void draw_pins(void){
  int i, w=0, y0=tool?70:42;
  if(!pins_shown||!npins) return;
  for(i=0;i<npins;i++){ int rw=pin_row(0,0,PINS[i],0); if(rw>w) w=rw; }
  rect(3,y0,w+10,npins*12+6,RGBA(14,12,24,205)); rect(3,y0,2,npins*12+6,C_BLUE);
  for(i=0;i<npins;i++) pin_row(8,y0+4+i*12,PINS[i],1);
}
static void draw_hud(void){
  char b[96];
  float d=sun_level();
  int bi;
  chip(3,3,70,W.mode?"SANDBOX":"MONEY",money_str(W.money),W.mode?RGB(110,200,255):C_GOOD);
  if(W.mode) snprintf(b,sizeof(b),"all unlocked");
  else snprintf(b,sizeof(b),"%.0f  +%.1f/s",W.rp,S.rp_rate);
  chip(76,3,112,!W.mode&&S.labs&&W.rp>=S.rp_cap?"RESEARCH (CAPPED)":"RESEARCH",b,!W.mode&&S.labs&&W.rp>=S.rp_cap?C_BAD:C_BLUE);
  snprintf(b,sizeof(b),"%.0f / %.0f kMF",S.demand,S.gen_cap);
  chip(191,3,110,"POWER USE / MAX",b,S.demand>S.gen_cap+0.5f?C_BAD:RGB(255,222,110));
  snprintf(b,sizeof(b),"%.1f%%",W.pollution);
  chip(304,3,62,TIERS[pollution_tier(W.pollution)].name,b,tier_color(pollution_tier(W.pollution)));
  snprintf(b,sizeof(b),"%s/s",money_str(S.income_rate));
  chip(369,3,76,"INCOME",b,C_GOOD);
  vgrad(448,3,29,20,RGBA(32,28,50,230),RGBA(14,12,24,230));
  if(d>0){ glow(462,13,13,RGBA(255,200,90,150)); disc(462,13,5,RGB(255,236,170),RGB(255,176,70),12); }
  else { disc(462,13,5,RGB(220,228,255),RGB(150,164,210),12); disc(465,11,4.4f,RGB(22,19,36),RGB(22,19,36),12); }

  if(W.goal<NGOALS){
    const GoalDef *g=&GOALS[W.goal]; int have=-1;
    if(g->type==G_SOLD) have=W.sold[g->arg];
    if(have>=0) snprintf(b,sizeof(b),"GOAL: %s (%d/%d)",g->text,have,g->amount);
    else snprintf(b,sizeof(b),"GOAL: %s",g->text);
    rect(3,26,text_w(b)+8,12,RGBA(14,12,24,205)); rect(3,26,2,12,C_ACC);
    text(8,28,C_TEXT,b);
  }

  /* what is under the cursor */
  bi=building_at(cur_x(),cur_y());
  if(bi>=0 && !tool){
    const Building *s=&W.b[bi]; const MachineDef *m=&MACHINES[s->type];
    const char *st=status_str(s);
    rect(3,SCR_H-31,290,15,RGBA(14,12,24,220));
    text(8,SCR_H-27,C_TEXT,m->name);
    text(8+text_w(m->name)+8,SCR_H-27,status_color(s),st);
  }
  { /* weather, and alarms that stay up while the danger lasts */
    const char *wx=WEATHER[W.weather].name;
    int w=text_w(wx)+8;
    rect(SCR_W-3-w,26,w,12,RGBA(14,12,24,205)); text_r(SCR_W-7,28,W.weather>=WX_ACID?C_BAD:C_BLUE,wx);
    if((S.hot_reactors||S.ruins) && fmodf(clock_s,0.8f)<0.55f){
      const char *a=S.ruins?"RADIATION":"REACTOR HOT";
      w=text_w(a)+10; rect(SCR_W-3-w,40,w,13,RGBA(150,20,20,235)); text_r(SCR_W-8,43,RGB(255,236,200),a);
    }
  }
  if(tool){
    rect(3,41,170,26,RGBA(14,12,24,215)); frame(3,41,170,26,RGBA(255,170,90,130));
    draw_icon(tool,6,43,22,clock_s);
    text(32,44,C_ACC,tool_name(tool));
    if(tool==T_WIRE) text(32,55,C_DIM,wire_from<0?"pick the first end":"pick the second end");
    else if(tool==T_COPY) text(32,55,C_DIM,zone_set?"pick the opposite corner":"pick the first corner");
    else if(tool==T_ERASE) text(32,55,C_DIM,zone_set?"pick the opposite corner":"pick the first corner");
    else if(tool==T_PASTE){ int b,p; bp_counts(&b,&p); textf(32,55,C_DIM,"%d machines  $%.0f",b,bp_cost()); (void)p; }
    else if(owned(tool)>0) textf(32,55,C_GOOD,"%d in storage",owned(tool));
    else textf(32,55,affordable(tool)?C_DIM:C_BAD,"$%d",tool_cost(tool));
  }
  draw_pins();
  if(!tool) hintbar(bi>=0 && W.b[bi].type==B_CRANK ? "HOLD X crank  SQUARE delete  R turn  SELECT recipes" :
                    "TRI build  X info  SQUARE delete  L copy  L+UP/DN zoom  SELECT book");
  else if(tool==T_PIPE) hintbar("HOLD X + move: lay pipe   R turn   SQUARE delete   O put away");
  else if(tool==T_COPY) hintbar(zone_set?"X copy this zone   O cancel   move to size it":"X set the first corner   O put away");
  else if(tool==T_ERASE) hintbar(zone_set?"X delete this zone   O cancel   move to size it":"X set the first corner   O put away");
  else if(tool==T_PASTE) hintbar("X paste   R turn   TRI copy something else   O put away");
  else if(tool==T_WIRE) hintbar("X pick end   O cancel   SQUARE delete   TRI build menu");
  else hintbar("X place (hold + move for a row)   R turn   O put away   SELECT recipes");
}

/* ---------------------------------------------------------------- screens */
static void draw_build(void){
  static const char *TABS[]={"DIG","MAKE","CHEM","POWER","NUKE","TRADE","SAND","PIPES"};
  int list[B_COUNT], n=tab_list(build_tab,list), i, first, t;
  panel(8,26,464,232);
  { int slot=0, nt=W.mode?NTABS:NTABS-1, tw=448/nt;
    for(i=0;i<NTABS;i++){
      if(i==TAB_SAND && !W.mode) continue;
      if(i==build_tab) vgrad(16+slot*tw,30,tw-2,14,RGB(150,92,52),RGB(86,50,38));
      text_c(16+slot*tw+tw/2-1,33,i==build_tab?RGB(255,240,220):C_DIM,TABS[i]);
      slot++;
    }
  }
  first=build_sel-4; if(first>n-9) first=n-9; if(first<0) first=0;
  for(i=first;i<n && i<first+9;i++){
    float y=49+(i-first)*23;
    int m=list[i], un=tool_unlocked(m);
    if(i==build_sel) row_hl(14,y,214,22);
    draw_icon(m,18,y+1,20,clock_s);
    if(!un) rect(18,y+1,20,20,RGBA(10,8,16,170));
    text(44,y+3,un?C_TEXT:C_DIM,tool_name(m));
    if(!un) text(44,y+13,C_BAD,"locked");
    else if(owned(m)>0) textf(44,y+13,C_GOOD,"%d in storage",owned(m));
    else if(m>=T_WIRE || W.mode) text(44,y+13,C_DIM,"free");
    else textf(44,y+13,affordable(m)?C_DIM:C_BAD,"$%d",tool_cost(m));
  }
  if(first>0) text(218,50,C_ACC,"^");
  if(first+9<n) text(218,246,C_ACC,"v");
  rect(234,48,1,206,RGBA(150,132,190,90));
  t=list[build_sel];
  rect(242,50,48,48,RGB(14,12,24)); draw_icon(t,244,52,44,clock_s);
  text(298,52,C_ACC,tool_name(t));
  if(t<100){
    const MachineDef *m=&MACHINES[t]; int y=64, r, shown=0;
    textf(298,y,C_DIM,"size %dx%d",m->w,m->h); y+=10;
    if(m->power>0){ textf(298,y,RGB(255,222,110),"uses %s kMF/s",num(m->power)); y+=10; }
    if(m->gen>0){ textf(298,y,C_GOOD,"makes %s kMF/s",num(m->gen)); y+=10; }
    if(m->pollution){ textf(298,y,m->pollution>0?C_BAD:C_GOOD,"pollution %+g%%",m->pollution); }
    y=106; y+=10*text_wrap(242,y,224,C_TEXT,m->desc)+5;
    if(!unlocked(t) && m->research>=0){ textf(242,y,C_BAD,"Needs: %s",RESEARCH[m->research].name); y+=10; textf(242,y,C_DIM,"(%d RP)",RESEARCH[m->research].cost); y+=14; }
    for(r=0;r<NRECIPES && y<228;r++) if(RECIPES[r].machine==t && shown<5){
      const Recipe *rc=&RECIPES[r]; float x=242; int k, first_in=1;
      for(k=0;k<3;k++) if(rc->in[k].item){ if(!first_in){ text(x,y+2,C_DIM,"+"); x+=8; } textf(x,y+2,C_TEXT,"%d",rc->in[k].n); x+=(rc->in[k].n>99?19:rc->in[k].n>9?13:7); draw_item(rc->in[k].item,x+5,y+5,4.5f); x+=13; first_in=0; }
      if(!first_in){ text(x,y+2,C_ACC,">"); x+=9; }
      for(k=0;k<2;k++) if(rc->out[k].item){ textf(x,y+2,C_GOOD,"%d",rc->out[k].n); x+=(rc->out[k].n>99?19:rc->out[k].n>9?13:7); draw_item(rc->out[k].item,x+5,y+5,4.5f); x+=13; }
      textf(x+2,y+2,C_DIM,"%ss",num(rc->time)); y+=13; shown++;
    }
    {
      int total=0; for(r=0;r<NRECIPES;r++) if(RECIPES[r].machine==t) total++;
      if(total>shown) textf(242,240,C_ACC,"+%d more: press SELECT",total-shown);
    }
  } else text_wrap(242,106,224,C_TEXT,tool_desc(t));
  hintbar("L/R tabs   X choose   O close   SELECT open in recipe book");
}

static void bar(float x,float y,float w,float f,uint32_t a,uint32_t b){
  f=f<0?0:(f>1?1:f);
  rect(x,y,w,6,RGB(10,8,18)); hgrad(x,y,w*f,6,a,b);
}
static int buffered(const Building *b,int item){
  int k; for(k=0;k<3;k++) if(b->in[k].item==item) return b->in[k].n;
  return 0;
}
static void draw_reactor(const Building *b){
  int run=b->pad&RX_RUN, over=b->pad&RX_OVERRIDE, prot=reactor_protected(inspect_b);
  float temp=RX_TEMP(b);
  int y=96;
  textf(92,y,run?C_GOOD:C_DIM,"%s",run?"RUNNING":"SHUT DOWN"); textf(190,y,status_color(b),"%s",status_str(b)); y+=15;
  textf(92,y,temp>=60?C_BAD:C_TEXT,"Core heat  %.0f%%",temp); y+=11;
  bar(92,y,296,temp/100,RGB(80,170,255),temp>=60?RGB(255,60,40):RGB(255,200,90));
  rect(92+296*0.8f,y-2,1,10,C_ACC); rect(92+296*0.9f,y-2,1,10,RGB(206,170,255)); y+=14;
  textf(92,y,C_TEXT,"Fuel rod   %.0f s left, %d spare",b->fuel,buffered(b,I_FUEL_ROD)); y+=12;
  textf(92,y,buffered(b,I_DISTILLED)<8?C_BAD:C_TEXT,"Coolant    %d / 24 Distilled",buffered(b,I_DISTILLED)); y+=12;
  textf(92,y,C_TEXT,"Boric acid %d / 12  (auto at 90%%)",buffered(b,I_BORIC)); y+=12;
  textf(92,y,C_TEXT,"Outputs    %d hot water, %d spent rod",b->out[0].n,b->out[1].n); y+=15;
  textf(92,y,prot?C_GOOD:C_BAD,"Control Room: %s",prot?"SCRAMs at 80%":"none - nothing will stop it"); y+=12;
  textf(92,y,over?C_BAD:C_DIM,"Safety override: %s",over?"ON (+20% output)":"off");
  hintbar("TRI start / SCRAM   SQUARE safety override   X recipes   O close");
}
static void draw_inspect(void){
  const Building *b=&W.b[inspect_b]; const MachineDef *m=&MACHINES[b->type];
  int y=62,k;
  panel(80,30,320,212);
  rect(90,40,48,48,RGB(14,12,24)); draw_icon(b->type,92,42,44,clock_s);
  text(146,40,C_ACC,m->name);
  text_wrap(146,52,246,C_DIM,m->desc);
  y=96;
  if(b->type==B_RCORE){ draw_reactor(b); return; }
  if(b->type==B_POLE){ draw_pole(b,inspect_b); return; }
  if(b->type==B_SB_SOURCE){
    textf(92,y,status_color(b),"Status: %s",status_str(b)); y+=14;
    if(b->cargo>0 && b->cargo<I_COUNT){ draw_item(b->cargo,97,y+3,6); textf(110,y,C_GOOD,"Supplying: %s, endlessly",ITEMS[b->cargo].name); }
    else text(92,y,C_BAD,"No item chosen yet");
    hintbar("X choose item   SELECT recipes   O close"); return;
  }
  if(b->type==B_RUIN){
    textf(92,y,C_BAD,"Concrete delivered: %d / %d",b->cargo,CONCRETE_NEEDED); y+=12;
    bar(92,y,296,(float)b->cargo/CONCRETE_NEEDED,RGB(130,130,120),RGB(220,220,200)); y+=18;
    y+=10*text_wrap(92,y,296,C_TEXT,"Machines nearby are irradiated and stopped. Pipe Concrete Blocks (Craft Assembler: Sand + Water) into the core. It also leaks 25% pollution until sealed.");
    hintbar("X recipes   O close"); return;
  }
  textf(92,y,status_color(b),"Status: %s",status_str(b)); y+=14;
  if(m->power>0){
    textf(92,y,C_TEXT,"Power %s kMF/s   wires %d",num(m->power),b->nwire);
    bar(92,y+11,200,b->power/power_cap(b->type),RGB(180,110,40),RGB(255,230,120)); y+=22;
  }
  if(m->gen>0){ textf(92,y,C_GOOD,"Generates up to %s kMF/s   wires %d",num(m->gen),b->nwire); y+=14; }
  if(b->type==B_SOLAR||b->type==B_WIND1||b->type==B_WIND2){
    Mods md=poll_mods();
    textf(92,y,C_TEXT,"Smog + weather: %.0f%%",(b->type==B_SOLAR?md.solar:md.wind)*100); y+=12;
  }
  if(b->type==B_DEPOT||b->type==B_HUGE_DEPOT||b->type==B_LIQ_DEPOT){
    textf(92,y,C_TEXT,"Cargo %d %s, worth $%.0f",b->cargo,b->type==B_LIQ_DEPOT?"units of fluid":"items",b->cargo_value); y+=12;
    textf(92,y,C_DIM,"Sale price now: %.1f%%",100*poll_mods().sale); y+=14;
  } else {
    if(b->recipe>=0 && b->recipe<NRECIPES && machine_has_recipes(b->type)){
      const Recipe *rc=&RECIPES[b->recipe];
      textf(92,y,C_TEXT,"Making %s",ITEMS[rc->out[0].item].name);
      bar(92,y+11,200,b->progress/rc->time,RGB(60,150,100),C_GOOD); y+=22;
    }
    if(b->type==B_LAB2 && b->progress>0){ textf(92,y,C_BLUE,"Studying %s  (x%s RP)",ITEMS[b->recipe].name,num(ITEMS[b->recipe].rp)); y+=14; }
    if(b->type==B_SCRUBBER && b->busy){ textf(92,y,C_GOOD,"Removing %d%% pollution",b->recipe==I_DISTILLED?16:6); y+=14; }
    if(b->type==B_CHIMNEY){ textf(92,y,b->cargo_value>0.3f?C_BAD:C_DIM,"Adding %.1f%% pollution",b->cargo_value*2); y+=14; }
    for(k=0;k<3;k++) if(b->in[k].n>0){ draw_item(b->in[k].item,97,y+3,5); textf(108,y,C_TEXT,"input   %d x %s",b->in[k].n,ITEMS[b->in[k].item].name); y+=12; }
    for(k=0;k<2;k++) if(b->out[k].n>0){ draw_item(b->out[k].item,97,y+3,5); textf(108,y,C_GOOD,"output  %d x %s",b->out[k].n,ITEMS[b->out[k].item].name); y+=12; }
  }
  if(m->power>0 && !b->nwire && y<224){ text(92,y+2,C_BAD,"Not wired. Use the Wire Tool (PIPES tab)."); }
  hintbar("X recipes   TRI build another   SQUARE empty it   O close");
}

static void draw_menu(void){
  int i;
  rect(0,0,SCR_W,SCR_H,RGBA(6,4,12,120));
  panel(140,26,200,228);
  text2(216,32,C_ACC,2,"MENU");
  for(i=0;i<NMENU;i++){
    float y=46+i*14.2f;
    if(i==menu_sel) row_hl(148,y-3,184,15);
    text(158,y+1,i==menu_sel?RGB(255,244,228):C_TEXT,MENU_ITEMS[i]);
    if(i==5){ if(W.land+1<LAND_LEVELS) text_r(326,y+1,W.money>=land_cost(W.land+1)?C_GOOD:C_DIM,money_str(land_cost(W.land+1))); else text_r(326,y+1,C_DIM,"max"); }
    if(i==8) text_r(326,y+1,W.autowire?C_GOOD:C_DIM,W.autowire?"ON":"OFF");
    if(i==10) text_r(326,y+1,gfx_level==2?C_ACC:gfx_level==1?C_BLUE:C_GOOD,gfx_level==2?"LOW":gfx_level==1?"MEDIUM":"HIGH");
    if(i==9){ char b[16]; snprintf(b,sizeof(b),"%d %s",npins,pins_shown?"SHOWN":"HIDDEN"); text_r(326,y+1,pins_shown?C_GOOD:C_DIM,b); }
  }
  hintbar("X select   O back");
}

static void draw_research(void){
  int i, first, st, p;
  res_rebuild();
  p=res_pos(res_sel); if(p<0&&res_n){ res_sel=res_ord[0]; p=0; }
  first=p-5; if(first>res_n-11) first=res_n-11; if(first<0) first=0;
  titlebar("RESEARCH");
  textf(150,4,C_BLUE,"%.0f RP   +%.1f/s   soft cap %.0f",W.rp,S.rp_rate,S.rp_cap);
  text(150,13,C_DIM,"Past the cap, stations barely earn. Add more.");
  vgrad(6,25,120,13,RGB(150,92,52),RGB(86,50,38)); textf(10,28,C_TEXT,"< %s >",RC_NAMES[res_cat]);
  vgrad(130,25,124,13,RGB(40,34,58),RGB(28,24,42)); textf(134,28,C_DIM,"Sort: %s",RS_NAMES[res_sort]);
  panel(6,41,248,215);
  for(i=first;i<res_n&&i<first+10;i++){
    int id=res_ord[i];
    float y=45+(i-first)*20;
    st=research_state(id);
    if(id==res_sel) row_hl(10,y,240,19);
    disc(20,y+9,4,st==2?C_GOOD:st==1?C_ACC:RGB(80,76,100),st==2?RGB(40,140,90):st==1?RGB(150,90,40):RGB(50,46,68),10);
    text(30,y+6,st==0?C_DIM:C_TEXT,RESEARCH[id].name);
    if(st==2) text_r(246,y+6,C_GOOD,"done"); else { char b[24]; snprintf(b,24,"%d",RESEARCH[id].cost); text_r(246,y+6,st==1&&W.rp>=RESEARCH[id].cost?C_GOOD:C_DIM,b); }
  }
  if(!res_n) text(20,60,C_DIM,"Nothing in this filter.");
  panel(260,28,214,228);
  {
    const ResearchDef *r=&RESEARCH[res_sel]; int y=36, m, shown=0;
    text(268,y,C_ACC,r->name); y+=16;
    y+=10*text_wrap(268,y,200,C_TEXT,r->desc)+8;
    if(r->clean && research_state(res_sel)!=2){ textf(268,y,W.pollution<r->clean?C_GOOD:C_BAD,"Needs pollution under %d%%",r->clean); y+=12; }
    if(r->req>=0){ text(268,y,C_DIM,"After:"); text(312,y,research_state(r->req)==2?C_GOOD:C_BAD,RESEARCH[r->req].name); y+=14; }
    if(research_state(res_sel)!=2){
      float f=W.rp/r->cost; if(f>1) f=1;
      textf(268,y,C_TEXT,"%d RP",r->cost); y+=11;
      rect(268,y,196,6,RGB(10,8,18)); hgrad(268,y,196*f,6,RGB(60,100,200),RGB(140,210,255)); y+=14;
      if(S.rp_rate>0.05f && W.rp<r->cost){
        if(r->cost>S.rp_cap) { y+=10*text_wrap(268,y,200,C_BAD,"Above your soft cap: build more research stations.")+4; }
        else { textf(268,y,C_DIM,"ready in about %.0f s",(r->cost-W.rp)/S.rp_rate); y+=12; }
      }
    }
    y+=4;
    for(m=1;m<B_COUNT&&shown<6&&y<236;m++) if(MACHINES[m].research==res_sel){ draw_icon(m,268,y,18,clock_s); text(292,y+5,C_TEXT,MACHINES[m].name); y+=21; shown++; }
  }
  hintbar("UP/DOWN browse   L/R filter   TRI sort   X research   O back");
}

/* ---- recipe book ---- */
static int clip_top, clip_bot;
static int vis(int y,int h){ return y>=clip_top && y+h<=clip_bot; }
/* a selectable entry in the detail pane */
static void link_box(int x,int y,int w,int mode,int id){
  if(nlink<MAXLINK){
    if(bk_focus && nlink==bk_link && vis(y,11)){ rect(x-2,y-2,w+4,12,RGBA(255,150,70,90)); frame(x-2,y-2,w+4,12,C_ACC); }
    links[nlink].mode=mode; links[nlink].id=id; links[nlink].recipe=cur_recipe; link_y[nlink]=y; nlink++;
  }
}
static int item_chip(int x,int y,int item,int n,float per_s,uint32_t col){
  char b[80];
  if(per_s>=0) snprintf(b,sizeof(b),"%d %s  (%s/s)",n,ITEMS[item].name,num(per_s));
  else snprintf(b,sizeof(b),"%d %s",n,ITEMS[item].name);
  link_box(x,y,text_w(b)+13,0,item);
  if(vis(y,9)){ draw_item(item,x+4,y+3,4.5f); text(x+13,y,col,b); }
  return 11;
}
static int recipe_card(int x,int y,int w,const Recipe *rc,int go){
  const MachineDef *m=&MACHINES[rc->machine];
  int y0=y, k, lines=0, pinned=pin_find((int)(rc-RECIPES))>=0;
  cur_recipe=(int)(rc-RECIPES);
  for(k=0;k<3;k++) if(rc->in[k].item) lines++;
  for(k=0;k<2;k++) if(rc->out[k].item) lines++;
  {
    int h=lines*11+28, a=y-3<clip_top?clip_top:y-3, z=y-3+h>clip_bot?clip_bot:y-3+h;
    if(z>a){ rect(x-4,a,w,z-a,RGBA(10,8,20,170)); rect(x-4,a,2,z-a,m->color); }
  }
  link_box(x,y,text_w(m->name),1,rc->machine);
  if(vis(y,9)){ text(x,y,unlocked(rc->machine)?C_ACC:RGB(190,140,110),m->name); if(!unlocked(rc->machine)) text(x+text_w(m->name)+6,y,C_BAD,"locked"); }
  if(pinned && vis(y,9)){ int px=x+text_w(m->name)+(unlocked(rc->machine)?8:50); rect(px-2,y-1,text_w("PINNED")+4,10,RGBA(255,150,70,90)); text(px,y,C_ACC,"PINNED"); }
  if(go>0){
    char gb[48]; int gx; snprintf(gb,sizeof(gb),"> %s",ITEMS[go].name); gx=x+w-14-text_w(gb);
    link_box(gx,y,text_w(gb),0,go);
    if(vis(y,9)) text(gx,y,C_GOOD,gb);
  }
  y+=11;
  if(vis(y,9)) textf(x,y,C_DIM,"%s s per cycle   %s kMF/s",num(rc->time),num(m->power));
  y+=12;
  for(k=0;k<3;k++) if(rc->in[k].item){ if(vis(y,9)) text(x,y,C_DIM,"in"); y+=item_chip(x+24,y,rc->in[k].item,rc->in[k].n,rc->in[k].n/rc->time,C_TEXT); }
  for(k=0;k<2;k++) if(rc->out[k].item){ if(vis(y,9)) text(x,y,C_GOOD,"out"); y+=item_chip(x+24,y,rc->out[k].item,rc->out[k].n,rc->out[k].n/rc->time,C_GOOD); }
  cur_recipe=-1;
  return y-y0+10;
}
static void draw_book(void){
  int n, sel=bk_mode?bk_machine:bk_item, i, first, y, r, k, p;
  bk_rebuild(); n=bk_n; p=bk_pos(sel); if(p<0) p=0;
  titlebar("RECIPE BOOK");
  vgrad(168,4,80,15,!bk_mode?RGB(150,92,52):RGB(40,34,58),!bk_mode?RGB(86,50,38):RGB(28,24,42));
  vgrad(250,4,80,15,bk_mode?RGB(150,92,52):RGB(40,34,58),bk_mode?RGB(86,50,38):RGB(28,24,42));
  text_c(208,8,C_TEXT,"ITEMS"); text_c(290,8,C_TEXT,"MACHINES"); textf(340,8,C_DIM,"L/R tab   TRI: %s",bk_mode?MS_NAMES[bk_sort_m]:IS_NAMES[bk_sort_i]);
  panel(4,26,138,232);
  first=p-9; if(first>n-19) first=n-19; if(first<0) first=0;
  for(i=first;i<n&&i<first+19;i++){
    int id=bk_ord[i]; float yy=31+(i-first)*11.7f;
    if(id==sel){ if(bk_focus) rect(7,yy-2,132,12,RGBA(150,130,190,60)); else row_hl(7,yy-2,132,12); }
    if(bk_mode){ rect(10,yy,7,7,MACHINES[id].color); text(20,yy,unlocked(id)?C_TEXT:C_DIM,MACHINES[id].name); }
    else { draw_item(id,14,yy+3,4); text(23,yy,C_TEXT,ITEMS[id].name); }
  }
  panel(146,26,330,232);
  /* detail pane, scrolled so the focused link stays visible */
  clip_top=32; clip_bot=253; nlink=0;
  y=33-bk_scroll;
  if(!bk_mode){
    const ItemDef *it=&ITEMS[sel]; int made=0, used=0;
    if(vis(y,18)){ draw_item(sel,162,y+8,8); text2(176,y+1,RGB(255,244,228),2,it->name); }
    y+=20;
    if(vis(y,9)){
      if(sel==I_SPENT_ROD||sel==I_EXHAUST) text(154,y,C_BAD,"Cannot be sold");
      else textf(154,y,C_GOOD,"Sells $%s",num(it->value));
      if(it->rp>0) textf(262,y,C_BLUE,"Research II: x%s RP",num(it->rp));
      else if(is_fluid(sel) && sel!=I_EXHAUST) text(262,y,C_DIM,"fluid: tanker depot");
    }
    if(toxicity(sel)>0){ y+=11; if(vis(y,9)) text(154,y,C_BAD,"Toxic: venting it in a Chimney pollutes");
    }
    y+=15;
    if(vis(y,9)) text(154,y,C_ACC,"MADE IN");
    y+=13;
    for(r=0;r<NRECIPES;r++) if(RECIPES[r].out[0].item==sel||RECIPES[r].out[1].item==sel){ y+=recipe_card(158,y,314,&RECIPES[r],RECIPES[r].out[0].item!=sel?RECIPES[r].out[0].item:0); made++; }
    if(sel==I_EXHAUST||sel==I_RESIDUE){
      int src=sel==I_EXHAUST?B_BIG_COAL:B_SCRUBBER;
      char b[64]; snprintf(b,sizeof(b),"%s %s",sel==I_EXHAUST?"Given off by":"Also left behind by",MACHINES[src].name);
      link_box(158,y,text_w(b),1,src); if(vis(y,9)) text(158,y,C_TEXT,b); y+=12; made++;
    }
    if(!made){ if(vis(y,9)) text(158,y,C_DIM,"Nothing."); y+=12; }
    y+=4;
    if(vis(y,9)) text(154,y,C_ACC,"USED IN");
    y+=13;
    for(r=0;r<NRECIPES;r++) for(k=0;k<3;k++) if(RECIPES[r].in[k].item==sel){
      y+=recipe_card(158,y,314,&RECIPES[r],RECIPES[r].out[0].item!=sel?RECIPES[r].out[0].item:0); used++;
      break;
    }
    for(k=1;k<B_COUNT;k++) if(MACHINES[k].fuel==sel||MACHINES[k].fuel2==sel){
      char b[64]; snprintf(b,sizeof(b),"Fuel for %s",MACHINES[k].name);
      link_box(158,y,text_w(b),1,k); if(vis(y,9)) text(158,y,C_TEXT,b); y+=12; used++;
    }
    if(sel==I_WATER||sel==I_DISTILLED){ link_box(158,y,150,1,B_SCRUBBER); if(vis(y,9)) text(158,y,C_TEXT,"Used by Scrubber"); y+=12; used++; }
    if(sel==I_CONCRETE){ if(vis(y,9)) text(158,y,C_TEXT,"Seals a Melted Core (100)"); y+=12; used++; }
    if(sel==I_BORIC){ link_box(158,y,160,1,B_RCORE); if(vis(y,9)) text(158,y,C_TEXT,"Emergency coolant for reactors"); y+=12; used++; }
    if(!used){ if(vis(y,9)) text(158,y,C_DIM,sel==I_SPENT_ROD||sel==I_EXHAUST?"Dispose of it.":"Final product - sell it."); y+=12; }
  } else {
    const MachineDef *m=&MACHINES[sel]; int any=0;
    if(vis(y,28)){ draw_icon(sel,154,y,28,clock_s); text(190,y+3,RGB(255,244,228),m->name); textf(190,y+15,C_DIM,"$%d   size %dx%d",m->cost,m->w,m->h); }
    y+=34;
    { /* wrapped description */
      const char *s=m->desc; if(vis(y,20)) y+=10*text_wrap(154,y,312,C_TEXT,s)+4; else y+=10*((int)strlen(s)/52+1)+4;
    }
    if(m->power>0){ if(vis(y,9)) textf(154,y,RGB(255,222,110),"Uses %s kMF/s",num(m->power)); y+=11; }
    if(m->gen>0){ if(vis(y,9)) textf(154,y,C_GOOD,"Generates %s kMF/s",num(m->gen)); y+=11; }
    if(m->fuel){ if(vis(y,9)) text(154,y,C_TEXT,"Burns at full load:"); y+=11;
                 y+=item_chip(158,y,m->fuel,1,1/m->fuel_time,C_TEXT);
                 if(m->fuel2) y+=item_chip(158,y,m->fuel2,1,1/m->fuel2_time,C_TEXT); }
    if(sel==B_BIG_COAL){ if(vis(y,9)) text(154,y,C_BAD,"Gives off:"); y+=11; y+=item_chip(158,y,I_EXHAUST,3,3,C_BAD); }
    if(m->pollution){ if(vis(y,9)) textf(154,y,m->pollution>0?C_BAD:C_GOOD,sel==B_SCRUBBER?"Pollution -6%% on water, -16%% on distilled":"Pollution %+g%% while working",m->pollution); y+=11; }
    if(sel==B_CHIMNEY){ if(vis(y,9)) text(154,y,C_BAD,"Venting 3 Exhaust/s adds about 18%"); y+=11; }
    if(sel==B_RCORE){
      static const char *N[]={"Coolant 8/s keeps it near 45% heat.","Long pipes hold water: top up the return line.","With no coolant: meltdown in about 20 s.","Feed 2 Heat Exchangers, then 4 Turbines.","Boric Acid inside is injected at 90%.","Override: +20% output, no auto SCRAM."};
      for(k=0;k<6;k++){ if(vis(y,9)) text(154,y,C_ACC,N[k]); y+=11; }
    }
    if(m->research>=0){ if(vis(y,9)) textf(154,y,unlocked(sel)?C_DIM:C_BAD,"Research: %s (%d RP)",RESEARCH[m->research].name,RESEARCH[m->research].cost); y+=11; }
    y+=6;
    for(r=0;r<NRECIPES;r++) if(RECIPES[r].machine==sel){
      if(!any){ if(vis(y,9)) text(154,y,C_ACC,"RECIPES"); y+=13; any=1; }
      y+=recipe_card(158,y,314,&RECIPES[r],RECIPES[r].out[0].item);
    }
    if(sel==B_LAB2){
      if(vis(y,9)) text(154,y,C_ACC,"RP MULTIPLIERS");
    y+=13;
      for(k=1;k<I_COUNT;k++) if(ITEMS[k].rp>0){ char b[64]; snprintf(b,sizeof(b),"%s  x%s",ITEMS[k].name,num(ITEMS[k].rp));
        link_box(158,y,text_w(b)+13,0,k); if(vis(y,9)){ draw_item(k,162,y+3,4.5f); text(171,y,C_TEXT,b); } y+=12; }
    }
  }
  bk_content_h=y+bk_scroll-33;
  if(bk_link>=nlink) bk_link=nlink?nlink-1:0;
  if(!nlink) bk_focus=0;
  if(bk_focus){
    int ly=link_y[bk_link], want=bk_scroll;
    if(ly<clip_top+24) want=bk_scroll-(clip_top+24-ly);
    if(ly>clip_bot-44) want=bk_scroll+(ly-(clip_bot-44));
    if(bk_link==0) want=0;
    if(want>bk_content_h-210) want=bk_content_h-210;
    if(want<0) want=0;
    bk_scroll=want;
  }
  if(bk_content_h>220){
    float h=220.0f*220/bk_content_h, p=bk_scroll/(float)(bk_content_h-210); if(p>1)p=1;
    rect(471,32,2,220,RGB(40,34,58)); rect(471,32+p*(220-h),2,h,C_ACC);
  }
  hintbar(bk_focus?"UP/DOWN links  X follow  O back  SELECT pin  SQUARE ratio  START close":
                   "UP/DOWN pick  L/R items/machines  TRI sort  X open  SELECT pin  O close");
}

static void draw_calc(void){
  int v[8], nvn=variants(calc_item,v), i, y, rows=13;
  Plan p; const Recipe *rc; char b[96];
  float out_n=0;
  plan_build(v[calc_variant],(float)calc_n,&p);
  rc=&RECIPES[v[calc_variant]];
  for(i=0;i<2;i++) if(rc->out[i].item==calc_item) out_n=rc->out[i].n;
  titlebar("RATIO CALCULATOR");
  panel(4,26,472,42);
  draw_item(calc_item,18,40,8);
  snprintf(b,sizeof(b),"%d x %s making %s",calc_n,MACHINES[rc->machine].name,ITEMS[calc_item].name);
  text(32,33,RGB(255,244,228),b);
  textf(32,44,C_GOOD,"%s per second   %s per minute",num(calc_n*out_n/rc->time),num(calc_n*out_n/rc->time*60));
  if(nvn>1) { snprintf(b,sizeof(b),"recipe %d/%d (L/R)",calc_variant+1,nvn); text_r(468,33,C_ACC,b); }
  if(p.whole) snprintf(b,sizeof(b),"perfect ratio at x%d, x%d, ...",p.whole,p.whole*2); else snprintf(b,sizeof(b),"no small perfect ratio");
  text_r(468,44,C_DIM,b);
  textf(32,55,C_DIM,"Everything upstream needed to keep these fed:");

  panel(4,71,472,150);
  text(14,76,C_ACC,"MACHINE"); text(170,76,C_ACC,"MAKES"); text(318,76,C_ACC,"EXACT"); text(366,76,C_ACC,"BUILD"); text(414,76,C_ACC,"PER SEC");
  if(calc_scroll>p.n-rows+2) calc_scroll=p.n-rows+2;
  if(calc_scroll<0) calc_scroll=0;
  y=88;
  for(i=calc_scroll;i<p.n && y<=210;i++,y+=11){
    const Recipe *q=&RECIPES[p.row[i].recipe];
    float c=p.row[i].count; int whole=fabsf(c-floorf(c+0.5f))<0.004f;
    if(i&1) rect(8,y-2,464,11,RGBA(255,255,255,12));
    text(14,y,C_TEXT,MACHINES[q->machine].name);
    draw_item(q->out[0].item,174,y+3,4); text(182,y,C_DIM,ITEMS[q->out[0].item].name);
    snprintf(b,sizeof(b),"%.2f",c); text_r(348,y,whole?C_GOOD:C_TEXT,b);
    snprintf(b,sizeof(b),"%d",(int)ceilf(c-0.004f)); text_r(396,y,whole?C_GOOD:C_ACC,b);
    text_r(456,y,C_DIM,num(c*q->out[0].n/q->time));
  }
  if(calc_scroll>0) text(466,88,C_ACC,"^");
  if(i<p.n) text(466,208,C_ACC,"v");
  panel(4,224,472,33);
  textf(14,229,RGB(255,222,110),"Power: %s kMF/s",num(p.power));
  textf(170,229,C_GOOD,"Sells for $%s/s ($%s/min)",num(p.income),num(p.income*60));
  textf(14,241,C_BAD,"Pollution: about %.1f%%",p.pollution);
  textf(170,241,C_DIM,"green = exact ratio, no idle machines");
  hintbar("L/R machines  SQUARE perfect ratio  TRI to planner  UP/DOWN scroll  O back");
}

static void draw_stats(void){
  int i,y=56,shown=0, used[I_COUNT]={0}, nb=0; char t1[32],t2[32],t3[32];
  titlebar("STATISTICS");
  panel(8,30,226,224); panel(240,30,232,224);
  text(18,38,C_ACC,W.mode?"FACTORY  (sandbox)":"FACTORY");
  for(i=0;i<NB;i++) if(W.b[i].type) nb++;
  if(W.mode) text(18,y,C_GOOD,"Money         infinite"); else textf(18,y,C_GOOD,"Money         %s",money_str(W.money)); y+=12;
  textf(18,y,C_GOOD,"Total earned  %s",money_str(W.earned)); y+=12;
  textf(18,y,C_TEXT,"Machines      %d / %d",nb,W.lim_b); y+=12;
  textf(18,y,C_TEXT,"Wires         %d / %d",W.nwires,W.lim_w); y+=12;
  textf(18,y,C_BLUE,"Research      %.0f RP",W.mode?0.0f:W.rp); y+=12;
  textf(18,y,C_BLUE,"Stations      %d (cap %.0f)",S.labs,S.rp_cap); y+=12;
  textf(18,y,C_TEXT,"Pollution     %.1f%% > %.0f%%",W.pollution,S.pollution_target); y+=12;
  textf(18,y,C_TEXT,"Sale prices   %.1f%%",100-0.5f*W.pollution); y+=12;
  textf(18,y,C_TEXT,"Goals         %d / %d",W.mode?NGOALS:W.goal,NGOALS); y+=16;
  time_str(t1,sizeof(t1),W.play_time+W.offline_time); time_str(t2,sizeof(t2),W.play_time); time_str(t3,sizeof(t3),W.offline_time);
  text(18,y,C_ACC,"TIME"); y+=12;
  textf(18,y,C_TEXT,"Total in-game %s",t1); y+=12;
  textf(18,y,C_DIM,"  playing     %s",t2); y+=12;
  textf(18,y,C_DIM,"  while away  %s",t3);
  text(250,38,C_ACC,"MOST SOLD");
  y=52;
  while(shown<8){
    int best=0,bi=0; for(i=1;i<I_COUNT;i++) if(!used[i]&&W.sold[i]>best){best=W.sold[i];bi=i;}
    if(!bi) break;
    used[bi]=1; draw_item(bi,255,y+3,5); text(266,y,C_TEXT,ITEMS[bi].name);
    { char b[24]; snprintf(b,24,"%d",best); text_r(462,y,C_GOOD,b); }
    y+=12; shown++;
  }
  if(!shown) text(250,52,C_DIM,"Nothing sold yet.");
  y=156;
  text(250,y,C_ACC,"LIFETIME"); y+=13;
  textf(250,y,C_TEXT,"Items sold     %.0f",W.items_total); y+=12;
  textf(250,y,C_TEXT,"Machines built %d",W.built_total); y+=12;
  textf(250,y,C_TEXT,"Power made     %s kMF",num((float)(W.power_total)));  y+=12;
  textf(250,y,C_TEXT,"Meltdowns      %d",W.meltdowns); y+=12;
  textf(250,y,C_TEXT,"Land owned     %d / %d",W.land+1,LAND_LEVELS);
  hintbar("O back");
}

static void draw_help(void){
  static const char *T[4]={"GETTING STARTED","CONTROLS","HOW THE FACTORY WORKS","POLLUTION, NUCLEAR, OFFLINE"};
  static const char *P0[]={
    "1. TRIANGLE: build a Truck Depot, then a Coal Drill",
    "   beside it, facing the depot (R turns it).",
    "2. Lay Pipe from the drill's arrow to the depot, or",
    "   put the drill's arrow right against the depot.",
    "3. Power it: build a Hand Crank next to the drill",
    "   and HOLD X on it. Wind and Solar run by themselves.",
    "4. Trucks sell whatever reaches a depot.",
    "5. Research Station I earns RP. Spend RP under",
    "   START > Research to unlock new machines.",
    "6. SELECT opens the Recipe Book at any time. Its",
    "   ratio calculator tells you how many to build.",
    "7. START > Planner draws the whole chain as linked",
    "   cards with a machine count for every step.",0};
  static const char *P1[]={
    "D-pad        move cursor        Analog  move fast",
    "X            place / inspect / hold on a crank",
    "X + move     drag pipes, or place a row",
    "SQUARE       delete (hold and move to clear)",
    "TRIANGLE     build menu",
    "CIRCLE       put tool away / inspect",
    "R            turn the tool, pipe or machine",
    "L (tap)      copy what is under the cursor",
    "L + UP/DOWN  zoom",
    "SELECT       recipe book (opens on that machine)",
    "START        menu, research, land, save",0};
  static const char *P2[]={
    "Amber ticks are inputs. The green arrow is output.",
    "Two-colour arrows: a different output on each half.",
    "Pipes carry 12 a second; side pipes merge.",
    "Drag across a pipe to make a bridge over it.",
    "Solids go to Truck Depots, fluids to Liquid Depots.",
    "Wires join machines into one power network.",
    "Deleted buildings go to storage and cost nothing.",
    "Research has a SOFT CAP: more stations raise it.",
    "A machine picks its recipe from what you feed it.",
    "A Chimney gets rid of fluids you do not want.",
    "COPY ZONE / PASTE ZONE (PIPES tab) copy whole",
    "factories. R turns the copy. Pin recipes in the",
    "book with SELECT; they stay on screen.",0};
  static const char *P3[]={
    "Pollution has six levels, from Pristine (bonuses)",
    "to Critical. See START > Pollution & Weather.",
    "Scrubbers clean the air; Distilled Water works",
    "best. Rain, storms and wind help too.",
    "REACTOR: build Control Room and cooling loop",
    "first, and top up the return line with fresh",
    "Distilled Water. Inspect the core, press TRI.",
    "No coolant = meltdown. Seal it with 100 Concrete.",
    "OFFLINE: while the game is closed or asleep, you",
    "earn at the rate of your last 8 minutes, for up",
    "to 12 hours. Research stops at your soft cap.",0};
  static const char *P1PC[]={
    "WASD / arrows   pan the view (Shift = faster)",
    "Mouse           the build cursor follows the pointer",
    "Left click      place / inspect / hold on a crank",
    "Left drag       lay pipes, or place a row of machines",
    "Right click     delete (hold and drag to clear)",
    "Wheel           zoom at the pointer  (+ / - also zoom)",
    "Middle drag     grab and move the view",
    "B               build menu        C / V  copy / paste zone",
    "R               turn the tool, pipe or machine",
    "Q               copy what is under the pointer",
    "E or Esc        put tool away / inspect / back",
    "Tab             recipe book       M or Esc  menu",
    "F11 or Alt+Enter  fullscreen",0};
  const char **p=help_page==0?P0:help_page==1?(plat_pc?P1PC:P1):help_page==2?P2:P3;
  int i;
  rect(0,0,SCR_W,SCR_H,RGBA(6,4,14,200));
  titlebar(T[help_page]);
  panel(40,34,400,206);
  for(i=0;p[i];i++) text(56,48+i*16,C_TEXT,p[i]);
  textf(410,226,C_DIM,"%d/4",help_page+1);
  hintbar("X next   LEFT/RIGHT pages   O close");
}

static const char *pct(float f){
  static char b[8][12]; static int k; char *s=b[k=(k+1)&7];
  snprintf(s,12,"%.0f%%",f*100); return s;
}
static void mod_row(int y,const char *name,float f){
  text(18,y,C_TEXT,name);
  text_r(224,y,f>1.004f?C_GOOD:(f<0.996f?C_BAD:C_DIM),pct(f));
}
static void draw_env(void){
  Mods md=poll_mods();
  int i,y;
  titlebar("POLLUTION & WEATHER");
  if(env_page==0){
    int used[B_COUNT]={0};
    panel(8,28,226,228); panel(240,28,232,228);
    textf(18,36,tier_color(md.tier),"%.1f%%  %s",W.pollution,TIERS[md.tier].name);
    rect(18,48,206,8,RGB(10,8,18));
    for(i=0;i<PT_COUNT;i++){
      float a=TIERS[i].from, z=i+1<PT_COUNT?TIERS[i+1].from:100;
      rect(18+a*2.06f,48,(z-a)*2.06f-1,8,alpha(tier_color(i),W.pollution>=a?230:70));
    }
    rect(17+W.pollution*2.06f,45,2,14,RGB(255,255,255));
    textf(18,64,C_DIM,"heading to %.1f%%",S.pollution_target);
    textf(18,76,C_BAD,"emitted  +%.1f%%",S.emit);
    textf(120,76,C_GOOD,"scrubbed -%.1f%%",S.scrubbed);
    text(18,94,C_ACC,"BONUSES AND PENALTIES NOW"); y=108;
    mod_row(y,"Sale prices",md.sale); y+=12;
    mod_row(y,"Solar output",md.solar); y+=12;
    mod_row(y,"Wind output",md.wind); y+=12;
    mod_row(y,"Research speed",md.research); y+=12;
    mod_row(y,"Tree Farm growth",md.farm); y+=12;
    mod_row(y,"Truck speed",md.truck); y+=12;
    text(18,y,C_TEXT,"Microchip assembly"); text_r(224,y,W.pollution<CLEANROOM_LIMIT?C_GOOD:C_BAD,W.pollution<CLEANROOM_LIMIT?"allowed":"STOPPED"); y+=12;
    text(18,y,C_TEXT,"Clean-air research"); text_r(224,y,W.pollution<25?C_GOOD:C_BAD,W.pollution<25?"all open":W.pollution<35?"some locked":"locked");
    text(250,36,C_ACC,"WEATHER");
    text(250,50,W.weather>=WX_ACID?C_BAD:C_BLUE,WEATHER[W.weather].name);
    text_wrap(250,62,214,C_TEXT,WEATHER[W.weather].effect);
    text(250,96,C_ACC,"BIGGEST POLLUTERS"); y=112;
    for(i=0;i<7;i++){
      int m,best=0; float v=0.05f;
      for(m=1;m<B_COUNT;m++) if(!used[m]&&S.emit_by[m]>v){ v=S.emit_by[m]; best=m; }
      if(!best) break;
      used[best]=1; draw_icon(best,250,y-3,14,clock_s); text(268,y,C_TEXT,MACHINES[best].name);
      { char b[16]; snprintf(b,16,"+%.1f%%",v); text_r(464,y,C_BAD,b); }
      y+=16;
    }
    if(!i) text(250,112,C_GOOD,"Nothing is polluting.");
    if(W.fallout>0.5f) textf(250,228,C_BAD,"Fallout still adds %.1f%%",W.fallout);
    if(W.meltdowns) textf(250,240,C_DIM,"Meltdowns so far: %d",W.meltdowns);
  } else {
    panel(8,28,464,114); panel(8,146,464,110);
    text(16,34,C_ACC,"LEVEL"); text(120,34,C_ACC,"FROM"); text(176,34,C_ACC,"PRICE"); text(236,34,C_ACC,"SOLAR"); text(296,34,C_ACC,"RESEARCH"); text(376,34,C_ACC,"TREE FARM");
    for(i=0;i<PT_COUNT;i++){
      const TierDef *t=&TIERS[i];
      y=48+i*13;
      if(i==md.tier) row_hl(12,y-3,456,13);
      text(16,y,tier_color(i),t->name); textf(120,y,C_TEXT,"%.0f%%",t->from);
      text(176,y,C_TEXT,t->price>1?"+5%":"-"); text(236,y,C_TEXT,pct(t->solar)); text(296,y,C_TEXT,pct(t->research)); text(376,y,C_TEXT,pct(t->farm));
    }
    text(16,128,C_DIM,"Every 1% also cuts sale prices by 0.5%. At 40% Microchips stop.");
    for(i=0;i<WX_COUNT;i++){
      y=152+i*14+(i>=WX_FOG?0:0);
      text(16,y,i==W.weather?C_ACC:C_BLUE,WEATHER[i].name);
      if(i<WX_FOG) text(96,y,C_TEXT,WEATHER[i].effect);
      else text(96,y,C_TEXT,"At 80%+: solar -75%, wind -50%, slow trucks, prices -10%");
    }
  }
  hintbar(env_page?"L/R this level now   O back   START resume":"L/R all levels and weather   O back   START resume");
}
static void draw_offline(void){
  int h=(int)(report.away/3600), mn=(int)(fmod(report.away,3600)/60), i, y;
  rect(0,0,SCR_W,SCR_H,RGBA(6,4,14,170));
  panel(90,36,300,200);
  glow(240,56,90,RGBA(255,140,60,70));
  text2(240-12*13/2,46,C_ACC,2,"WELCOME BACK");
  { char b[64]; snprintf(b,sizeof(b),"You were away %d h %02d min",h,mn); text_c(240,70,C_TEXT,b); }
  if(report.away>report.counted+1) text_c(240,82,C_DIM,"(only the first 12 hours count)");
  { char b[64]; snprintf(b,sizeof(b),"+%s",money_str(report.money)); text2(240-(int)strlen(b)*6,96,C_GOOD,2,b); }
  { char b[64]; snprintf(b,sizeof(b),"+%.0f research points%s",report.rp,report.rp_capped?" (hit soft cap)":""); text_c(240,120,C_BLUE,b); }
  y=138;
  if(report.count[0]){
    text(112,y,C_DIM,"Sold while away:"); y+=13;
    for(i=0;i<4 && report.count[i];i++){ draw_item(report.item[i],120,y+3,5); textf(132,y,C_TEXT,"%d x %s",report.count[i],ITEMS[report.item[i]].name); y+=13; }
  } else text_c(240,y+8,C_DIM,"Nothing was being sold when you left.");
  text_c(240,220,C_ACC,"X  back to work");
  hintbar("Offline earnings follow your last 8 minutes of play");
}

/* ---- title: an animated diorama, no save data needed ---- */
static void draw_title(void){
  int i, has=has_save;
  float t=clock_s;
  vgrad(0,0,SCR_W,190,RGB(20,16,38),RGB(112,56,58));
  vgrad(0,190,SCR_W,82,RGB(112,56,58),RGB(18,12,22));
  glow(352,150,150,RGBA(255,120,50,110)); glow(352,150,46,RGBA(255,200,120,170));
  for(i=0;i<22;i++){ float x=i*26-12+(i%3)*5, h=34+((i*37)%52); rect(x,196-h,20+(i%4)*5,h,RGB(54,32,52)); if(i%3==0) rect(x+6,196-h-22,5,22,RGB(54,32,52)); }
  for(i=0;i<12;i++){
    float x=i*46-20+((i*13)%17), h=22+((i*53)%44), k;
    rect(x,212-h,36,h,RGB(28,18,34));
    rect(x+8,212-h-30,7,30,RGB(28,18,34));
    for(k=0;k<3;k++){ float a=fmodf(t*0.22f+k/3+i*0.17f,1.0f); disc(x+12+a*26,212-h-32-a*36,4+a*10,RGBA(120,92,112,(int)(90*(1-a))),RGBA(110,84,104,0),10); }
    if(i&1){ rect(x+6,212-h+8,4,5,RGB(255,176,84)); rect(x+18,212-h+8,4,5,RGB(255,176,84)); glow(x+14,212-h+10,18,RGBA(255,140,50,60)); }
  }
  rect(0,212,SCR_W,60,RGB(14,10,18));
  rect(0,226,SCR_W,16,RGB(86,92,118)); rect(0,229,SCR_W,10,RGB(24,22,34));
  for(i=0;i<20;i++){ float x=fmodf(i*27+t*54,540)-30; draw_item((i%4==0)?I_GEAR:(i%4==1)?I_COPPER_INGOT:(i%4==2)?I_IRON_COIL:I_COAL,x,234,5); }
  draw_machine(0,B_PRESS,0,70,196,17,t,t,1); draw_machine(0,B_ROLLER,0,196,196,17,t,t,1);
  draw_machine(0,B_EFURNACE,0,322,196,17,t,t,1);
  for(i=0;i<40;i++){ float x=fmodf(i*71+sinf(t*0.7f+i)*14+t*(4+i%5),SCR_W), y=SCR_H-fmodf(i*47+t*(12+i%7*4),SCR_H); if(i<12) glow(x,y,4,RGBA(255,130,50,190)); rect(x,y,1,1,RGB(255,196,140)); }
  glow(240,44,170,RGBA(255,110,40,50));
  text2(240-11*18/2,28,RGB(255,222,176),3,"CINDERWORKS");
  hgrad(100,56,140,1,RGBA(255,170,90,0),RGBA(255,170,90,220)); hgrad(240,56,140,1,RGBA(255,170,90,220),RGBA(255,170,90,0));
  text_c(240,62,RGB(214,180,190),"an Industrialist-style factory game");
  {
    const char *o[4]; int n=0;
    if(has) o[n++]="Continue";
    o[n++]="New Game"; o[n++]="Worlds"; o[n++]="How to Play";
    panel(176,86,128,n*18+12);
    for(i=0;i<n;i++){ if(i==title_sel) row_hl(182,91+i*18,116,16); text_c(240,95+i*18,i==title_sel?RGB(255,244,228):C_DIM,o[i]); }
    if(has && slot_info[cur_slot].exists && slot_info[cur_slot].valid){
      char b[64]; snprintf(b,sizeof(b),"%s  [%s]",slot_info[cur_slot].name,slot_info[cur_slot].mode?"SANDBOX":"NORMAL");
      text_c(240,86+n*18+18,slot_info[cur_slot].mode?RGB(110,200,255):C_DIM,b);
    }
  }
  vgrad(0,SCR_H-30,SCR_W,30,RGBA(0,0,0,0),RGBA(0,0,0,160));
}

#include "planner_ui.inc"
#include "worlds_ui.inc"

/* ---- wire reach rings ---- */
static void reach_ring(float cx,float cy,float r,float th,uint32_t c,int dashed){
  int n=gfx_low?24:48, i; float px=cx+r, py=cy;
  for(i=1;i<=n;i++){
    float a=i*6.2831853f/n, qx=cx+cosf(a)*r, qy=cy+sinf(a)*r;
    if(!dashed||(i&1)) line(px,py,qx,qy,th,c);
    px=qx; py=qy;
  }
}
/* centre (tiles) of a machine type placed at x,y: shows how far a wire from it can go */
static void draw_reach(float tcx,float tcy,int type,float strength,int mark_targets,int self){
  float ts=(float)view.tile, cx=sx(&view,tcx), cy=sy(&view,tcy), pulse=0.75f+0.25f*sinf(clock_s*4.0f);
  int a=(int)(strength*255*pulse); float r_far=wire_reach(B_POLE,type), r_near=wire_reach(type,type);
  if(a>255) a=255;
  if(!gfx_low){ int i,n=32; float px=cx+r_far*ts, py=cy; uint32_t f=RGBA(120,210,255,(int)(strength*20));
    for(i=1;i<=n;i++){ float an=i*6.2831853f/n, qx=cx+cosf(an)*r_far*ts, qy=cy+sinf(an)*r_far*ts; tri(cx,cy,f,px,py,f,qx,qy,f); px=qx; py=qy; } }
  if(r_near<r_far){
    reach_ring(cx,cy,r_near*ts,1.5f,RGBA(120,230,170,a),0);
    reach_ring(cx,cy,r_far*ts,1.0f,RGBA(255,200,90,a*3/4),1);
    if(ts>=8){ text_c(cx,cy+r_near*ts-9,RGBA(120,230,170,a),"reach"); text_c(cx,cy+r_far*ts+2,RGBA(255,200,90,a*3/4),"MV pole"); }
  } else {
    reach_ring(cx,cy,r_far*ts,1.5f,RGBA(255,200,90,a),0);
    if(ts>=8) text_c(cx,cy+r_far*ts+2,RGBA(255,200,90,a),"reach");
  }
  if(mark_targets){
    int j;
    for(j=0;j<NB;j++){
      const Building *o=&W.b[j]; int w,h; float ox,oy,d;
      if(!o->type||j==self||!uses_power(o->type)) continue;
      footprint(o->type,o->rot,&w,&h); ox=o->x+w*0.5f; oy=o->y+h*0.5f;
      d=sqrtf((ox-tcx)*(ox-tcx)+(oy-tcy)*(oy-tcy));
      if(d<=wire_reach(type,o->type)){
        int wired=self>=0&&wire_find(self,j)>=0;
        frame(sx(&view,o->x)-1,sy(&view,o->y)-1,w*ts+2,h*ts+2,wired?RGBA(120,190,255,230):RGBA(120,240,170,200));
      }
    }
  }
}
static void draw_reach_building(int b,float strength,int mark){
  const Building *s=&W.b[b]; int w,h;
  if(b<0||!s->type) return;
  footprint(s->type,s->rot,&w,&h);
  draw_reach(s->x+w*0.5f,s->y+h*0.5f,s->type,strength,mark,b);
}

void app_draw(float dt){
  clock_s+=dt;
  if(toast_t>0) toast_t-=dt;
  if(rng_t>0) rng_t-=dt;
  view.tile=zoom_tile(W.zoom);
  {
    float tx=W.cam_x+0.5f, ty=W.cam_y+0.5f, k=dt*14; if(k>1) k=1;
    if(plat_pc){ view.cx=pcx; view.cy=pcy; }
    else {
      if(fabsf(tx-view.cx)>20||fabsf(ty-view.cy)>20){ view.cx=tx; view.cy=ty; }
      view.cx+=(tx-view.cx)*k; view.cy+=(ty-view.cy)*k;
    }
  }
  gfx_begin(RGB(14,12,22));
  if(screen==SC_TITLE||screen==SC_CONFIRM||screen==SC_WORLDS||screen==SC_NEWWORLD||screen==SC_NAME||(screen==SC_HELP&&help_back==SC_TITLE)){
    draw_title();
    if(screen==SC_CONFIRM){
      rect(0,0,SCR_W,SCR_H,RGBA(0,0,0,150)); panel(100,100,280,66);
      if(confirm_kind==2){
        text_c(240,112,C_BAD,"Delete this world?");
        text_c(240,126,C_TEXT,slot_info[del_slot].name);
        text_c(240,148,C_ACC,"X  delete forever        O  keep it");
      } else {
        text_c(240,112,C_BAD,"Start a new factory?");
        text_c(240,126,C_TEXT,"It uses the next free world slot.");
        text_c(240,148,C_ACC,"X  start        O  cancel");
      }
    }
    if(screen==SC_WORLDS||screen==SC_NEWWORLD||screen==SC_NAME){ rect(0,0,SCR_W,SCR_H,RGBA(8,6,16,190)); ui2_draw(); }
    if(screen==SC_HELP) draw_help();
  } else if(screen==SC_WSET||screen==SC_ITEMPICK){
    vgrad(0,0,SCR_W,SCR_H,RGB(26,21,40),RGB(10,8,18));
    ui2_draw();
  } else if(screen==SC_RESEARCH||screen==SC_BOOK||screen==SC_CALC||screen==SC_STATS||screen==SC_ENV||screen==SC_PLAN){
    vgrad(0,0,SCR_W,SCR_H,RGB(26,21,40),RGB(10,8,18));
    glow(420,250,190,RGBA(255,110,40,46)); glow(40,30,150,RGBA(90,110,255,36));
    if(screen==SC_RESEARCH) draw_research();
    else if(screen==SC_BOOK) draw_book();
    else if(screen==SC_CALC) draw_calc();
    else if(screen==SC_PLAN) draw_plan();
    else if(screen==SC_STATS) draw_stats();
    else draw_env();
  } else {
    int play=screen==SC_PLAY;
    draw_world(&view,clock_s,play&&(tool==T_WIRE||tool==B_POLE));
    if(play){
      int x,y;
      if(tool==T_WIRE){
        if(wire_from>=0){
          const Building *a=&W.b[wire_from]; int w,h;
          if(!a->type) wire_from=-1;
          else { footprint(a->type,a->rot,&w,&h);
            line(sx(&view,a->x+w*0.5f),sy(&view,a->y+h*0.5f),sx(&view,W.cam_x+0.5f),sy(&view,W.cam_y+0.5f),2,RGBA(140,220,255,230)); }
        }
        { int hb=wire_from>=0?wire_from:building_at(W.cam_x,W.cam_y);
          if(hb>=0 && W.b[hb].type && uses_power(W.b[hb].type)) draw_reach_building(hb,wire_from>=0?1.0f:0.55f,1); }
        draw_ghost(&view,0,W.cam_x,W.cam_y,0,1);
      } else if(tool==T_COPY||tool==T_ERASE){
        if(zone_set) draw_zone(&view,zone_x,zone_y,W.cam_x,W.cam_y,tool==T_ERASE);
        draw_ghost(&view,0,W.cam_x,W.cam_y,0,1);
      } else if(tool==T_PASTE){
        int ox,oy; paste_origin(&ox,&oy);
        draw_blueprint(&view,ox,oy);
        draw_ghost(&view,0,W.cam_x,W.cam_y,0,1);
      } else if(tool){
        tool_origin(&x,&y);
        if(tool<100 && (tool==B_POLE||MACHINES[tool].kind==K_POWER)){ int gw,gh; footprint(tool,tool_rot,&gw,&gh); draw_reach(x+gw*0.5f,y+gh*0.5f,tool,0.7f,1,-1); }
        draw_ghost(&view,tool,x,y,tool_rot,tool<100?can_place(tool,x,y,tool_rot)&&affordable(tool):in_land(x,y)&&building_at(x,y)<0);
      } else {
        int b=building_at(W.cam_x,W.cam_y);
        if(rng_t>0 && rng_b>=0 && W.b[rng_b].type) draw_reach_building(rng_b,rng_t>1?1.0f:rng_t,1);
        if(b>=0){ int w,h; const Building *s=&W.b[b]; float ts=view.tile; footprint(s->type,s->rot,&w,&h);
          frame(sx(&view,s->x)-2,sy(&view,s->y)-2,w*ts+4,h*ts+4,RGBA(255,230,180,220)); }
        draw_ghost(&view,0,W.cam_x,W.cam_y,0,1);
      }
    }
    if(play) draw_hud();
    else {
      rect(0,0,SCR_W,SCR_H,RGBA(8,6,16,110));
      if(screen==SC_BUILD){ draw_build(); textf(14,12,C_GOOD,"BUILD    money %s",money_str(W.money)); }
      else if(screen==SC_INSPECT) draw_inspect();
      else if(screen==SC_MENU) draw_menu();
      else if(screen==SC_HELP) draw_help();
      else if(screen==SC_OFFLINE) draw_offline();
    }
  }
  if(toast_t>0){
    int w=text_w(toast)+18; float y=screen==SC_PLAY?SCR_H-50:SCR_H-32;
    rect(240-w/2,y,w,15,toast_bad?RGBA(110,16,22,244):RGBA(20,14,30,238)); frame(240-w/2,y,w,15,toast_bad?C_BAD:C_ACC);
    text_c(240,y+4,RGB(255,240,220),toast);
  }
  gfx_end();
}

void app_init(const char *path){
  snprintf(base_path,sizeof(base_path),"%s",path);
  snprintf(cfg_path,sizeof(cfg_path),"%s.cfg",path);
  last_slot=0; load_cfg();
  last_wall=wall_clock();
  refresh_slots();
  { int s=last_slot; if(!slot_info[s].exists){ int i; for(i=0;i<NSLOTS;i++) if(slot_info[i].exists){ s=i; break; } } use_slot(s); }
  sim_new(); screen=SC_TITLE; title_sel=0; quit_flag=0; prev_btn=0;
  snap_cam();
}
int app_wants_quit(void){ return quit_flag; }
/* HOME > Quit keeps your progress */
void app_shutdown(void){ if(playing()) save_game(save_path); }
void app_save_now(void){ if(playing() && !dragging) save_game(save_path); }

/* used by the screenshot tool */
/* self-check of the list ordering; returns 0 when fine, else a code */
int app_test_lists(void){
  int m,so,i,k,c,tot=0;
  for(m=0;m<2;m++) for(so=0;so<(m?6:5);so++){
    bk_mode=m; if(m) bk_sort_m=so; else bk_sort_i=so; bk_rebuild();
    if(bk_n<10) return 1;
    for(i=1;i<bk_n;i++) if(bk_less(m,so,bk_ord[i],bk_ord[i-1])) return 2+10*so;
    for(i=0;i<bk_n;i++) if(m&&!machine_in_book(bk_ord[i])) return 3;
  }
  bk_mode=0; bk_sort_i=0; bk_rebuild();
  for(i=0;i<bk_n;i++) if(bk_ord[i]!=i+1) return 4; /* default = id order */
  for(c=1;c<RC_COUNT;c++){ res_cat=c; res_sort=0; res_rebuild(); if(!res_n) return 5; tot+=res_n;
    for(i=0;i<res_n;i++) if(RES_CAT[res_ord[i]]!=c) return 6; }
  if(tot!=NRESEARCH) return 7;
  for(so=1;so<4;so++){ res_cat=0; res_sort=so; res_rebuild(); if(res_n!=NRESEARCH) return 8;
    for(i=1;i<res_n;i++) if(res_less(res_ord[i],res_ord[i-1])) return 9; }
  (void)k; res_cat=0; res_sort=0; bk_sort_m=0; bk_mode=0; return 0;
}
void app_test_book(int mode,int id){ book_open(mode,id,SC_PLAY); }
void app_test_screen(int k){
  switch(k){
    case 0: screen=SC_STATS; break;
    case 1: worlds_enter(); break;
    case 2: nw_sel=0; nw_mode=1; snprintf(nw_name,sizeof(nw_name),"Sandbox Lab"); screen=SC_NEWWORLD; break;
    case 3: screen=SC_NAME; snprintf(name_buf,sizeof(name_buf),"My Factory"); name_len=10; name_sel=0; name_ret=SC_NEWWORLD; break;
    case 4: wset_enter(); break;
    case 5: screen=SC_RESEARCH; break;
    case 6: screen=SC_PLAY; break;
  }
}
void app_test_tool(int t){ screen=SC_PLAY; tool=t; zone_set=0; }
void screen_test_play(void){ screen=SC_PLAY; tool=0; }

int app_test_is_plan(void){ return screen==SC_PLAN; }
void app_test_plan(void){ plan_enter(); }
