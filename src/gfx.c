#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include "gfx.h"
#include "font.h"

/* One 128x128 atlas holds the font, a white texel and a soft light sprite, so
   nearly the whole frame goes to the GPU in a handful of draw calls. It is
   built at boot; there are no image files. */
static uint32_t atlas[ATLAS*ATLAS] __attribute__((aligned(16)));
#define BATCH 1536
static Vtx batch[BATCH];
static int nv, cur_add;
#define WU 125.0f
#define WV 125.0f
#define GLOW_X 0
#define GLOW_Y 64
#define GLOW_S 64

void gfx_init(void){
  int c,i,j;
  memset(atlas,0,sizeof(atlas));
  for(c=0;c<95;c++){
    int ox=(c%21)*6, oy=(c/21)*8;
    for(i=0;i<5;i++) for(j=0;j<8;j++) if((FONT5X7[c][i]>>j)&1) atlas[(oy+j)*ATLAS+ox+i]=0xffffffffu;
  }
  for(j=0;j<GLOW_S;j++) for(i=0;i<GLOW_S;i++){
    float dx=(i+0.5f-32)/32.0f, dy=(j+0.5f-32)/32.0f, d=sqrtf(dx*dx+dy*dy), a=d<1?(1-d):0;
    a=a*a;
    atlas[(GLOW_Y+j)*ATLAS+GLOW_X+i]=0x00ffffffu|((uint32_t)(a*255)<<24);
  }
  for(j=122;j<128;j++) for(i=122;i<128;i++) atlas[j*ATLAS+i]=0xffffffffu;
  plat_init(atlas);
}
static void flush(void){ if(nv){ plat_draw(batch,nv,cur_add); nv=0; } }
void gfx_flush(void){ flush(); }
int gfx_low, gfx_level, gfx_med;
void gfx_set_level(int l){ if(l<0||l>2) l=0; gfx_level=l; gfx_low=l==2; gfx_med=l==1; }
void gfx_begin(uint32_t clear){ nv=0; cur_add=0; plat_begin(clear); }
void gfx_end(void){ flush(); plat_end(); }
static void blend(int add){ if(add!=cur_add){ flush(); cur_add=add; } }
static inline void vtx(float x,float y,float u,float v,uint32_t c){
  Vtx *p=&batch[nv++]; p->x=x; p->y=y; p->z=0; p->u=u; p->v=v; p->color=c;
}
void tri(float x0,float y0,uint32_t c0,float x1,float y1,uint32_t c1,float x2,float y2,uint32_t c2){
  if((x0<0&&x1<0&&x2<0)||(y0<0&&y1<0&&y2<0)||(x0>SCR_W&&x1>SCR_W&&x2>SCR_W)||(y0>SCR_H&&y1>SCR_H&&y2>SCR_H)) return;
  blend(0);
  if(nv+3>BATCH) flush();
  vtx(x0,y0,WU,WV,c0); vtx(x1,y1,WU,WV,c1); vtx(x2,y2,WU,WV,c2);
}
void quad4(float x0,float y0,uint32_t c0,float x1,float y1,uint32_t c1,float x2,float y2,uint32_t c2,float x3,float y3,uint32_t c3){
  tri(x0,y0,c0,x1,y1,c1,x2,y2,c2);
  tri(x0,y0,c0,x2,y2,c2,x3,y3,c3);
}
static void quad_clip(float x,float y,float w,float h,uint32_t tl,uint32_t tr,uint32_t br,uint32_t bl){
  if(w<=0||h<=0||x>=SCR_W||y>=SCR_H||x+w<=0||y+h<=0) return;
  quad4(x,y,tl,x+w,y,tr,x+w,y+h,br,x,y+h,bl);
}
void rect(float x,float y,float w,float h,uint32_t c){ quad_clip(x,y,w,h,c,c,c,c); }
void vgrad(float x,float y,float w,float h,uint32_t t,uint32_t b){ quad_clip(x,y,w,h,t,t,b,b); }
void hgrad(float x,float y,float w,float h,uint32_t l,uint32_t r){ quad_clip(x,y,w,h,l,r,r,l); }
void frame(float x,float y,float w,float h,uint32_t c){
  rect(x,y,w,1,c); rect(x,y+h-1,w,1,c); rect(x,y+1,1,h-2,c); rect(x+w-1,y+1,1,h-2,c);
}
void line(float x0,float y0,float x1,float y1,float th,uint32_t c){
  float dx=x1-x0, dy=y1-y0, l=sqrtf(dx*dx+dy*dy), nx, ny;
  if(l<0.01f) return;
  nx=-dy/l*th*0.5f; ny=dx/l*th*0.5f;
  quad4(x0+nx,y0+ny,c,x1+nx,y1+ny,c,x1-nx,y1-ny,c,x0-nx,y0-ny,c);
}
void disc(float cx,float cy,float r,uint32_t in,uint32_t out,int seg){
  int i; float a=6.2831853f/seg, cs=cosf(a), sn=sinf(a), x=r, y=0;
  if(cx+r<0||cy+r<0||cx-r>SCR_W||cy-r>SCR_H) return;
  for(i=0;i<seg;i++){
    float X=x*cs-y*sn, Y=x*sn+y*cs;
    tri(cx,cy,in,cx+x,cy+y,out,cx+X,cy+Y,out);
    x=X; y=Y;
  }
}
void ring(float cx,float cy,float r,float th,uint32_t c,int seg){
  int i; float a=6.2831853f/seg, cs=cosf(a), sn=sinf(a), x=1, y=0, r0=r-th;
  if(cx+r<0||cy+r<0||cx-r>SCR_W||cy-r>SCR_H) return;
  for(i=0;i<seg;i++){
    float X=x*cs-y*sn, Y=x*sn+y*cs;
    quad4(cx+x*r,cy+y*r,c,cx+X*r,cy+Y*r,c,cx+X*r0,cy+Y*r0,c,cx+x*r0,cy+y*r0,c);
    x=X; y=Y;
  }
}
void glow(float cx,float cy,float r,uint32_t c){
  float u0=GLOW_X+0.5f,v0=GLOW_Y+0.5f,u1=GLOW_X+GLOW_S-0.5f,v1=GLOW_Y+GLOW_S-0.5f;
  if(gfx_low||gfx_med||cx+r<0||cy+r<0||cx-r>SCR_W||cy-r>SCR_H) return;
  blend(1);
  if(nv+6>BATCH) flush();
  vtx(cx-r,cy-r,u0,v0,c); vtx(cx+r,cy-r,u1,v0,c); vtx(cx+r,cy+r,u1,v1,c);
  vtx(cx-r,cy-r,u0,v0,c); vtx(cx+r,cy+r,u1,v1,c); vtx(cx-r,cy+r,u0,v1,c);
}
void shadow(float cx,float cy,float rx,float ry,int a){
  float u0=GLOW_X+0.5f,v0=GLOW_Y+0.5f,u1=GLOW_X+GLOW_S-0.5f,v1=GLOW_Y+GLOW_S-0.5f;
  uint32_t c=RGBA(0,0,0,a);
  if(gfx_low||cx+rx<0||cy+ry<0||cx-rx>SCR_W||cy-ry>SCR_H) return;
  blend(0);
  if(nv+6>BATCH) flush();
  vtx(cx-rx,cy-ry,u0,v0,c); vtx(cx+rx,cy-ry,u1,v0,c); vtx(cx+rx,cy+ry,u1,v1,c);
  vtx(cx-rx,cy-ry,u0,v0,c); vtx(cx+rx,cy+ry,u1,v1,c); vtx(cx-rx,cy+ry,u0,v1,c);
}
static int clamp8(int v){ return v<0?0:(v>255?255:v); }
uint32_t shade(uint32_t c,float f){
  return RGBA(clamp8((int)((c&255)*f)),clamp8((int)(((c>>8)&255)*f)),clamp8((int)(((c>>16)&255)*f)),c>>24);
}
uint32_t mix(uint32_t a,uint32_t b,float t){
  int i; uint32_t o=0;
  for(i=0;i<32;i+=8){ int x=(a>>i)&255, y=(b>>i)&255; o|=(uint32_t)clamp8((int)(x+(y-x)*t))<<i; }
  return o;
}
uint32_t alpha(uint32_t c,int a){ return (c&0x00ffffffu)|((uint32_t)clamp8(a)<<24); }


/* On the desktop build every on-screen button name becomes the key or mouse
   action that does the same job. Whole words only; longest patterns first. */
extern int plat_pc;
static const char *PCMAP[][2]={
  {"L+UP/DN","WHEEL"},{"L + UP/DOWN","WHEEL"},{"L/R","Q/R"},{"D-pad","WASD"},
  {"TRIANGLE","B"},{"TRI","B"},{"SQUARE","DEL"},{"SELECT","TAB"},{"START","M"},{"CIRCLE","ESC"},
  {"X","CLICK"},{"O","ESC"},{"L","Q"},{0,0}};
static int wordch(int c){ return (c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'; }
const char *pc_text(const char *s){
  static char buf[8][320]; static int k; char *o; int n=0, prev=0;
  if(!plat_pc) return s;
  o=buf[k=(k+1)&7];
  while(*s && n<300){
    int i, hit=0;
    if(!wordch(prev)){
      for(i=0;PCMAP[i][0];i++){
        int l=(int)strlen(PCMAP[i][0]);
        if(!strncmp(s,PCMAP[i][0],l) && !wordch((unsigned char)s[l]) && !(PCMAP[i][0][0]=='L'&&l==1&&s[1]=='/')){
          int r=(int)strlen(PCMAP[i][1]);
          memcpy(o+n,PCMAP[i][1],r); n+=r; s+=l; prev=PCMAP[i][1][r-1]; hit=1; break;
        }
      }
    }
    if(!hit){ prev=(unsigned char)*s; o[n++]=*s++; }
  }
  o[n]=0; return o;
}

static void glyph(float x,float y,uint32_t c,int ch,int s){
  int ox,oy; float w=6.0f*s, h=8.0f*s;
  if(ch<=32||ch>126) return;
  if(x+w<0||y+h<0||x>SCR_W||y>SCR_H) return;
  ch-=32; ox=(ch%21)*6; oy=(ch/21)*8;
  blend(0);
  if(nv+6>BATCH) flush();
  vtx(x,y,ox,oy,c); vtx(x+w,y,ox+6,oy,c); vtx(x+w,y+h,ox+6,oy+8,c);
  vtx(x,y,ox,oy,c); vtx(x+w,y+h,ox+6,oy+8,c); vtx(x,y+h,ox,oy+8,c);
}
int text(float x,float y,uint32_t c,const char *s){
  int n=0;
  s=pc_text(s);
  for(;*s;s++,n++){
    if(!gfx_low) glyph(x+n*6+1,y+1,RGBA(0,0,0,(c>>24)*3/4),(unsigned char)*s,1);
    glyph(x+n*6,y,c,(unsigned char)*s,1);
  }
  return n*6;
}
int textf(float x,float y,uint32_t c,const char *fmt,...){
  char b[160]; va_list a; va_start(a,fmt); vsnprintf(b,sizeof(b),fmt,a); va_end(a);
  return text(x,y,c,b);
}
void text2(float x,float y,uint32_t c,int s,const char *str){
  int n=0;
  for(;*str;str++,n++){
    glyph(x+n*6*s+s,y+s,RGBA(0,0,0,200),(unsigned char)*str,s);
    glyph(x+n*6*s,y,c,(unsigned char)*str,s);
  }
}
int text_w(const char *s){ return (int)strlen(pc_text(s))*6; }
void text_r(float xr,float y,uint32_t c,const char *s){ text(xr-text_w(s),y,c,s); }
void text_c(float xc,float y,uint32_t c,const char *s){ text((int)(xc-text_w(s)/2),y,c,s); }
int text_wrap(float x,float y,int width,uint32_t c,const char *s){
  int per=width/6, lines=0;
  while(*s){
    char b[100]; int len=(int)strlen(s), cut;
    if(per>99) per=99;
    if(len<=per) cut=len;
    else { cut=per; while(cut>0&&s[cut]!=' ') cut--; if(!cut) cut=per; }
    memcpy(b,s,cut); b[cut]=0;
    text(x,y+lines*10,c,b); lines++;
    s+=cut; while(*s==' ') s++;
  }
  return lines;
}
