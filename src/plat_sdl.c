/* Desktop backend: an SDL2 window around the same game code.
   Drawing reuses the software rasteriser in plat_host.c (480x272), which is
   uploaded to a texture and scaled to the window with nearest-neighbour. */
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "plat.h"
#include "gfx.h"
#include "app.h"

extern unsigned char host_fb[SCR_H][SCR_W][3];
extern void host_shot(const char *path);

static unsigned char keydown[512];
static unsigned latch_btn, latch_key;     /* taps shorter than one frame */
static int mouse_in, mbtn, mlatch, wheel;
static float mouse_x, mouse_y;
static SDL_Window *win;
static int fullscreen;

#ifdef CINDER_TEST
void (*sdl_frame_hook)(int frame);
#endif

static void to_screen(int wx,int wy){
  int ww=1,wh=1; float sc,ox,oy;
  SDL_GetWindowSize(win,&ww,&wh);
  sc=fminf((float)ww/SCR_W,(float)wh/SCR_H); if(sc<=0) sc=1;
  ox=(ww-SCR_W*sc)*0.5f; oy=(wh-SCR_H*sc)*0.5f;
  mouse_x=(wx-ox)/sc; mouse_y=(wy-oy)/sc;
  mouse_in = mouse_x>=0 && mouse_y>=0 && mouse_x<SCR_W && mouse_y<SCR_H;
}
static void toggle_fullscreen(void){
  fullscreen=!fullscreen;
  SDL_SetWindowFullscreen(win,fullscreen?SDL_WINDOW_FULLSCREEN_DESKTOP:0);
}

/* what each physical key does (scancodes, so WASD works on any layout) */
static void key_bits(int sc,unsigned *btn,unsigned *key){
  *btn=0; *key=0;
  switch(sc){
    case SDL_SCANCODE_W: case SDL_SCANCODE_UP: *btn=BTN_UP; break;
    case SDL_SCANCODE_S: case SDL_SCANCODE_DOWN: *btn=BTN_DOWN; break;
    case SDL_SCANCODE_A: case SDL_SCANCODE_LEFT: *btn=BTN_LEFT; break;
    case SDL_SCANCODE_D: case SDL_SCANCODE_RIGHT: *btn=BTN_RIGHT; break;
    case SDL_SCANCODE_RETURN: case SDL_SCANCODE_SPACE: *btn=BTN_CROSS; break;
    case SDL_SCANCODE_E: case SDL_SCANCODE_BACKSPACE: *btn=BTN_CIRCLE; break;
    case SDL_SCANCODE_DELETE: case SDL_SCANCODE_X: *btn=BTN_SQUARE; break;
    case SDL_SCANCODE_B: *btn=BTN_TRIANGLE; break;
    case SDL_SCANCODE_Q: *btn=BTN_L; break;
    case SDL_SCANCODE_R: *btn=BTN_R; break;
    case SDL_SCANCODE_M: *btn=BTN_START; break;
    case SDL_SCANCODE_TAB: *btn=BTN_SELECT; break;
    case SDL_SCANCODE_ESCAPE: *key=KEY_ESC; break;
    case SDL_SCANCODE_C: *key=KEY_C; break;
    case SDL_SCANCODE_V: *key=KEY_V; break;
    case SDL_SCANCODE_EQUALS: case SDL_SCANCODE_KP_PLUS: *key=KEY_PLUS; break;
    case SDL_SCANCODE_MINUS: case SDL_SCANCODE_KP_MINUS: *key=KEY_MINUS; break;
    case SDL_SCANCODE_LSHIFT: case SDL_SCANCODE_RSHIFT: *key=KEY_SHIFT; break;
    default: break;
  }
}
static int alt_held(void){ return keydown[SDL_SCANCODE_LALT]||keydown[SDL_SCANCODE_RALT]; }

static void handle(const SDL_Event *e,int *quit){
  switch(e->type){
    case SDL_QUIT: *quit=1; break;
    case SDL_WINDOWEVENT:
      if(e->window.event==SDL_WINDOWEVENT_LEAVE) mouse_in=0;
      break;
    case SDL_KEYDOWN: case SDL_KEYUP: {
      int sc=e->key.keysym.scancode, down=e->type==SDL_KEYDOWN; unsigned b,k;
      if(sc<0||sc>=512) break;
      if(down && !e->key.repeat){
        if(sc==SDL_SCANCODE_F11 || (sc==SDL_SCANCODE_RETURN && alt_held())){ toggle_fullscreen(); break; }
      }
      if(down && alt_held() && sc==SDL_SCANCODE_RETURN) break;
      keydown[sc]=(unsigned char)down;
      if(down){ key_bits(sc,&b,&k); latch_btn|=b; latch_key|=k; }
    } break;
    case SDL_MOUSEMOTION: to_screen(e->motion.x,e->motion.y); break;
    case SDL_MOUSEBUTTONDOWN: case SDL_MOUSEBUTTONUP: {
      int bit= e->button.button==SDL_BUTTON_LEFT?1 : e->button.button==SDL_BUTTON_RIGHT?2 : e->button.button==SDL_BUTTON_MIDDLE?4 : 0;
      to_screen(e->button.x,e->button.y);
      if(e->type==SDL_MOUSEBUTTONDOWN){ mbtn|=bit; mlatch|=bit; } else mbtn&=~bit;
    } break;
    case SDL_MOUSEWHEEL: wheel+=e->wheel.y*(e->wheel.direction?-1:1); break;
    default: break;
  }
}
static void build_pad(Pad *p){
  int sc; unsigned b,k;
  memset(p,0,sizeof(*p));
  p->buttons=latch_btn; p->keys=latch_key;
  for(sc=0;sc<512;sc++) if(keydown[sc]){ key_bits(sc,&b,&k); p->buttons|=b; p->keys|=k; }
  p->mx=mouse_x; p->my=mouse_y; p->mouse_in=mouse_in;
  p->mbtn=mbtn|mlatch; p->wheel=wheel;
  latch_btn=latch_key=0; mlatch=0; wheel=0;
}

int main(int argc,char **argv){
  SDL_Renderer *ren; SDL_Texture *tex;
  char path[1024]="cinderworks.sav"; char *pref;
  int quit=0, frames=-1, f=0, i; const char *shot=0;
  Uint64 last, freq; float acc=0;
  for(i=1;i<argc;i++){
    if(!strcmp(argv[i],"--frames")&&i+1<argc) frames=atoi(argv[++i]);
    else if(!strcmp(argv[i],"--shot")&&i+1<argc) shot=argv[++i];
    else if(!strcmp(argv[i],"--save")&&i+1<argc) snprintf(path,sizeof(path),"%s",argv[++i]);
  }
  if(SDL_Init(SDL_INIT_VIDEO)!=0){ fprintf(stderr,"SDL_Init: %s\n",SDL_GetError()); return 1; }
  SDL_SetHint("SDL_RENDER_SCALE_QUALITY","nearest");
  win=SDL_CreateWindow("Cinderworks",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,SCR_W*3,SCR_H*3,SDL_WINDOW_SHOWN|SDL_WINDOW_RESIZABLE);
  if(!win){ fprintf(stderr,"window: %s\n",SDL_GetError()); return 1; }
  ren=SDL_CreateRenderer(win,-1,SDL_RENDERER_ACCELERATED|SDL_RENDERER_PRESENTVSYNC);
  if(!ren) ren=SDL_CreateRenderer(win,-1,SDL_RENDERER_SOFTWARE);
  if(!ren){ fprintf(stderr,"renderer: %s\n",SDL_GetError()); return 1; }
  SDL_RenderSetLogicalSize(ren,SCR_W,SCR_H);
  tex=SDL_CreateTexture(ren,SDL_PIXELFORMAT_RGB24,SDL_TEXTUREACCESS_STREAMING,SCR_W,SCR_H);
  if(!tex){ fprintf(stderr,"texture: %s\n",SDL_GetError()); return 1; }
  if(strcmp(path,"cinderworks.sav")==0 && !getenv("CINDER_PORTABLE")){
    pref=SDL_GetPrefPath("Cinderworks","Cinderworks");
    if(pref){ snprintf(path,sizeof(path),"%scinderworks.sav",pref); SDL_free(pref); }
  }
  plat_pc=1;
  gfx_init();
  app_init(path);
  freq=SDL_GetPerformanceFrequency(); last=SDL_GetPerformanceCounter();
  while(!quit && !app_wants_quit() && (frames<0||f<frames)){
    SDL_Event e; Pad p; float dt; Uint64 now;
    while(SDL_PollEvent(&e)) handle(&e,&quit);
#ifdef CINDER_TEST
    if(sdl_frame_hook){ sdl_frame_hook(f); while(SDL_PollEvent(&e)) handle(&e,&quit); }
#endif
    build_pad(&p);
    now=SDL_GetPerformanceCounter();
    dt=(float)((double)(now-last)/(double)freq); last=now;
#ifdef CINDER_TEST
    if(frames>=0) dt=1.0f/60.0f;           /* deterministic when scripted */
#endif
    if(dt>0.1f) dt=0.1f;
    acc+=dt;
    app_input(&p,dt);
    { int steps=0; while(acc>=1.0f/30.0f && steps<3){ app_tick(); acc-=1.0f/30.0f; steps++; } if(steps==3) acc=0; }
    app_draw(dt);
    SDL_UpdateTexture(tex,NULL,host_fb,SCR_W*3);
    SDL_RenderClear(ren);
    SDL_RenderCopy(ren,tex,NULL,NULL);
    SDL_RenderPresent(ren);
    f++;
  }
  if(shot) host_shot(shot);
  app_shutdown();
  SDL_DestroyTexture(tex); SDL_DestroyRenderer(ren); SDL_DestroyWindow(win); SDL_Quit();
  return 0;
}
