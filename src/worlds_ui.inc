/* ------------------------------------------------------------------ worlds, world settings, sandbox pickers
   Included by app.c after the planner. Slots: up to 8 named worlds, each normal or sandbox. */
static int wl_sel, nw_sel, nw_mode, ws_sel, ws_ack, ws_pend=-1, ws_pend_val, ip_sel, ip_b=-1, ip_n;
static char nw_name[24], name_buf[24]; static int name_len, name_sel, name_ret, name_slot=-1;
static short ip_list[I_COUNT];

static void time_str(char *dst,size_t n,double s){
  int m=(int)(s/60);
  if(m<60) snprintf(dst,n,"%dm",m); else snprintf(dst,n,"%dh %02dm",m/60,m%60);
}
static void worlds_enter(void){ refresh_slots(); wl_sel=cur_slot; screen=SC_WORLDS; }
static void nw_default_name(int slot){ snprintf(nw_name,sizeof(nw_name),"%s %d",nw_mode?"Sandbox":"World",slot+1); }

/* ---- the name editor: a letter grid, because the PSP has no keyboard ---- */
static const char NAME_CH[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 -_.'!&";
#define NAME_COLS 14
#define NAME_N ((int)sizeof(NAME_CH)-1)
static void name_open(const char *cur,int ret,int slot){
  snprintf(name_buf,sizeof(name_buf),"%s",cur); name_len=(int)strlen(name_buf); name_sel=0; name_ret=ret; name_slot=slot; screen=SC_NAME;
}
static void rename_slot(int s,const char *nm){
  char p[300];
  slot_path(base_path,s,p,sizeof(p));
  if(!load_game(p)){ warn("That world could not be read"); return; }
  snprintf(W.name,sizeof(W.name),"%s",nm);
  save_game_keep_clock(p);   /* renaming must not eat the offline time */
  refresh_slots();
}
static void name_done(void){
  while(name_len>0 && name_buf[name_len-1]==' ') name_buf[--name_len]=0;
  if(!name_len){ warn("A world needs a name"); return; }
  if(name_ret==SC_NEWWORLD){ snprintf(nw_name,sizeof(nw_name),"%s",name_buf); screen=SC_NEWWORLD; }
  else { rename_slot(name_slot,name_buf); screen=SC_WORLDS; }
}

/* ---- world settings ---- */
static const int OPT_B[]={700,1500,3000,6000,12000,25000,50000};
static const int OPT_W[]={1500,3000,6000,12000,25000,50000,100000};
static const int OPT_H[]={1,3,6,12,24,48,72};
static const int OPT_R[]={25,50,100,200,500,1000};
#define NOPT(a) ((int)(sizeof(a)/sizeof((a)[0])))
static const int *ws_opts(int row,int *n){
  switch(row){ case 0: *n=NOPT(OPT_B); return OPT_B; case 1: *n=NOPT(OPT_W); return OPT_W; case 2: *n=NOPT(OPT_H); return OPT_H; default: *n=NOPT(OPT_R); return OPT_R; }
}
static int ws_cur(int row){ return row==0?W.lim_b:row==1?W.lim_w:row==2?(W.lim_off>0?W.lim_off:DEF_OFFLINE_H):(W.lim_rsp>0?W.lim_rsp:100); }
static int ws_index(int row){
  int n,i,v=ws_cur(row),best=0; const int *o=ws_opts(row,&n);
  for(i=0;i<n;i++) if(o[i]<=v) best=i;
  return best;
}
static void wset_enter(void){ ws_sel=0; ws_pend=-1; screen=SC_WSET; }
static void ws_apply(int row,int v){
  char s[80];
  if(row==0){
    if(world_set_limits(v,W.lim_w)){ snprintf(s,sizeof(s),"Up to %d machines",W.lim_b); say(s); }
    else { snprintf(s,sizeof(s),"You have %d machines built, or memory ran out",W.bhi); warn(s); }
  } else if(row==1){
    if(world_set_limits(W.lim_b,v)){ snprintf(s,sizeof(s),"Up to %d wires",W.lim_w); say(s); }
    else { snprintf(s,sizeof(s),"You have %d wires, or memory ran out",W.nwires); warn(s); }
  } else if(row==2){ W.lim_off=v; snprintf(s,sizeof(s),"Offline gains now count up to %d h",v); say(s); }
  else { W.lim_rsp=v; snprintf(s,sizeof(s),"Research speed %d%%",v); say(s); }
}
static void ws_change(int dir){
  int n,i=ws_index(ws_sel),j; const int *o=ws_opts(ws_sel,&n);
  j=i+dir; if(j<0||j>=n) return;
  /* big increases can wreck the frame rate: ask once per session */
  if(dir>0 && ws_sel<2 && !ws_ack && ((ws_sel==0&&o[j]>=3000)||(ws_sel==1&&o[j]>=6000))){ ws_pend=ws_sel; ws_pend_val=o[j]; return; }
  ws_apply(ws_sel,o[j]);
}
static float ws_mem_mb(void){ return (W.lim_b*(float)sizeof(Building)+W.lim_w*(float)sizeof(Wire)+W.lim_b*28.0f)/1048576.0f; }

/* ---- sandbox item source picker ---- */
static int ip_cmp(const void *a,const void *b){ return strcmp(ITEMS[*(const short*)a].name,ITEMS[*(const short*)b].name); }
static void itempick_open(int b){
  int i;
  ip_n=0; for(i=1;i<I_COUNT;i++) ip_list[ip_n++]=(short)i;
  qsort(ip_list,ip_n,sizeof(short),ip_cmp);
  ip_b=b; ip_sel=0;
  for(i=0;i<ip_n;i++) if(ip_list[i]==W.b[b].cargo) ip_sel=i;
  screen=SC_ITEMPICK;
}

static void ui2_input(float dt,const Pad *pad){
  (void)dt; (void)pad;
  switch(screen){
  case SC_WORLDS: {
    wl_sel=nav(wl_sel,NSLOTS);
    if(pressed&BTN_CIRCLE){ screen=SC_TITLE; }
    if(pressed&BTN_CROSS){
      if(slot_info[wl_sel].exists){ use_slot(wl_sel); continue_game(); }
      else { nw_mode=0; nw_sel=2; nw_default_name(wl_sel); screen=SC_NEWWORLD; }
    }
    if((pressed&BTN_TRIANGLE) && slot_info[wl_sel].exists){ name_open(slot_info[wl_sel].name,SC_WORLDS,wl_sel); }
    if((pressed&BTN_SQUARE) && slot_info[wl_sel].exists){ del_slot=wl_sel; confirm_kind=2; screen=SC_CONFIRM; }
  } break;
  case SC_NEWWORLD:
    nw_sel=nav(nw_sel,3);
    if(dpad_step[2]||dpad_step[3]){ if(nw_sel==1){ int old=nw_mode; nw_mode=!nw_mode; if(!strncmp(nw_name,old?"Sandbox ":"World ",old?8:6)) nw_default_name(wl_sel); } }
    if(pressed&BTN_CROSS){
      if(nw_sel==0) name_open(nw_name,SC_NEWWORLD,wl_sel);
      else if(nw_sel==1){ int old=nw_mode; nw_mode=!nw_mode; if(!strncmp(nw_name,old?"Sandbox ":"World ",old?8:6)) nw_default_name(wl_sel); }
      else create_world(wl_sel,nw_mode,nw_name);
    }
    if(pressed&BTN_CIRCLE) screen=SC_WORLDS;
    break;
  case SC_NAME: {
    int rows=(NAME_N+NAME_COLS-1)/NAME_COLS;
    if(dpad_step[3]) name_sel=(name_sel+1)%NAME_N;
    if(dpad_step[2]) name_sel=(name_sel+NAME_N-1)%NAME_N;
    if(dpad_step[1]){ name_sel+=NAME_COLS; if(name_sel>=NAME_N) name_sel%=NAME_COLS; }
    if(dpad_step[0]){ name_sel-=NAME_COLS; if(name_sel<0){ name_sel+=NAME_COLS*rows; while(name_sel>=NAME_N) name_sel-=NAME_COLS; } }
    if((pressed&BTN_CROSS) && name_len<(int)sizeof(name_buf)-4){ name_buf[name_len++]=NAME_CH[name_sel]; name_buf[name_len]=0; }
    if((pressed&BTN_SQUARE) && name_len>0) name_buf[--name_len]=0;
    if(pressed&BTN_TRIANGLE){ if(name_len<(int)sizeof(name_buf)-4){ name_buf[name_len++]=' '; name_buf[name_len]=0; } }
    if(pressed&(BTN_START|BTN_R)) name_done();
    if(pressed&BTN_CIRCLE) screen=name_ret;
  } break;
  case SC_WSET:
    if(ws_pend>=0){
      if(pressed&BTN_CROSS){ ws_ack=1; ws_apply(ws_pend,ws_pend_val); ws_pend=-1; }
      if(pressed&BTN_CIRCLE) ws_pend=-1;
      break;
    }
    ws_sel=nav(ws_sel,4);
    if(dpad_step[2]) ws_change(-1);
    if(dpad_step[3]||(pressed&BTN_CROSS)) ws_change(1);
    if(pressed&(BTN_CIRCLE|BTN_START)) screen=SC_MENU;
    break;
  case SC_ITEMPICK:
    if(dpad_step[0] && ip_sel>0) ip_sel--;
    if(dpad_step[1] && ip_sel<ip_n-1) ip_sel++;
    if(pressed&BTN_L){ ip_sel-=10; if(ip_sel<0) ip_sel=0; }
    if(pressed&BTN_R){ ip_sel+=10; if(ip_sel>ip_n-1) ip_sel=ip_n-1; }
    if(pressed&BTN_CROSS){
      if(ip_b>=0 && W.b[ip_b].type==B_SB_SOURCE){ W.b[ip_b].cargo=ip_list[ip_sel]; W.b[ip_b].out[0].n=0; say("Source set"); }
      screen=SC_PLAY;
    }
    if(pressed&BTN_SELECT) book_open(0,ip_list[ip_sel],SC_ITEMPICK);
    if(pressed&(BTN_CIRCLE|BTN_START)) screen=SC_PLAY;
    break;
  }
}

static const char *mode_tag(int m){ return m?"SANDBOX":"NORMAL"; }
static uint32_t mode_col(int m){ return m?RGB(110,200,255):C_ACC; }
static void draw_worlds_screen(void){
  int i;
  panel(40,18,400,236);
  text2(176,24,C_ACC,2,"WORLDS");
  for(i=0;i<NSLOTS;i++){
    float y=48+i*25.0f; const SaveInfo *si=&slot_info[i]; char b[32];
    if(i==wl_sel) row_hl(46,y-3,388,24);
    textf(54,y+6,C_DIM,"%d",i+1);
    if(!si->exists){ text(72,y+6,C_DIM,"- empty -   press X to create one"); continue; }
    if(!si->valid){ text(72,y+6,C_BAD,"damaged save"); continue; }
    text(72,y,i==wl_sel?RGB(255,244,228):C_TEXT,si->name);
    rect(72,y+11,text_w(mode_tag(si->mode))+8,10,alpha(mode_col(si->mode),60)); text(76,y+12,mode_col(si->mode),mode_tag(si->mode));
    time_str(b,sizeof(b),si->played);
    textf(210,y+12,C_DIM,"played %s",b);
    if(si->mode) text_r(426,y+6,RGB(110,200,255),"INFINITE");
    else text_r(426,y+6,C_GOOD,money_str(si->money));
    if(i==cur_slot) text(180,y,C_GOOD,"last played");
  }
  hintbar("X open / create   TRIANGLE rename   SQUARE delete   O back");
}
static void draw_newworld(void){
  static const char *LAB[3]={"Name","Game mode","Create world"};
  int i;
  panel(90,50,300,176);
  text2(160,58,C_ACC,2,"NEW WORLD");
  for(i=0;i<3;i++){
    float y=90+i*30.0f;
    if(i==nw_sel) row_hl(98,y-4,284,26);
    text(108,y+4,i==2?C_GOOD:C_DIM,LAB[i]);
    if(i==0) text_r(374,y+4,C_TEXT,nw_name);
    if(i==1){ text_r(374,y+4,mode_col(nw_mode),mode_tag(nw_mode)); }
  }
  text_wrap(100,176,280,C_DIM,nw_mode?"Sandbox: infinite money, everything researched, free building and special machines (Infinite Power, Infinite Source, Void).":"Normal: start with $1000 and earn your way up.");
  hintbar("UP/DOWN choose   LEFT/RIGHT mode   X select   O back");
}
static void draw_nameedit(void){
  int i, rows=(NAME_N+NAME_COLS-1)/NAME_COLS;
  panel(50,40,380,190);
  text2(150,46,C_ACC,2,"NAME THE WORLD");
  rect(70,72,340,16,RGB(14,12,24)); frame(70,72,340,16,C_ACC);
  text(76,76,C_TEXT,name_buf);
  if(fmodf(clock_s,0.8f)<0.5f) rect(76+text_w(name_buf),76,6,9,C_ACC);
  for(i=0;i<NAME_N;i++){
    int cx=i%NAME_COLS, cy=i/NAME_COLS; float x=76+cx*24.0f, y=100+cy*20.0f; char s[2]={NAME_CH[i],0};
    if(i==name_sel) rect(x-4,y-3,22,18,RGB(150,92,52));
    text_c(x+7,y+2,i==name_sel?RGB(255,244,228):C_TEXT,s);
  }
  (void)rows;
  hintbar("D-pad pick   X add   SQUARE delete   TRIANGLE space   START done   O cancel");
}
static void draw_wset(void){
  static const char *LAB[4]={"Max machines","Max wires","Offline gains cap","Research speed"};
  int i, nb=W.bhi?W.bhi:0, used=0;
  titlebar("WORLD SETTINGS");
  text_r(472,8,mode_col(W.mode),W.name);
  panel(8,28,464,226);
  rect(14,34,452,26,RGBA(120,60,20,200)); frame(14,34,452,26,C_ACC);
  text_wrap(20,37,440,RGB(255,214,150),"Warning: higher limits can cost a lot of frame rate. Try Medium or Low graphics and zoom out on big factories.");
  for(i=0;i<NB;i++) if(W.b[i].type) used++;
  (void)nb;
  for(i=0;i<4;i++){
    float y=72+i*34.0f; int v=ws_cur(i); char b[48];
    if(i==ws_sel) row_hl(14,y-4,452,32);
    text(24,y+2,i==ws_sel?RGB(255,244,228):C_TEXT,LAB[i]);
    if(i==0){ snprintf(b,sizeof(b),"%d",v); textf(24,y+14,C_DIM,"using %d  (default %d, x%.0f)",used,DEF_MAXB,(float)v/DEF_MAXB); }
    else if(i==1){ snprintf(b,sizeof(b),"%d",v); textf(24,y+14,C_DIM,"using %d  (default %d, x%.0f)",W.nwires,DEF_MAXW,(float)v/DEF_MAXW); }
    else if(i==2){ snprintf(b,sizeof(b),"%d h",v); text(24,y+14,C_DIM,"how long away time still pays (default 12 h)"); }
    else { snprintf(b,sizeof(b),"%d%%",v); text(24,y+14,C_DIM,"how fast research stations earn points (default 100%)"); }
    { int n; const int *o=ws_opts(i,&n); uint32_t col=C_GOOD; int idx=ws_index(i);
      if(i<2 && idx>=3) col=idx>=5?C_BAD:C_ACC;
      text_r(440,y+6,col,b);
      if(idx>0) text(444,y+6,C_DIM,"<");
      if(idx<n-1) text(458,y+6,C_DIM,">");
      (void)o; }
  }
  textf(24,214,C_DIM,"Memory used by these limits: about %.1f MB",ws_mem_mb());
  text(24,226,C_DIM,"You cannot go below what is already built.");
  hintbar("UP/DOWN choose   LEFT/RIGHT change   O back");
  if(ws_pend>=0){
    rect(0,0,SCR_W,SCR_H,RGBA(0,0,0,170)); panel(70,86,340,92);
    text_c(240,94,C_BAD,"This may slow the game a lot");
    text_wrap(80,110,320,C_TEXT,"Thousands of machines and wires are heavy for a PSP. Expect lower FPS on big factories. You can lower the limit again later.");
    text_c(240,160,C_ACC,"X  apply        O  cancel");
  }
}
static void draw_itempick(void){
  int i, first=ip_sel-5; const ItemDef *it;
  if(first>ip_n-12) first=ip_n-12;
  if(first<0) first=0;
  titlebar("CHOOSE WHAT IT SUPPLIES");
  panel(6,28,250,226);
  for(i=first;i<ip_n&&i<first+12;i++){
    float y=33+(i-first)*18.0f; const ItemDef *d=&ITEMS[ip_list[i]];
    if(i==ip_sel) row_hl(10,y-1,242,17);
    draw_item(ip_list[i],22,y+7,5);
    text(34,y+5,i==ip_sel?RGB(255,244,228):C_TEXT,d->name);
    if(is_fluid(ip_list[i])) text_r(248,y+5,C_BLUE,"fluid");
  }
  if(first>0) text(244,32,C_ACC,"^");
  if(first+12<ip_n) text(244,240,C_ACC,"v");
  panel(262,28,212,226);
  it=&ITEMS[ip_list[ip_sel]];
  draw_item(ip_list[ip_sel],290,64,16);
  text(270,100,C_ACC,it->name);
  textf(270,114,C_DIM,"%s",is_fluid(ip_list[ip_sel])?"fluid":"solid");
  textf(270,126,C_GOOD,"worth $%s each",num(it->value));
  text_wrap(270,148,196,C_DIM,"The Infinite Source never runs out. Pipe it away or place it against a machine.");
  hintbar("UP/DOWN choose  L/R page  X set  SELECT book  O cancel");
}
static void ui2_draw(void){
  switch(screen){
    case SC_WORLDS: draw_worlds_screen(); break;
    case SC_NEWWORLD: draw_newworld(); break;
    case SC_NAME: draw_nameedit(); break;
    case SC_WSET: draw_wset(); break;
    case SC_ITEMPICK: draw_itempick(); break;
  }
}

/* ---- electricity flow through a pole ---- */
static PoleLink pf_link[24]; static int pf_n; static float pf_in, pf_out, pf_t; static int pf_for=-1;
static void draw_pole(const Building *b,int bi){
  int i,j,nl=0,nr=0,ly=112,ry=112; PoleLink L[24],R[24]; float tot,maxf=0.1f,th;
  panel(60,30,360,212);
  rect(70,40,40,40,RGB(14,12,24)); draw_icon(b->type,72,42,36,clock_s);
  text(120,42,C_ACC,MACHINES[b->type].name);
  text_wrap(120,54,290,C_DIM,"Power flows both ways. Left: wires that send power in. Right: wires that take it.");
  if(pf_for!=bi || pf_t<=0){ pf_n=pole_flow(bi,pf_link,24,&pf_in,&pf_out); pf_for=bi; pf_t=0.25f; }
  pf_t-=1/30.0f;
  for(i=0;i<pf_n;i++){ if(pf_link[i].kmf>0.005f) L[nl++]=pf_link[i]; else if(pf_link[i].kmf<-0.005f) R[nr++]=pf_link[i]; }
  for(i=0;i<nl;i++) for(j=i+1;j<nl;j++) if(L[j].kmf>L[i].kmf){ PoleLink t=L[i]; L[i]=L[j]; L[j]=t; }
  for(i=0;i<nr;i++) for(j=i+1;j<nr;j++) if(R[j].kmf<R[i].kmf){ PoleLink t=R[i]; R[i]=R[j]; R[j]=t; }
  for(i=0;i<nl;i++) if(L[i].kmf>maxf) maxf=L[i].kmf;
  for(i=0;i<nr;i++) if(-R[i].kmf>maxf) maxf=-R[i].kmf;
  tot=pf_in>pf_out?pf_in:pf_out; if(tot<0.1f) tot=0.1f;
  /* centre: the pole with its totals */
  disc(240,158,16,RGB(90,84,120),RGB(40,36,64),14);
  disc(240,158,6,RGB(255,240,190),MACHINES[b->type].color,10);
  textf(168,92,C_GOOD,"IN  %s kMF/s",num(pf_in));
  textf(262,92,RGB(255,222,110),"OUT %s kMF/s",num(pf_out));
  text_c(240,230,pf_in>=pf_out-0.01f?C_DIM:C_BAD,pf_in+0.01f>=pf_out?"supply covers the draw":"the draw is more than comes in here");
  for(i=0;i<nl && i<5;i++){
    float y=ly+i*24.0f, len=8+68*L[i].kmf/maxf; char kb[32];
    snprintf(kb,sizeof(kb),"+%s kMF/s",num(L[i].kmf));
    draw_icon(L[i].type,68,y-4,18,clock_s);
    text(90,y-3,C_TEXT,MACHINES[L[i].type].name);
    text(90,y+8,C_GOOD,kb);
    { float bx=90+text_w(kb)+6; if(bx+len>222) len=222-bx; if(len<6) len=6;
      rect(bx,y+9,len,4,RGBA(126,240,180,210)); tri(bx+len,y+7,C_GOOD,bx+len+7,y+11,C_GOOD,bx+len,y+15,C_GOOD); }
  }
  for(i=0;i<nr && i<5;i++){
    float y=ry+i*24.0f, len=8+60*(-R[i].kmf)/maxf; char kb[32]; float bx;
    snprintf(kb,sizeof(kb),"-%s kMF/s",num(-R[i].kmf));
    draw_icon(R[i].type,394,y-4,18,clock_s);
    text_r(388,y-3,C_TEXT,MACHINES[R[i].type].name);
    text_r(388,y+8,RGB(255,222,110),kb);
    bx=388-text_w(kb)-14; if(bx-len<258) len=bx-258; if(len<6) len=6;
    rect(bx-len,y+9,len,4,RGBA(255,222,110,210)); tri(bx,y+7,RGB(255,222,110),bx+7,y+11,RGB(255,222,110),bx,y+15,RGB(255,222,110));
  }
  if(nl>5) textf(90,ly+5*24.0f-3,C_DIM,"+%d more",nl-5);
  if(nr>5) text_r(388,ry+5*24.0f-3,C_DIM,"more on this side");
  if(!pf_n) text_c(240,130,C_BAD,"No wires on this pole yet. Use the Wire Tool.");
  hintbar("O close");
}
