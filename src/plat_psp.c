#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <pspctrl.h>
#include <psppower.h>
#include <string.h>
#include "plat.h"
#include "gfx.h"
#include "app.h"

PSP_MODULE_INFO("Cinderworks", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(-1024);

#define BUF_W 512
#define DLIST_WORDS 524288 /* 2 MB */
static unsigned int __attribute__((aligned(16))) dlist[DLIST_WORDS];
static const uint32_t *atlas_ptr;
static volatile int running = 1;
static volatile int save_req = 0;

static int exit_cb(int a, int b, void *c){ (void)a;(void)b;(void)c; running=0; return 0; }
/* the power switch, sleep and shutdown: ask the game thread to write the save
   first (the console may be gone a moment later), then let the system go on */
static int power_cb(int unknown, int flags, void *common){
  (void)unknown;(void)common;
  if(flags & (PSP_POWER_CB_POWER_SWITCH|PSP_POWER_CB_SUSPENDING|PSP_POWER_CB_STANDBY)){
    int i; save_req=1;
    for(i=0;i<90 && save_req;i++) sceKernelDelayThread(16000);
  }
  return 0;
}
static int cb_thread(SceSize s, void *p){
  (void)s;(void)p;
  sceKernelRegisterExitCallback(sceKernelCreateCallback("exit",exit_cb,NULL));
  scePowerRegisterCallback(0,sceKernelCreateCallback("power",power_cb,NULL));
  sceKernelSleepThreadCB();
  return 0;
}

void plat_init(const uint32_t *atlas){
  void *fb0=(void*)0, *fb1=(void*)(BUF_W*SCR_H*2);
  atlas_ptr=atlas;
  sceKernelDcacheWritebackAll();
  sceGuInit();
  sceGuStart(GU_DIRECT,dlist);
  sceGuDrawBuffer(GU_PSM_5650,fb0,BUF_W);
  sceGuDispBuffer(SCR_W,SCR_H,fb1,BUF_W);
  sceGuOffset(2048-(SCR_W/2),2048-(SCR_H/2));
  sceGuViewport(2048,2048,SCR_W,SCR_H);
  sceGuScissor(0,0,SCR_W,SCR_H);
  sceGuEnable(GU_SCISSOR_TEST);
  sceGuDisable(GU_DEPTH_TEST);
  sceGuDisable(GU_CULL_FACE);
  sceGuEnable(GU_DITHER);
  { static const ScePspIMatrix4 d={{-4,0,-3,1},{2,-2,3,-1},{-3,1,-4,0},{3,-1,2,-2}}; sceGuSetDither(&d); }
  sceGuShadeModel(GU_SMOOTH);
  sceGuFinish(); sceGuSync(0,0);
  sceDisplayWaitVblankStart();
  sceGuDisplay(GU_TRUE);
}
void plat_begin(uint32_t clear){
  sceGuStart(GU_DIRECT,dlist);
  sceGuClearColor(clear);
  sceGuClear(GU_COLOR_BUFFER_BIT);
  sceGuEnable(GU_TEXTURE_2D);
  sceGuEnable(GU_BLEND);
  sceGuTexMode(GU_PSM_8888,0,0,GU_FALSE);
  sceGuTexImage(0,ATLAS,ATLAS,ATLAS,atlas_ptr);
  sceGuTexFunc(GU_TFX_MODULATE,GU_TCC_RGBA);
  sceGuTexFilter(GU_NEAREST,GU_NEAREST);
  sceGuTexWrap(GU_CLAMP,GU_CLAMP);
}
void plat_draw(const Vtx *v,int n,int additive){
  Vtx *m;
  /* never run off the end of the display list: drop detail instead */
  if(sceGuCheckList()+(int)(n*sizeof(Vtx))+4096 > (int)sizeof(dlist)) return;
  m=(Vtx*)sceGuGetMemory(n*sizeof(Vtx));
  memcpy(m,v,n*sizeof(Vtx));
  if(additive){
    sceGuBlendFunc(GU_ADD,GU_SRC_ALPHA,GU_FIX,0,0xffffffff);
    sceGuTexFilter(GU_LINEAR,GU_LINEAR);
  } else {
    sceGuBlendFunc(GU_ADD,GU_SRC_ALPHA,GU_ONE_MINUS_SRC_ALPHA,0,0);
    sceGuTexFilter(GU_NEAREST,GU_NEAREST);
  }
  sceGuDrawArray(GU_TRIANGLES,GU_TEXTURE_32BITF|GU_COLOR_8888|GU_VERTEX_32BITF|GU_TRANSFORM_2D,n,0,m);
}
void plat_end(void){
  sceGuFinish();
  sceGuSync(0,0);
}

int main(void){
  SceCtrlData c;
  unsigned long long last, now;
  float acc=0;
  int th=sceKernelCreateThread("cb",cb_thread,0x11,0xFA0,0,0);
  if(th>=0) sceKernelStartThread(th,0,0);
  sceCtrlSetSamplingCycle(0);
  sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
  gfx_init();
  app_init("cinderworks.sav");
  last=sceKernelGetSystemTimeWide();
  while(running && !app_wants_quit()){
    Pad p={0}; unsigned int b; float dt;
    if(save_req){ app_save_now(); save_req=0; }
    sceCtrlReadBufferPositive(&c,1);
    b=c.Buttons; p.buttons=0;
#define MAP(s,d) if(b&(s)) p.buttons|=(d)
    MAP(PSP_CTRL_UP,BTN_UP); MAP(PSP_CTRL_DOWN,BTN_DOWN); MAP(PSP_CTRL_LEFT,BTN_LEFT); MAP(PSP_CTRL_RIGHT,BTN_RIGHT);
    MAP(PSP_CTRL_CROSS,BTN_CROSS); MAP(PSP_CTRL_CIRCLE,BTN_CIRCLE); MAP(PSP_CTRL_SQUARE,BTN_SQUARE); MAP(PSP_CTRL_TRIANGLE,BTN_TRIANGLE);
    MAP(PSP_CTRL_LTRIGGER,BTN_L); MAP(PSP_CTRL_RTRIGGER,BTN_R); MAP(PSP_CTRL_START,BTN_START); MAP(PSP_CTRL_SELECT,BTN_SELECT);
    p.ax=(c.Lx-128)/127.0f; p.ay=(c.Ly-128)/127.0f;
    now=sceKernelGetSystemTimeWide();
    dt=(float)(unsigned int)(now-last)*0.000001f; last=now;
    if(dt>0.1f) dt=0.1f;
    acc+=dt;
    app_input(&p,dt);
    {
      int steps=0;
      while(acc>=1.0f/30.0f && steps<3){ app_tick(); acc-=1.0f/30.0f; steps++; }
      if(steps==3) acc=0;
    }
    app_draw(dt);
    sceDisplayWaitVblankStart();
    sceGuSwapBuffers();
    if(p.buttons) scePowerTick(0);
  }
  app_shutdown();
  sceGuTerm();
  sceKernelExitGame();
  return 0;
}
