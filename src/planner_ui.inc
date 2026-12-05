/* ------------------------------------------------------------------ planner screen
   Included by app.c. Cards for each step, links drawn between them, counts you
   can edit. See planner.c for the model. */
enum { PM_VIEW, PM_EDIT, PM_PICK, PM_MENU };
#define PL_CY 126            /* screen row of the canvas centre (canvas is y 24..228) */
static int pl_mode, pl_sel, pl_compact, pl_follow=1, pl_menu_sel, pick_n, pick_sel, pick_item;
static float pl_cx, pl_cy;
static short pick_list[160];
static const char *PL_MENU[]={"Choose a product (new plan)","Rebalance all counts","Pin selected recipe","Zoom to fit","Clear the plan","Back to the plan"};
#define NPLMENU 6

static void pl_relayout(void){ pl_solve(); pl_layout(pl_compact); }
static void pl_center(int snap){
  if(pl_sel<0||pl_sel>=PLAN.n) return;
  if(snap){ pl_cx=PV.box[pl_sel].x+PV.box[pl_sel].w*0.5f; pl_cy=PV.box[pl_sel].y+PV.box[pl_sel].h*0.5f; pl_follow=0; }
  else pl_follow=1;
}
static void pl_fit(void){
  pl_compact=PV.ncols>1; pl_layout(pl_compact);
  pl_cx=PV.width*0.5f; pl_cy=0; pl_follow=0;
}
static void pick_build(int item){
  int r,n=0,a,b;
  for(r=0;r<NRECIPES && n<160;r++){
    const Recipe *q=&RECIPES[r];
    if(!q->out[0].item) continue;
    if(item && q->out[0].item!=item && q->out[1].item!=item) continue;
    pick_list[n++]=(short)r;
  }
  for(a=1;a<n;a++){
    short v=pick_list[a]; b=a-1;
    while(b>=0){
      int c=strcmp(ITEMS[RECIPES[pick_list[b]].out[0].item].name,ITEMS[RECIPES[v].out[0].item].name);
      if(c>0 || (c==0 && pick_list[b]>v)){ pick_list[b+1]=pick_list[b]; b--; } else break;
    }
    pick_list[b+1]=v;
  }
  pick_n=n; pick_sel=0; pick_item=item; pl_mode=PM_PICK;
}
static void plan_enter(void){
  screen=SC_PLAN; pl_mode=PM_VIEW;
  if(pl_sel>=PLAN.n) pl_sel=0;
  pl_relayout();
  if(PLAN.n){ pl_center(1); } else { pick_build(0); }
}
/* the card to move to when the d-pad is pressed */
static int pl_neighbour(int dx,int dy){
  int i,best=-1; float bs=1e9f, cx, cy;
  if(pl_sel<0||pl_sel>=PLAN.n) return PLAN.n?0:-1;
  cx=PV.box[pl_sel].x+PV.box[pl_sel].w*0.5f; cy=PV.box[pl_sel].y+PV.box[pl_sel].h*0.5f;
  for(i=0;i<PLAN.n;i++) if(i!=pl_sel){
    float ex=PV.box[i].x+PV.box[i].w*0.5f-cx, ey=PV.box[i].y+PV.box[i].h*0.5f-cy;
    float along=ex*dx+ey*dy, perp=fabsf(ex*dy)+fabsf(ey*dx), sc;
    if(along<4) continue;
    sc=along+perp*2.5f;
    if(sc<bs){ bs=sc; best=i; }
  }
  return best;
}
static void pl_pick_choose(void){
  int r=pick_list[pick_sel];
  if(pick_item==0 && PLAN.n==0){
    pl_build_chain(r,1); pl_sel=0; pl_relayout(); pl_center(1); pl_mode=PM_EDIT;
    say("Set how many machines you want at the end");
  } else if(pick_item==0){
    int i=pl_add(r,1,1);
    if(i<0){ warn("The plan is full (28 steps)"); pl_mode=PM_VIEW; return; }
    pl_sel=i; pl_relayout(); pl_center(1); pl_mode=PM_EDIT;
  } else {
    int i=pl_add(r,0,0);  /* automatic: follows what the others need */
    if(i<0){ warn("The plan is full (28 steps)"); pl_mode=PM_VIEW; return; }
    pl_sel=i; pl_relayout(); pl_center(1); pl_mode=PM_VIEW; say("Added. Its count follows what the plan needs");
  }
}
static void plan_input(float dt,const Pad *pad){
  int d;
  if(pl_follow && PLAN.n && pl_sel>=0 && pl_sel<PLAN.n){
    float tx=PV.box[pl_sel].x+PV.box[pl_sel].w*0.5f, ty=PV.box[pl_sel].y+PV.box[pl_sel].h*0.5f, k=dt*10; if(k>1) k=1;
    pl_cx+=(tx-pl_cx)*k; pl_cy+=(ty-pl_cy)*k;
  }
  if(pl_mode==PM_PICK){
    if(dpad_step[0] && pick_sel>0) pick_sel--;
    if(dpad_step[1] && pick_sel<pick_n-1) pick_sel++;
    if(pressed&BTN_L){ pick_sel-=10; if(pick_sel<0) pick_sel=0; }
    if(pressed&BTN_R){ pick_sel+=10; if(pick_sel>pick_n-1) pick_sel=pick_n-1; }
    if((pressed&BTN_CROSS) && pick_n) pl_pick_choose();
    if((pressed&BTN_SELECT) && pick_n) book_open(0,RECIPES[pick_list[pick_sel]].out[0].item,SC_PLAN);
    if(pressed&BTN_CIRCLE){ if(PLAN.n) pl_mode=PM_VIEW; else screen=SC_MENU; }
    return;
  }
  if(pl_mode==PM_MENU){
    pl_menu_sel=nav(pl_menu_sel,NPLMENU);
    if(pressed&(BTN_CIRCLE|BTN_START)) pl_mode=PM_VIEW;
    if(pressed&BTN_CROSS) switch(pl_menu_sel){
      case 0: pick_build(0); if(PLAN.n) say("This replaces the current plan"); break;
      case 1: pl_rebalance(); pl_layout(pl_compact); pl_mode=PM_VIEW; say("Every step now follows the target"); break;
      case 2:
        if(PLAN.n){ int r=PLAN.nd[pl_sel].recipe, q=pin_toggle(r);
          say(q==1?"Pinned. It stays on screen while you build":q==0?"Unpinned":"Pin list is full (6)"); }
        pl_mode=PM_VIEW; break;
      case 3: pl_fit(); pl_mode=PM_VIEW; break;
      case 4: pl_clear(); pl_mode=PM_VIEW; pick_build(0); break;
      default: pl_mode=PM_VIEW; break;
    }
    return;
  }
  if(!PLAN.n){ pick_build(0); return; }
  if(pl_sel>=PLAN.n) pl_sel=PLAN.n-1;
  if(pl_mode==PM_EDIT){
    PlNode *nd=&PLAN.nd[pl_sel]; float v=nd->count; int chg=0;
    if(dpad_step[0]){ v+=1; chg=1; }
    if(dpad_step[1]){ v-=1; chg=1; }
    if(dpad_step[3]){ v+=0.1f; chg=1; }
    if(dpad_step[2]){ v-=0.1f; chg=1; }
    if(pressed&BTN_R){ v*=2; chg=1; }
    if(pressed&BTN_L){ v*=0.5f; chg=1; }
    if(pressed&BTN_TRIANGLE){ v=ceilf(v-0.001f); chg=1; }
    if(chg){ if(v<0.1f) v=0.1f; if(v>999) v=999; v=floorf(v*100+0.5f)/100; nd->count=v; nd->fixed=1; pl_solve(); }
    if((pressed&BTN_SQUARE) && pl_sel!=PLAN.target){ nd->fixed=0; pl_solve(); say("Automatic again: follows what the plan needs"); }
    if(pressed&(BTN_CROSS|BTN_CIRCLE)) pl_mode=PM_VIEW;
    return;
  }
  /* viewing */
  if(dpad_step[0]){ d=pl_neighbour(0,-1); if(d>=0){ pl_sel=d; pl_follow=1; } }
  if(dpad_step[1]){ d=pl_neighbour(0,1);  if(d>=0){ pl_sel=d; pl_follow=1; } }
  if(dpad_step[2]){ d=pl_neighbour(-1,0); if(d>=0){ pl_sel=d; pl_follow=1; } }
  if(dpad_step[3]){ d=pl_neighbour(1,0);  if(d>=0){ pl_sel=d; pl_follow=1; } }
  if(fabsf(pad->ax)>0.25f||fabsf(pad->ay)>0.25f){ pl_cx+=pad->ax*300*dt; pl_cy+=pad->ay*300*dt; pl_follow=0; }
  if((pressed&BTN_L) && !pl_compact){ pl_compact=1; pl_layout(1); pl_center(1); }
  if((pressed&BTN_R) && pl_compact){ pl_compact=0; pl_layout(0); pl_center(1); }
  if(pressed&BTN_CROSS) pl_mode=PM_EDIT;
  if(pressed&BTN_TRIANGLE){
    int k, item=0; const Recipe *r=&RECIPES[PLAN.nd[pl_sel].recipe];
    for(k=0;k<3 && !item;k++) if(r->in[k].item && pl_in_state(pl_sel,k)==2) item=r->in[k].item;
    pick_build(item);
    if(item) say("Pick what makes the missing input");
  }
  if(pressed&BTN_SQUARE){
    say("Step removed"); pl_remove(pl_sel); if(pl_sel>=PLAN.n) pl_sel=PLAN.n-1; if(pl_sel<0) pl_sel=0;
    pl_relayout(); if(PLAN.n) pl_center(0);
  }
  if(pressed&BTN_SELECT) book_open(0,RECIPES[PLAN.nd[pl_sel].recipe].out[0].item,SC_PLAN);
  if(pressed&BTN_START){ pl_mode=PM_MENU; pl_menu_sel=0; }
  if(pressed&BTN_CIRCLE) screen=SC_MENU;
}

/* ---- drawing ---- */
static void fit_name(char *dst,int cap,const char *src,int maxc){
  int n=(int)strlen(src);
  if(maxc<1) maxc=1;
  if(n<=maxc){ snprintf(dst,cap,"%s",src); return; }
  if(maxc>cap-1) maxc=cap-1;
  memcpy(dst,src,maxc); dst[maxc-1]='.'; dst[maxc]=0;
}
static uint32_t pl_state_col(int st){ return st==2?RGB(255,160,60):st==1?C_BAD:RGB(96,224,150); }
static int pl_worst(int i){
  const Recipe *r=&RECIPES[PLAN.nd[i].recipe]; int k, w=0;
  for(k=0;k<3;k++) if(r->in[k].item){ int s=pl_in_state(i,k); if(s==2) return 2; if(s>w) w=s; }
  return w;
}
static void draw_chip(float x,float y,float w,int item,float rate,int st,int out){
  char nm[28], b[40]; uint32_t fill, fr;
  if(out){ fill=RGB(66,28,34); fr=st==1?RGB(236,206,84):st==2?RGB(120,86,90):RGB(206,84,84); }
  else   { fill=st==1?RGB(84,26,30):st==2?RGB(92,56,20):RGB(24,66,42); fr=st==1?C_BAD:st==2?RGB(255,160,60):RGB(80,206,128); }
  rect(x,y,w,12,fill); frame(x,y,w,12,fr);
  draw_item(item,x+7,y+6,3);
  snprintf(b,sizeof(b),"%s ",num(rate));
  fit_name(nm,sizeof(nm),ITEMS[item].name,(int)((w-14)/6)-(int)strlen(b));
  strncat(b,nm,sizeof(b)-strlen(b)-1);
  text(x+14,y+2,out&&st==2?C_DIM:C_TEXT,b);
}
static void pl_anchor(int i,int out,int slot,float *ax,float *ay){
  const PlBox *b=&PV.box[i]; float x=240+b->x-pl_cx, y=PL_CY+b->y-pl_cy;
  *ax=out? x+b->w : x;
  *ay=pl_compact? y+14 : y+54+13*slot+6;
}
static void pl_hseg(float x0,float x1,float y,float th,uint32_t c){ if(x1<x0){ float t=x0; x0=x1; x1=t; } rect(x0-th*0.5f,y-th*0.5f,x1-x0+th,th,c); }
static void pl_vseg(float x,float y0,float y1,float th,uint32_t c){ if(y1<y0){ float t=y0; y0=y1; y1=t; } rect(x-th*0.5f,y0-th*0.5f,th,y1-y0+th,c); }
static void pl_draw_edges(void){
  int e;
  for(e=0;e<PV.nedges;e++){
    const PlEdge *ed=&PV.edge[e]; const Recipe *rp=&RECIPES[PLAN.nd[ed->from].recipe], *rq=&RECIPES[PLAN.nd[ed->to].recipe];
    int os=0,is=0,k, hot=(ed->from==pl_sel||ed->to==pl_sel);
    float x1,y1,x2,y2,xm,th=hot?2.0f:1.0f; uint32_t c=ITEMS[ed->item].color;
    for(k=0;k<2;k++) if(rp->out[k].item==ed->item){ os=k; break; }
    for(k=0;k<3;k++) if(rq->in[k].item==ed->item){ is=k; break; }
    pl_anchor(ed->from,1,os,&x1,&y1); pl_anchor(ed->to,0,is,&x2,&y2);
    if((x1<-20&&x2<-20)||(x1>SCR_W+20&&x2>SCR_W+20)||(y1<20&&y2<20)||(y1>236&&y2>236)) continue;
    c=hot? (c|0xff000000u) : alpha(c,170);
    xm = x2>x1+16 ? x1+(x2-x1)*0.5f + ((ed->item*7)%5-2)*3 : x1+12;
    if(x2>x1+16){
      pl_hseg(x1,xm,y1,th,c); pl_vseg(xm,y1,y2,th,c); pl_hseg(xm,x2-4,y2,th,c);
    } else { /* feeds backwards: loop around */
      pl_hseg(x1,xm,y1,th,c); pl_vseg(xm,y1,y1+((y2>y1)?24:-24),th,c); pl_hseg(x2-12,xm,y1+((y2>y1)?24:-24),th,c);
      pl_vseg(x2-12,y1+((y2>y1)?24:-24),y2,th,c); pl_hseg(x2-12,x2-4,y2,th,c);
    }
    tri(x2,y2,c,x2-5,y2-3,c,x2-5,y2+3,c);
  }
}
static void pl_draw_card(int i){
  const Recipe *r=&RECIPES[PLAN.nd[i].recipe]; const MachineDef *m=&MACHINES[r->machine];
  const PlBox *bx=&PV.box[i]; float x=240+bx->x-pl_cx, y=PL_CY+bx->y-pl_cy, w=bx->w, h=bx->h;
  int sel=i==pl_sel, whole=PLAN.nd[i].count>0.001f?(int)ceilf(PLAN.nd[i].count-0.001f):0, k;
  char b[48], nm[32]; uint32_t bord=sel?RGB(255,236,170):RGB(196,150,60), st=pl_state_col(pl_worst(i));
  if(x>SCR_W||x+w<0||y>SCR_H-14||y+h<22) return;
  if(sel) glow(x+w*0.5f,y+h*0.5f,w*0.7f,RGBA(255,170,70,60));
  rect(x+2,y+3,w,h,RGBA(0,0,0,110));
  rect(x,y,w,h,RGB(24,23,30)); frame(x,y,w,h,bord); if(sel) frame(x+1,y+1,w-2,h-2,RGBA(255,236,170,120));
  if(pl_compact){
    fit_name(nm,sizeof(nm),ITEMS[r->out[0].item].name,(int)((w-12)/6)-7);
    rect(x+1,y+1,3,h-2,st);
    snprintf(b,sizeof(b),"%sx",num(PLAN.nd[i].count)); text(x+8,y+4,PLAN.nd[i].fixed?C_TEXT:RGB(255,222,110),b);
    text(x+8+(int)strlen(b)*6+4,y+4,RGB(255,244,228),nm);
    fit_name(nm,sizeof(nm),m->name,(int)((w-12)/6));
    text(x+8,y+16,RGB(110,206,150),nm);
    if(i==PLAN.target) text_r(x+w-4,y+16,C_ACC,"*");
    return;
  }
  rect(x+1,y+1,3,h-2,st);
  text(x+8,y+4,PLAN.nd[i].fixed?C_DIM:RGB(150,130,70),PLAN.nd[i].fixed?(i==PLAN.target?"TARGET":"SET"):"AUTO");
  fit_name(nm,sizeof(nm),ITEMS[r->out[0].item].name,22);
  text_c(x+w*0.5f,y+4,RGB(255,200,90),nm);
  textf(x+8,y+17,C_DIM,"Cycle %ss",num(r->time));
  fit_name(nm,sizeof(nm),m->name,16); text_r(x+w-6,y+17,RGB(110,226,160),nm);
  if(m->power>0) textf(x+8,y+28,C_TEXT,"Power %s kMF/s",num(m->power*whole));
  else if(m->gen>0) textf(x+8,y+28,RGB(255,222,110),"Gives %s kMF/s",num(m->gen*whole));
  else text(x+8,y+28,C_DIM,"No power");
  if(m->pollution>0) textf(x+8,y+39,C_BAD,"Pollution +%s",num(m->pollution*whole));
  else if(m->pollution<0) textf(x+8,y+39,C_GOOD,"Scrubs %s",num(-m->pollution*whole));
  else text(x+8,y+39,C_DIM,"Clean");
  snprintf(b,sizeof(b),"%s",num(PLAN.nd[i].count));
  text2(x+w-6-(int)strlen(b)*12,y+28,sel&&pl_mode==PM_EDIT?RGB(255,255,255):RGB(255,222,110),2,b);
  textf(x+w-6-text_w("build 00"),y+43,C_DIM,"build %d",whole); /* whole machines to place */
  for(k=0;k<3;k++) if(r->in[k].item) draw_chip(x+6,y+54+13*k,w/2-9,r->in[k].item,pl_rate_in(i,k),pl_in_state(i,k),0);
  for(k=0;k<2;k++) if(r->out[k].item) draw_chip(x+w/2+3,y+54+13*k,w/2-9,r->out[k].item,pl_rate_out(i,k),pl_out_state(i,k),1);
}
static void draw_pick(void){
  int i, first=pick_sel-5; const Recipe *q;
  if(first>pick_n-12) first=pick_n-12;
  if(first<0) first=0;
  titlebar(PLAN.n?"ADD A STEP":"NEW PLAN");
  if(pick_item) text(150,8,C_BLUE,"making:"), text(198,8,RGB(255,244,228),ITEMS[pick_item].name);
  else text(150,8,C_DIM,"choose what the factory should make");
  panel(6,28,250,226);
  for(i=first;i<pick_n&&i<first+12;i++){
    float y=33+(i-first)*18.0f; const Recipe *rc=&RECIPES[pick_list[i]]; char nm[28];
    int open=unlocked(rc->machine);
    if(i==pick_sel) row_hl(10,y-1,242,17);
    draw_item(rc->out[0].item,22,y+7,5);
    fit_name(nm,sizeof(nm),ITEMS[rc->out[0].item].name,19);
    text(34,y+1,i==pick_sel?RGB(255,244,228):C_TEXT,nm);
    fit_name(nm,sizeof(nm),MACHINES[rc->machine].name,19);
    text(34,y+9,open?RGB(110,206,150):C_DIM,nm);
    if(!open) text_r(248,y+5,C_DIM,"locked");
  }
  if(first>0) text(244,32,C_ACC,"^");
  if(first+12<pick_n) text(244,240,C_ACC,"v");
  panel(262,28,212,226);
  q=&RECIPES[pick_list[pick_sel]];
  text(270,36,C_ACC,MACHINES[q->machine].name);
  textf(270,48,C_DIM,"takes %ss per cycle",num(q->time));
  textf(270,59,C_TEXT,"Power %s kMF/s",num(MACHINES[q->machine].power));
  text(270,76,C_ACC,"NEEDS");
  { int k, y=88; for(k=0;k<3;k++) if(q->in[k].item){ draw_item(q->in[k].item,276,y+4,4); textf(286,y,C_TEXT,"%d  %s",q->in[k].n,ITEMS[q->in[k].item].name); y+=12; }
    if(y==88) text(270,y,C_DIM,"nothing (extractor)");
    y+=6; text(270,y,C_ACC,"MAKES"); y+=12;
    for(k=0;k<2;k++) if(q->out[k].item){ draw_item(q->out[k].item,276,y+4,4); textf(286,y,C_GOOD,"%d  %s",q->out[k].n,ITEMS[q->out[k].item].name); y+=12; }
  }
  hintbar("UP/DOWN choose   L/R page   X add   SELECT book   O back");
}
static void draw_plan(void){
  int i, short_n=0; char b[96];
  if(pl_mode==PM_PICK){ draw_pick(); return; }
  /* canvas */
  rect(0,23,SCR_W,SCR_H-23,RGB(18,17,22));
  if(!gfx_low){ int gx,gy; float ox=fmodf(-pl_cx,24.0f), oy=fmodf(-pl_cy,24.0f); if(ox<0) ox+=24; if(oy<0) oy+=24;
    for(gx=(int)ox;gx<SCR_W;gx+=24) for(gy=24+(int)oy;gy<230;gy+=24) rect(gx,gy,1,1,RGBA(255,255,255,26)); }
  if(!PLAN.n){
    text_c(240,110,C_TEXT,"No plan yet.");
    text_c(240,126,C_DIM,"Press X to choose a product. The planner builds its whole supply chain.");
  } else {
    pl_draw_edges();
    for(i=0;i<PLAN.n;i++) if(i!=pl_sel) pl_draw_card(i);
    pl_draw_card(pl_sel);
  }
  /* title and summary sit on top of anything that scrolls under them */
  titlebar("PLANNER");
  if(PLAN.n && PLAN.target>=0){
    snprintf(b,sizeof(b),"%sx %s",num(PLAN.nd[PLAN.target].count),ITEMS[RECIPES[PLAN.nd[PLAN.target].recipe].out[0].item].name);
    text_r(472,8,RGB(255,222,110),b);
  }
  for(i=0;i<PLAN.n;i++) if(pl_worst(i)) short_n++;
  panel(4,231,472,24);
  textf(12,235,C_TEXT,"%d machines   Power %s kMF/s   Cost %s",PV.machines,num(PV.power),money_str(PV.cost));
  textf(12,245,PV.pollution>0?C_BAD:C_GOOD,"Pollution +%s",num(PV.pollution));
  textf(150,245,C_GOOD,"Spare output worth $%s/s",num(PV.income));
  if(short_n) textf(360,245,C_BAD,"%d step%s short",short_n,short_n>1?"s":"");
  else if(PLAN.n) text(360,245,C_GOOD,"all steps fed");
  if(pl_mode==PM_MENU){
    rect(0,0,SCR_W,SCR_H,RGBA(6,4,12,150)); panel(130,60,220,128);
    text2(176,66,C_ACC,2,"PLANNER");
    for(i=0;i<NPLMENU;i++){
      float y=88+i*16.0f;
      if(i==pl_menu_sel) row_hl(138,y-3,204,15);
      text(148,y+1,i==pl_menu_sel?RGB(255,244,228):C_TEXT,PL_MENU[i]);
    }
    hintbar("X select   O back");
  } else if(pl_mode==PM_EDIT){
    hintbar("U/D +-1  L/R +-0.1  L1/R1 half/double  TRI round up  SQ auto  X ok");
  } else if(!PLAN.n) hintbar("X choose a product   O back");
  else hintbar("X count  TRI add  SQUARE remove  L/R zoom  SELECT book  START menu");
}
