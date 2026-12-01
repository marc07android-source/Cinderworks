/* PC backend for the tests: a small software rasteriser. */
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "plat.h"
unsigned char host_fb[SCR_H][SCR_W][3];
long host_tris, host_draws, host_max_tris;
static long frame_tris;
static const uint32_t *tex;
void plat_init(const uint32_t *a){ tex=a; }
void plat_begin(uint32_t c){
  int x,y; frame_tris=0;
  for(y=0;y<SCR_H;y++) for(x=0;x<SCR_W;x++){ host_fb[y][x][0]=c; host_fb[y][x][1]=c>>8; host_fb[y][x][2]=c>>16; }
}
static float edge(const Vtx *a,const Vtx *b,float x,float y){ return (b->x-a->x)*(y-a->y)-(b->y-a->y)*(x-a->x); }
void plat_draw(const Vtx *v,int n,int add){
  int t; host_draws++;
  for(t=0;t+2<n;t+=3){
    const Vtx *a=&v[t],*b=&v[t+1],*c=&v[t+2];
    float area=edge(a,b,c->x,c->y), inv;
    int x0,y0,x1,y1,x,y;
    frame_tris++; host_tris++;
    if(fabsf(area)<1e-5f) continue;
    if(area<0){ const Vtx *s=b; b=c; c=s; area=-area; }
    inv=1/area;
    x0=(int)floorf(fminf(a->x,fminf(b->x,c->x))); x1=(int)ceilf(fmaxf(a->x,fmaxf(b->x,c->x)));
    y0=(int)floorf(fminf(a->y,fminf(b->y,c->y))); y1=(int)ceilf(fmaxf(a->y,fmaxf(b->y,c->y)));
    if(x0<0)x0=0;
    if(y0<0)y0=0;
    if(x1>SCR_W)x1=SCR_W;
    if(y1>SCR_H)y1=SCR_H;
    for(y=y0;y<y1;y++) for(x=x0;x<x1;x++){
      float px=x+0.5f,py=y+0.5f;
      float w0=edge(b,c,px,py), w1=edge(c,a,px,py), w2=edge(a,b,px,py);
      /* top-left rule so shared edges are not blended twice */
      #define IN(w,p,q) ((w)>0 || ((w)==0 && (((q)->y<(p)->y) || ((q)->y==(p)->y && (q)->x>(p)->x))))
      if(!(IN(w0,b,c)&&IN(w1,c,a)&&IN(w2,a,b))) continue;
      w0*=inv; w1*=inv; w2*=inv;
      {
        float u=a->u*w0+b->u*w1+c->u*w2, vv=a->v*w0+b->v*w1+c->v*w2, col[4], al;
        int iu=(int)u, iv=(int)vv, k; uint32_t tx;
        if(iu<0)iu=0;
        if(iu>=ATLAS)iu=ATLAS-1;
        if(iv<0)iv=0;
        if(iv>=ATLAS)iv=ATLAS-1;
        tx=tex[iv*ATLAS+iu];
        for(k=0;k<4;k++){
          float cc=((a->color>>(k*8))&255)*w0+((b->color>>(k*8))&255)*w1+((c->color>>(k*8))&255)*w2;
          col[k]=cc*(((tx>>(k*8))&255)/255.0f);
        }
        al=col[3]/255.0f; if(al<=0) continue;
        for(k=0;k<3;k++){
          float d=host_fb[y][x][k], o= add? d+col[k]*al : d+(col[k]-d)*al;
          host_fb[y][x][k]= o>255?255:(o<0?0:(unsigned char)(o+0.5f));
        }
      }
    }
  }
}
void plat_end(void){ if(frame_tris>host_max_tris) host_max_tris=frame_tris; }
void host_shot(const char *path){
  FILE *f=fopen(path,"wb");
  fprintf(f,"P6\n%d %d\n255\n",SCR_W,SCR_H);
  fwrite(host_fb,1,sizeof(host_fb),f); fclose(f);
}
