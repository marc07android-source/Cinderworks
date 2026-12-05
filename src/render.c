#include <math.h>
#include <stdio.h>
#include "render.h"
#include "gfx.h"

/* zoom levels -4..3 (2 px per tile up to 24 px); 0..3 are the original four */
const int ZOOM_TILE[8]={2,3,4,6,8,12,16,24};
int zoom_tile(int z){ z+=4; if(z<0) z=0; if(z>7) z=7; return ZOOM_TILE[z]; }
#define PI 3.14159265f

float sx(const View *v,float tx){ return floorf((tx-v->cx)*v->tile+SCR_W*0.5f); }
float sy(const View *v,float ty){ return floorf((ty-v->cy)*v->tile+SCR_H*0.5f); }
static unsigned hash(int x,int y){ unsigned h=(unsigned)x*374761393u+(unsigned)y*668265263u; h=(h^(h>>13))*1274126177u; return h^(h>>16); }

/* -------------------------------------------------------------- items */
void draw_item(int item,float x,float y,float r){
  uint32_t c=ITEMS[item].color, hi=shade(c,1.45f), lo=shade(c,0.55f), dk=RGB(14,12,18);
  switch(ITEMS[item].shape){
    case SH_ORE:
      quad4(x-r,y,dk,x-r*0.2f,y-r-1,dk,x+r+1,y-r*0.2f,dk,x+r*0.2f,y+r+1,dk);
      quad4(x-r*0.8f,y,c,x-r*0.15f,y-r*0.85f,hi,x+r*0.85f,y-r*0.15f,c,x+r*0.15f,y+r*0.85f,lo); break;
    case SH_FLUID:
      glow(x,y,r*2.2f,alpha(c,90));
      disc(x,y,r*0.95f,hi,c,8); break;
    case SH_INGOT:
      quad4(x-r-1,y+r*0.7f,dk,x-r*0.6f,y-r*0.7f,dk,x+r*0.6f,y-r*0.7f,dk,x+r+1,y+r*0.7f,dk);
      quad4(x-r,y+r*0.5f,lo,x-r*0.5f,y-r*0.5f,hi,x+r*0.5f,y-r*0.5f,hi,x+r,y+r*0.5f,c); break;
    case SH_PLATE:
      rect(x-r-0.5f,y-r*0.75f-0.5f,r*2+1,r*1.5f+1,dk);
      vgrad(x-r,y-r*0.75f,r*2,r*1.5f,hi,c);
      rect(x-r,y+r*0.35f,r*2,r*0.4f,lo); break;
    case SH_COIL:
      disc(x,y,r+0.7f,dk,dk,8); disc(x,y,r,hi,c,8); disc(x,y,r*0.42f,dk,dk,6); break;
    case SH_DUST:
      tri(x-r-1,y+r*0.8f,dk,x,y-r,dk,x+r+1,y+r*0.8f,dk);
      tri(x-r,y+r*0.65f,lo,x,y-r*0.75f,hi,x+r,y+r*0.65f,c); break;
    case SH_ROD:
      line(x-r,y+r*0.7f,x+r,y-r*0.7f,r*0.9f+1,dk);
      line(x-r*0.85f,y+r*0.6f,x+r*0.85f,y-r*0.6f,r*0.65f,c);
      disc(x+r*0.7f,y-r*0.5f,r*0.35f,hi,hi,6); break;
    case SH_GEAR: {
      int i; for(i=0;i<6;i++){ float a=i*PI/3; line(x,y,x+cosf(a)*r*1.15f,y+sinf(a)*r*1.15f,r*0.55f,lo); }
      disc(x,y,r*0.8f,hi,c,8); disc(x,y,r*0.28f,dk,dk,6); } break;
    case SH_BOX:
      rect(x-r-0.5f,y-r-0.5f,r*2+1,r*2+1,dk); vgrad(x-r,y-r,r*2,r*2,hi,c);
      rect(x-0.5f,y-r,1,r*2,lo); break;
    default:
      line(x-r,y,x+r,y,r*1.3f+1,dk); line(x-r*0.85f,y,x+r*0.85f,y,r*1.1f,c);
      disc(x+r*0.7f,y,r*0.55f,hi,lo,6); break;
  }
}

/* -------------------------------------------------------------- machines */
static int has_output(int type){
  return type!=B_RUIN && (machine_has_recipes(type) || type==B_BIG_COAL || type==B_SCRUBBER);
}
static void gear(float x,float y,float r,float a,uint32_t c){
  int i; for(i=0;i<8;i++){ float q=a+i*PI/4; line(x+cosf(q)*r*0.6f,y+sinf(q)*r*0.6f,x+cosf(q)*r*1.2f,y+sinf(q)*r*1.2f,r*0.36f,c); }
  disc(x,y,r*0.85f,shade(c,1.3f),shade(c,0.8f),12);
  disc(x,y,r*0.3f,RGB(20,18,26),RGB(30,26,36),8);
}
static void turbine(float x,float y,float r,float a,uint32_t c){
  int i; for(i=0;i<3;i++){
    float q=a+i*PI*2/3, cs=cosf(q), sn=sinf(q);
    tri(x-sn*r*0.17f,y+cs*r*0.17f,shade(c,0.75f),x+cs*r,y+sn*r,shade(c,1.3f),x+sn*r*0.17f,y-cs*r*0.17f,c);
  }
  disc(x,y,r*0.2f,RGB(240,244,255),shade(c,0.7f),8);
}
static void hole(float x,float y,float r){ disc(x,y,r,RGB(14,12,20),RGB(34,30,44),16); }
static void furnace_mouth(float x,float y,float w,float h,float t,int on){
  rect(x-1,y-1,w+2,h+2,RGB(20,14,18));
  if(on){
    float f=0.85f+0.15f*sinf(t*13)+0.07f*sinf(t*31);
    vgrad(x,y,w,h,shade(RGB(255,120,34),f),shade(RGB(255,214,110),f));
    glow(x+w/2,y+h/2,w*1.5f,RGBA(255,110,30,(int)(110*f)));
  } else vgrad(x,y,w,h,RGB(52,30,30),RGB(80,40,32));
}

/* a round tank of liquid seen from above, with a rising bubble */
static void vat(float x,float y,float rr,uint32_t lc,int on,float anim,int bubbles){
  hole(x,y,rr+1); disc(x,y,rr*0.85f,shade(lc,on?1.2f:0.45f),shade(lc,on?0.65f:0.28f),14);
  if(on&&bubbles){ float k=fmodf(anim*0.9f+x*0.07f,1.0f); disc(x+sinf(k*9+x)*rr*0.4f,y+rr*0.5f-k*rr,rr*0.16f,RGBA(255,255,255,170),RGBA(255,255,255,40),6); }
  if(on) glow(x,y,rr*1.8f,alpha(lc,50));
}

void draw_machine(const Building *b,int type,int rot,float x,float y,float ts,float t,float anim,int on){
  const MachineDef *m=&MACHINES[type];
  int tw,th; float w,h,cx,cy,r,p;
  uint32_t c=m->color, top, bot;
  int lod=ts<11||gfx_low;
  footprint(type,rot,&tw,&th);
  w=tw*ts; h=th*ts; cx=x+w/2; cy=y+h/2; r=(w<h?w:h)*0.30f; p=ts>12?2:1;
  if(ts<7){   /* far away: a flat block and a status dot */
    if(type==B_POLE){ rect(cx-1,cy-1,2,2,c); return; }
    rect(x,y,w,h,shade(c,0.45f)); if(ts>=4) rect(x+1,y+1,w-2,h-2,c);
    if(on) rect(cx-1,cy-1,2,2,RGB(120,246,206));
    return;
  }

  if(type==B_POLE){
    shadow(cx+2,cy+ts*0.3f,ts*0.7f,ts*0.35f,150);
    disc(cx,cy,ts*0.38f,shade(c,0.7f),shade(c,0.4f),8);
    line(cx-ts*0.34f,cy,cx+ts*0.34f,cy,2,c); line(cx,cy-ts*0.34f,cx,cy+ts*0.34f,2,c);
    disc(cx,cy,ts*0.14f,RGB(255,240,190),c,6);
    glow(cx,cy,ts*0.8f,RGBA(120,190,255,50));
    return;
  }
  shadow(cx+ts*0.25f,cy+ts*0.3f,w*0.78f,h*0.78f,150);
  /* chamfered steel body lit from the top left */
  rect(x+1,y+p,w-2,h-p*2,RGB(10,9,14)); rect(x+p,y+1,w-p*2,h-2,RGB(10,9,14));
  top=shade(c,1.04f); bot=shade(c,0.50f);
  quad4(x+p,y+p,shade(c,1.15f),x+w-p,y+p,top,x+w-p,y+h-p,bot,x+p,y+h-p,shade(c,0.62f));
  rect(x+p,y+p,w-p*2,1,alpha(shade(c,1.9f),210));
  rect(x+p,y+p,1,h-p*2,alpha(shade(c,1.6f),150));
  if(!lod){
    vgrad(x+p+2,y+p+2,w-p*2-4,h-p*2-4,shade(c,0.66f),shade(c,0.46f));
    rect(x+3,y+3,1,1,RGB(220,220,230)); rect(x+w-4,y+3,1,1,RGB(200,200,214));
    rect(x+3,y+h-4,1,1,RGB(150,150,166)); rect(x+w-4,y+h-4,1,1,RGB(150,150,166));
  }

  if(gfx_low){
    /* Low graphics: a plain tinted block, a dot for what it makes, a status light */
    int it=0;
    rect(x+p+2,y+p+2,w-p*2-4,h-p*2-4,shade(c,0.55f));
    if(b && b->recipe>=0 && b->recipe<NRECIPES && RECIPES[b->recipe].machine==type) it=RECIPES[b->recipe].out[0].item;
    else if(b && b->out[0].n>0) it=b->out[0].item;
    if(it && ts>=11) rect(cx-ts*0.25f,cy-ts*0.25f,ts*0.5f,ts*0.5f,ITEMS[it].color);
    if(on) rect(x+w-5,y+3,2,2,RGB(120,246,206));
  }
  switch(gfx_low?-1:type){
    case B_COAL_DRILL: case B_COPPER_DRILL: case B_IRON_DRILL: case B_BAUXITE_DRILL: case B_SAND_QUARRY: case B_URANIUM_DRILL: case B_BORAX_MINE: {
      int item=type==B_COAL_DRILL?I_COAL:type==B_COPPER_DRILL?I_RAW_COPPER:type==B_IRON_DRILL?I_RAW_IRON:type==B_BAUXITE_DRILL?I_BAUXITE:
               type==B_URANIUM_DRILL?I_RAW_URANIUM:type==B_BORAX_MINE?I_BORAX:I_SAND;
      hole(cx,cy,r*1.2f);
      gear(cx,cy,r*0.78f,anim*5,shade(ITEMS[item].color,0.95f));
      if(!lod) draw_item(item,cx,cy,r*0.3f);
      if(on) glow(cx,cy,r*1.8f,alpha(ITEMS[item].color,36));
    } break;
    case B_WATER_PUMP: case B_OIL_PUMP: {
      uint32_t lc=ITEMS[type==B_WATER_PUMP?I_WATER:I_CRUDE].color;
      float k=on?sinf(anim*5):0;
      hole(cx,cy,r*1.15f); disc(cx,cy,r*(0.7f+0.15f*k),shade(lc,1.5f),lc,14);
      line(cx-r*1.3f,cy+k*r*0.5f,cx+r*1.3f,cy-k*r*0.5f,p+1,RGB(196,200,214));
    } break;
    case B_TREE_FARM: {
      int i; rect(x+4,y+4,w-8,h-8,RGB(52,40,30));
      for(i=0;i<4;i++){
        float tx=x+w*(i&1?0.70f:0.30f), ty=y+h*(i&2?0.70f:0.30f);
        float g=on?0.7f+0.3f*fmodf(anim/8+i*0.25f,1.0f):0.75f;
        disc(tx,ty,ts*0.62f*g,RGB(120,196,104),RGB(36,100,62),9);
        disc(tx-ts*0.12f,ty-ts*0.15f,ts*0.24f*g,RGBA(190,240,150,180),RGBA(120,190,100,0),7);
      }
    } break;
    case B_EFURNACE: case B_IND_FURNACE: case B_BLAST: case B_FOUNDRY: {
      furnace_mouth(x+w*0.24f,y+h*0.46f,w*0.52f,h*0.32f,t+x*0.1f,on);
      rect(x+w*0.18f,y+h*0.16f,w*0.18f,h*0.24f,shade(c,0.35f));
      rect(x+w*0.64f,y+h*0.16f,w*0.18f,h*0.24f,shade(c,0.35f));
      if(type==B_BLAST){ hole(cx,y+h*0.24f,ts*0.45f); if(on) disc(cx,y+h*0.24f,ts*0.28f,RGB(255,200,90),RGB(220,70,20),10); }
      if(type==B_IND_FURNACE && on) glow(cx,y+h*0.25f,ts,RGBA(120,170,255,150));
    } break;
    case B_MOLDER: case B_PLASTIC: case B_BOTTLER: {
      int i; for(i=0;i<3;i++){
        float k=on?fmodf(anim*0.8f+i/3.0f,1.0f):0.2f;
        uint32_t hot=type==B_MOLDER?mix(RGB(255,170,60),RGB(150,150,170),k):mix(RGB(250,250,255),RGB(170,176,196),k);
        rect(x+w*0.17f,y+h*(0.2f+i*0.23f),w*0.66f,h*0.14f,RGB(16,12,20));
        rect(x+w*0.2f,y+h*(0.2f+i*0.23f)+1,w*0.6f,h*0.14f-2,on?hot:RGB(56,48,66));
      }
      if(on) glow(cx,cy,r*2,RGBA(255,150,60,type==B_MOLDER?60:20));
    } break;
    case B_PRESS: {
      float k=on?fabsf(sinf(anim*PI*1.5f)):0.2f;
      rect(x+w*0.2f,y+h*0.68f,w*0.6f,h*0.14f,RGB(180,188,206));
      rect(x+w*0.42f,y+h*0.1f,w*0.16f,h*(0.2f+k*0.28f),RGB(120,128,150));
      vgrad(x+w*0.24f,y+h*(0.28f+k*0.28f),w*0.52f,h*0.14f,RGB(226,232,246),RGB(110,120,146));
      if(on&&k>0.93f) glow(cx,y+h*0.68f,r*1.5f,RGBA(255,220,150,150));
    } break;
    case B_SAWMILL: case B_SAW_FACTORY: {
      int i; rect(x+w*0.12f,cy-1,w*0.76f,2,RGB(20,16,20));
      disc(cx,cy,r*1.1f,RGB(222,228,240),RGB(120,130,150),16);
      for(i=0;i<10;i++){ float a=(on?anim*9:0)+i*PI/5; tri(cx+cosf(a)*r,cy+sinf(a)*r,RGB(220,226,238),cx+cosf(a+0.18f)*r*1.35f,cy+sinf(a+0.18f)*r*1.35f,RGB(240,244,255),cx+cosf(a+0.45f)*r,cy+sinf(a+0.45f)*r,RGB(160,170,190)); }
      disc(cx,cy,r*0.3f,c,shade(c,0.6f),8);
    } break;
    case B_ROLLER: {
      int i,j; for(i=0;i<2;i++){
        float yy=y+h*(0.24f+i*0.34f);
        vgrad(x+w*0.14f,yy,w*0.72f,h*0.22f,RGB(210,220,236),RGB(88,96,120));
        for(j=0;j<4;j++){ float k=fmodf((on?anim*(i?-1.4f:1.4f):0)+j*0.25f+8000,1.0f); rect(x+w*(0.16f+k*0.66f),yy,1,h*0.22f,RGB(60,66,88)); }
      }
    } break;
    case B_GRINDER: {
      gear(x+w*0.34f,cy,r*0.85f,anim*4,RGB(186,172,156));
      gear(x+w*0.68f,cy,r*0.85f,-anim*4+0.4f,RGB(160,148,138));
    } break;
    case B_CRAFT: case B_ADV_CRAFT: {
      float k=on?sinf(anim*4):0.3f, k2=on?cosf(anim*3):-0.2f;
      rect(cx-ts*0.55f,cy-ts*0.4f,ts*1.1f,ts*0.8f,RGB(18,20,30));
      line(x+w*0.16f,y+h*0.2f,cx+k*ts*0.4f,cy,p+1,RGB(240,196,76));
      line(x+w*0.84f,y+h*0.8f,cx+k2*ts*0.4f,cy,p+1,RGB(240,196,76));
      disc(x+w*0.16f,y+h*0.2f,ts*0.2f,RGB(255,220,120),RGB(150,110,40),8);
      disc(x+w*0.84f,y+h*0.8f,ts*0.2f,RGB(255,220,120),RGB(150,110,40),8);
      if(on&&k>0.8f) glow(cx+k*ts*0.4f,cy,ts,RGBA(120,200,255,220));
    } break;
    case B_DISTILLERY: case B_REACTOR: case B_BOILER: case B_SCRUBBER: case B_LIQ_BOILER: case B_DIESEL_REF: {
      uint32_t lc=type==B_DISTILLERY?RGB(226,206,90):type==B_BOILER?RGB(255,140,80):type==B_SCRUBBER?RGB(110,240,220):RGB(110,230,150);
      int i,n=type==B_DISTILLERY?3:2;
      for(i=0;i<n;i++){
        float tx=x+w*(i+0.5f)/n, rr=(w/n<h?w/n:h)*0.32f;
        hole(tx,cy,rr+1); disc(tx,cy,rr*0.85f,shade(lc,on?1.2f:0.4f),shade(lc,on?0.65f:0.25f),14);
        if(on&&!lod){ float k=fmodf(anim*0.9f+i*0.4f,1.0f); disc(tx+sinf(k*9+i)*rr*0.4f,cy+rr*0.5f-k*rr,rr*0.16f,RGBA(255,255,255,170),RGBA(255,255,255,40),6); }
        if(on) glow(tx,cy,rr*1.8f,alpha(lc,50));
      }
    } break;
    case B_CRANK: {
      float a=anim*7;
      hole(cx,cy,r*1.15f); ring(cx,cy,r,p,RGB(206,168,96),16);
      line(cx,cy,cx+cosf(a)*r*1.15f,cy+sinf(a)*r*1.15f,p+1,RGB(240,214,150));
      disc(cx+cosf(a)*r*1.15f,cy+sinf(a)*r*1.15f,ts*0.2f,RGB(255,250,230),RGB(170,110,60),8);
    } break;
    case B_SOLAR: {
      int i,j; float d=sun_level();
      for(j=0;j<3;j++) for(i=0;i<3;i++){
        float px=x+3+i*(w-6)/3, py=y+3+j*(h-6)/3;
        vgrad(px+0.5f,py+0.5f,(w-6)/3-1,(h-6)/3-1,mix(RGB(28,32,60),RGB(90,150,230),d),mix(RGB(18,20,40),RGB(34,66,140),d));
      }
      if(d>0) line(x+4,y+h*0.62f,x+w*0.62f,y+4,p,RGBA(255,255,255,(int)(45*d)));
    } break;
    case B_WIND1: case B_WIND2:
      hole(cx,cy,r*0.55f); turbine(cx,cy,(w<h?w:h)*0.52f,anim*3,RGB(212,224,240)); break;
    case B_COAL_PLANT: {
      furnace_mouth(x+w*0.14f,y+h*0.6f,w*0.42f,h*0.24f,t,on);
      hole(x+w*0.7f,y+h*0.3f,ts*0.55f); hole(x+w*0.34f,y+h*0.28f,ts*0.42f);
      turbine(x+w*0.74f,y+h*0.72f,ts*0.55f,anim*7,RGB(190,190,204));
    } break;
    case B_TURBINE:
      hole(x+w*0.35f,cy,r*1.1f); turbine(x+w*0.35f,cy,r*1.05f,anim*9,RGB(140,210,236));
      vgrad(x+w*0.65f,y+h*0.22f,w*0.22f,h*0.56f,RGB(190,206,222),RGB(72,92,116)); break;
    case B_GEOTHERMAL: {
      float k=0.8f+0.2f*sinf(t*2);
      hole(cx,cy,r*1.2f); disc(cx,cy,r*0.8f,shade(RGB(255,180,70),k),RGB(160,40,20),16); ring(cx,cy,r*1.2f,p,RGB(200,160,130),16);
      glow(cx,cy,r*2.4f,RGBA(255,110,40,(int)(80*k)));
    } break;
    case B_DIESEL_GEN: {
      int i; for(i=0;i<4;i++){
        float k=on?sinf(anim*12+i*PI/2):0;
        rect(x+w*(0.16f+i*0.18f),y+h*0.2f,w*0.13f,h*0.6f,RGB(26,20,18));
        rect(x+w*(0.17f+i*0.18f),y+h*(0.38f+k*0.14f),w*0.11f,h*0.2f,RGB(232,180,90));
      }
    } break;
    case B_DEPOT: case B_HUGE_DEPOT: {
      float tr=b?b->truck:0; int i;
      rect(x+4,y+4,w-8,h*0.52f,RGB(30,38,40));
      for(i=1;i<5;i++) rect(x+4+i*(w-8)/5,y+4,1,h*0.52f,RGB(48,60,60));
      if(b && b->cargo){
        int n=1+b->cargo*8/(type==B_DEPOT?150:600); if(n>8)n=8;
        for(i=0;i<n;i++) draw_item(I_PLANKS,x+8+(i%4)*(w-16)/4+ts*0.2f,y+8+(i/4)*h*0.2f+ts*0.15f,ts*0.22f);
      }
      /* the truck drives in, loads and leaves */
      {
        float off = tr<0.75f ? 0 : (tr-0.75f)*4*(w*0.45f);
        float tx=x+w*0.12f+off, ty=y+h*0.64f, bw=w*0.5f, bh=h*0.2f;
        if(tx+bw+ts*0.5f>x+w) bw=x+w-tx-ts*0.5f;
        if(bw>2){
          vgrad(tx,ty,bw,bh,RGB(230,234,240),RGB(140,148,164));
          vgrad(tx+bw+1,ty+bh*0.15f,ts*0.42f,bh*0.85f,RGB(250,196,80),RGB(180,120,40));
          disc(tx+bw*0.2f,ty+bh,ts*0.16f,RGB(80,80,90),RGB(14,14,18),8);
          disc(tx+bw*0.85f,ty+bh,ts*0.16f,RGB(80,80,90),RGB(14,14,18),8);
        }
      }
    } break;
    case B_LAB1: case B_LAB2: {
      uint32_t lc=type==B_LAB1?RGB(110,180,255):RGB(190,130,255);
      float k=on?0.75f+0.25f*sinf(anim*4):0.35f;
      hole(cx,cy,r*1.15f); disc(cx,cy,r*0.72f,shade(lc,k*1.25f),shade(lc,k*0.55f),16);
      ring(cx,cy,r*1.05f,1,alpha(lc,160),18);
      if(on){ int i; glow(cx,cy,r*2.4f,alpha(lc,(int)(90*k)));
        for(i=0;i<3;i++){ float a=anim*2.4f+i*PI*2/3; disc(cx+cosf(a)*r*1.05f,cy+sinf(a)*r*1.05f,ts*0.12f,RGB(255,255,255),lc,6); } }
      if(b && type==B_LAB2 && on && b->recipe>0) draw_item(b->recipe,cx,cy,r*0.38f);
    } break;
    case B_LIQ_DEPOT: {
      float tr=b?b->truck:0; int i;
      float fill=b?b->cargo/300.0f:0.4f; if(fill>1)fill=1;
      for(i=0;i<2;i++){
        float tx=x+w*(0.28f+i*0.44f), ty=y+h*0.3f, rr=(w<h?w:h)*0.18f;
        hole(tx,ty,rr+1); disc(tx,ty,rr,RGB(214,222,236),RGB(100,110,134),14);
        disc(tx,ty,rr*0.75f*fill+0.5f,RGB(110,220,255),RGB(30,100,160),12);
      }
      /* the tanker drives in, fills and leaves */
      {
        float off=tr<0.75f?0:(tr-0.75f)*4*(w*0.45f);
        float tx=x+w*0.12f+off, ty=y+h*0.62f, bw=w*0.5f, bh=h*0.22f;
        if(tx+bw+ts*0.5f>x+w) bw=x+w-tx-ts*0.5f;
        if(bw>bh){
          disc(tx+bh*0.5f,ty+bh*0.5f,bh*0.52f,RGB(220,226,236),RGB(120,130,150),10);
          vgrad(tx+bh*0.5f,ty,bw-bh,bh,RGB(240,244,250),RGB(118,128,150));
          disc(tx+bw-bh*0.5f,ty+bh*0.5f,bh*0.52f,RGB(220,226,236),RGB(100,108,130),10);
          rect(tx+bh*0.4f,ty+bh*0.42f,bw-bh*0.8f,bh*0.2f,RGB(60,150,220));
          vgrad(tx+bw+1,ty+bh*0.15f,ts*0.42f,bh*0.85f,RGB(250,110,90),RGB(150,52,44));
          disc(tx+bw*0.2f,ty+bh,ts*0.16f,RGB(80,80,90),RGB(14,14,18),8);
          disc(tx+bw*0.82f,ty+bh,ts*0.16f,RGB(80,80,90),RGB(14,14,18),8);
        }
      }
    } break;
    case B_DISTILL_PLANT: {
      float rr=(w<h?w:h)*0.2f;
      line(x+w*0.3f,y+h*0.3f,x+w*0.7f,y+h*0.7f,p+1,RGB(200,214,232));
      vat(x+w*0.31f,y+h*0.31f,rr,RGB(120,180,255),on,anim,!lod);
      vat(x+w*0.69f,y+h*0.69f,rr,RGB(214,244,255),on,anim+0.5f,!lod);
      ring(x+w*0.7f,y+h*0.3f,rr*0.7f,1,RGB(190,204,222),12); ring(x+w*0.3f,y+h*0.7f,rr*0.7f,1,RGB(190,204,222),12);
    } break;
    case B_ELECTROLYSIS: {
      int i; for(i=0;i<2;i++){
        float tx=x+w*(i?0.56f:0.14f), tw2=w*0.3f;
        rect(tx-1,y+h*0.18f-1,tw2+2,h*0.64f+2,RGB(14,12,20));
        vgrad(tx,y+h*0.18f,tw2,h*0.64f,RGB(50,110,150),RGB(22,54,92));
        rect(tx+tw2*0.42f,y+h*0.1f,tw2*0.16f,h*0.5f,i?RGB(230,110,90):RGB(120,150,230));
        if(on&&!lod){ int j; for(j=0;j<3;j++){ float k=fmodf(anim*1.3f+j/3.0f+i*0.2f,1.0f); disc(tx+tw2*(0.2f+0.3f*j),y+h*(0.78f-0.55f*k),ts*0.09f,RGBA(230,250,255,200),RGBA(200,230,255,60),6); } }
      }
      if(on&&fmodf(anim*2.3f,1.0f)<0.5f){
        line(x+w*0.29f,y+h*0.12f,cx,y+h*0.24f,1,RGB(150,220,255)); line(cx,y+h*0.24f,x+w*0.71f,y+h*0.12f,1,RGB(150,220,255));
        glow(cx,y+h*0.18f,ts,RGBA(110,190,255,140));
      }
    } break;
    case B_SALT_WORKS: {
      int i; for(i=0;i<4;i++){
        float px=x+w*(i&1?0.53f:0.13f), py=y+h*(i&2?0.53f:0.13f);
        float k=on?fmodf(anim*0.25f+i*0.25f,1.0f):0.5f;
        rect(px,py,w*0.34f,h*0.34f,RGB(26,40,56));
        rect(px+1,py+1,w*0.34f-2,h*0.34f-2,mix(RGB(56,120,170),RGB(232,230,222),k));
      }
    } break;
    case B_OIL_SEP: case B_CRUDE_SEP: {
      int i; for(i=0;i<3;i++){
        float tx=x+w*(i+0.5f)/3, rr=w*0.13f;
        vat(tx,y+h*0.36f,rr,i==0?RGB(210,200,90):i==1?RGB(160,120,60):RGB(236,226,140),on,anim+i*0.3f,!lod);
        line(tx,y+h*0.36f+rr,tx,y+h*0.8f,p+1,RGB(150,140,130));
      }
      line(x+w*0.16f,y+h*0.8f,x+w*0.84f,y+h*0.8f,p+1,RGB(180,168,150));
    } break;
    case B_OXIDATION: {
      float rr=(w<h?w:h)*0.34f;
      vat(cx,cy,rr,RGB(236,206,70),on,anim,!lod);
      ring(cx,cy,rr*1.12f,p,RGB(210,214,224),18);
      { float a=on?anim*4:0.7f; line(cx-cosf(a)*rr*0.7f,cy-sinf(a)*rr*0.7f,cx+cosf(a)*rr*0.7f,cy+sinf(a)*rr*0.7f,p+1,RGB(90,84,60)); disc(cx,cy,ts*0.16f,RGB(230,230,240),RGB(120,120,130),8); }
    } break;
    case B_FIREBOX: {
      float f=0.85f+0.15f*sinf(t*15+x);
      hole(cx,cy,r*1.2f);
      if(on){ disc(cx,cy,r*0.9f*f,RGB(190,230,255),RGB(30,70,220),14); disc(cx,cy,r*0.4f*f,RGB(255,255,255),RGB(110,170,255),10); glow(cx,cy,r*2.4f,RGBA(80,140,255,(int)(110*f))); }
      else disc(cx,cy,r*0.7f,RGB(56,48,62),RGB(30,26,40),12);
      ring(cx,cy,r*1.2f,p,RGB(190,150,110),16);
    } break;
    case B_PAPER_MILL: {
      int j; float k;
      rect(x+w*0.2f,y+h*0.2f,w*0.6f,h*0.6f,RGB(238,236,226));
      for(j=0;j<4;j++){ k=fmodf((on?anim*0.8f:0)+j*0.25f,1.0f); rect(x+w*(0.2f+k*0.58f),y+h*0.2f,1,h*0.6f,RGB(190,188,178)); }
      vgrad(x+w*0.12f,y+h*0.14f,w*0.13f,h*0.72f,RGB(206,214,230),RGB(86,94,114));
      vgrad(x+w*0.75f,y+h*0.14f,w*0.13f,h*0.72f,RGB(206,214,230),RGB(86,94,114));
    } break;
    case B_BIG_COAL: {
      int i;
      for(i=0;i<2;i++){ float tx=x+w*(0.27f+i*0.3f), ty=y+h*0.27f, rr=w*0.13f;
        disc(tx,ty,rr+2,RGB(198,196,204),RGB(104,100,112),18); hole(tx,ty,rr*0.7f);
        if(on) disc(tx,ty,rr*0.55f,RGBA(216,214,224,150),RGBA(150,146,160,30),12); }
      furnace_mouth(x+w*0.1f,y+h*0.62f,w*0.18f,h*0.2f,t,on);
      furnace_mouth(x+w*0.34f,y+h*0.62f,w*0.18f,h*0.2f,t+1.7f,on);
      hole(x+w*0.72f,y+h*0.68f,w*0.17f); turbine(x+w*0.72f,y+h*0.68f,w*0.165f,anim*8,RGB(200,200,214));
      hole(x+w*0.82f,y+h*0.2f,ts*0.45f); ring(x+w*0.82f,y+h*0.2f,ts*0.55f,p,RGB(200,90,70),12);
    } break;
    case B_CHIMNEY: {
      float rr=(w<h?w:h)*0.34f;
      disc(cx,cy,rr+2,RGB(196,110,86),RGB(104,50,42),16);
      ring(cx,cy,rr*0.8f,p,RGB(232,226,220),16);
      hole(cx,cy,rr*0.55f);
      if(on) glow(cx,cy,rr,RGBA(255,130,60,70));
    } break;
    case B_GAS_FILTER: {
      int i;
      rect(x+w*0.14f,y+h*0.14f,w*0.72f,h*0.34f,RGB(18,22,28));
      for(i=0;i<7;i++) rect(x+w*(0.16f+i*0.1f),y+h*0.16f,w*0.05f,h*0.3f,RGB(150,196,180));
      hole(x+w*0.32f,y+h*0.7f,ts*0.45f); turbine(x+w*0.32f,y+h*0.7f,ts*0.45f,anim*10,RGB(150,230,210));
      hole(x+w*0.68f,y+h*0.7f,ts*0.45f); turbine(x+w*0.68f,y+h*0.7f,ts*0.45f,-anim*10,RGB(150,230,210));
    } break;
    case B_CENTRIFUGE: {
      int i,n=3;
      for(i=0;i<n;i++){
        float tx=x+w*(i+0.5f)/n, rr=(w/n<h?w/n:h)*0.36f, a=(on?anim*14:0)+i*2;
        hole(tx,cy,rr+1); disc(tx,cy,rr*0.9f,RGB(190,214,196),RGB(72,96,82),14);
        line(tx-cosf(a)*rr*0.8f,cy-sinf(a)*rr*0.8f,tx+cosf(a)*rr*0.8f,cy+sinf(a)*rr*0.8f,p,RGB(40,60,48));
        disc(tx,cy,rr*0.28f,RGB(150,255,170),RGB(60,150,90),8);
        if(on) glow(tx,cy,rr*1.5f,RGBA(100,255,140,45));
      }
    } break;
    case B_RCORE: {
      float temp=b?RX_TEMP(b):20; int run=b&&(b->pad&RX_RUN);
      float hot=temp<50?0:(temp-50)/45.0f, rr=w*0.38f, k=0.88f+0.12f*sinf(t*3);
      uint32_t water; int i;
      if(hot>1)hot=1;
      water=mix(RGB(56,170,255),RGB(255,80,40),hot);
      disc(cx,cy,rr*1.16f,RGB(206,208,218),RGB(96,96,110),24);
      hole(cx,cy,rr);
      disc(cx,cy,rr*0.9f,shade(water,run?k*1.15f:0.38f),shade(water,run?0.4f:0.18f),24);
      for(i=0;i<9;i++){ float px=cx+((i%3)-1)*rr*0.42f, py=cy+((i/3)-1)*rr*0.42f;
        rect(px-ts*0.17f,py-ts*0.17f,ts*0.34f,ts*0.34f,RGB(24,28,36));
        rect(px-ts*0.09f,py-ts*0.09f,ts*0.18f,ts*0.18f,run?RGB(214,250,255):RGB(110,120,134)); }
      for(i=0;i<4;i++){ float a=PI/4+i*PI/2; disc(cx+cosf(a)*rr*1.22f,cy+sinf(a)*rr*1.22f,ts*0.28f,RGB(240,200,90),RGB(130,90,30),8); }
      if(run||hot>0) glow(cx,cy,rr*(1.7f+hot*0.5f),alpha(water,(int)(70+70*hot)));
      if(b&&(b->pad&RX_OVERRIDE)&&fmodf(t,0.6f)<0.3f) frame(x+2,y+2,w-4,h-4,RGB(255,60,50));
      if(b&&temp>=60&&!lod){ rect(x+3,y+h-7,w-6,4,RGB(10,8,16)); rect(x+3,y+h-7,(w-6)*temp/100,4,fmodf(t,0.4f)<0.2f?RGB(255,230,90):RGB(255,70,40)); }
    } break;
    case B_HEATEX: {
      int i; for(i=0;i<4;i++){
        float yy=y+h*(0.2f+i*0.2f), k=on?fmodf(anim*0.7f+i*0.25f,1.0f):0.4f;
        uint32_t pc=(i&1)?RGB(120,190,255):RGB(255,130,100);
        line(x+w*0.16f,yy,x+w*0.84f,yy,p+1.5f,shade(pc,on?0.9f:0.45f));
        if(i<3) line(x+w*((i&1)?0.16f:0.84f),yy,x+w*((i&1)?0.16f:0.84f),yy+h*0.2f,p+1.5f,shade(pc,on?0.8f:0.4f));
        if(on&&!lod) disc(x+w*(0.16f+0.68f*((i&1)?1-k:k)),yy,ts*0.11f,RGB(255,255,255),pc,6);
      }
    } break;
    case B_MTURBINE: {
      float rr=(w<h?w:h)*0.34f;
      hole(x+w*0.32f,cy,rr+1); turbine(x+w*0.32f,cy,rr,anim*11,RGB(180,230,255)); turbine(x+w*0.32f,cy,rr*0.7f,anim*11+1.05f,RGB(120,170,210));
      vgrad(x+w*0.62f,y+h*0.18f,w*0.26f,h*0.64f,RGB(220,230,244),RGB(80,96,126));
      { int i; for(i=1;i<5;i++) rect(x+w*0.62f,y+h*(0.18f+i*0.128f),w*0.26f,1,RGB(60,74,100)); }
      if(on) glow(x+w*0.32f,cy,rr*1.6f,RGBA(120,200,255,70));
    } break;
    case B_CONTROL: {
      int i;
      rect(x+w*0.14f,y+h*0.16f,w*0.72f,h*0.38f,RGB(10,22,26));
      for(i=0;i<8;i++){ float v=0.25f+0.7f*(0.5f+0.5f*sinf((on?t*2.2f:0)+i*1.7f)); rect(x+w*(0.18f+i*0.082f),y+h*(0.5f-v*0.3f),w*0.05f,h*v*0.3f,RGB(90,255,170)); }
      for(i=0;i<6;i++){ float px=x+w*(0.2f+(i%3)*0.3f), py=y+h*(i<3?0.66f:0.8f);
        uint32_t lc=i%3==0?RGB(255,80,60):i%3==1?RGB(255,200,60):RGB(80,255,120);
        disc(px,py,ts*0.14f,lc,shade(lc,0.5f),6);
        if(on&&((int)(t*3+i*2)&3)==0) glow(px,py,ts*0.5f,alpha(lc,150)); }
    } break;
    case B_RUIN: {
      float k=0.75f+0.25f*sinf(t*2.3f), done=b?(float)b->cargo/CONCRETE_NEEDED:0; int i;
      rect(x+3,y+3,w-6,h-6,RGB(22,18,16));
      disc(cx,cy,w*0.28f*k,RGB(190,255,90),RGB(30,70,10),18);
      for(i=0;i<22;i++){ unsigned hs=hash(i,type); float px=x+5+(hs&1023)/1023.0f*(w-14), py=y+5+((hs>>10)&1023)/1023.0f*(h-14), q=ts*(0.15f+((hs>>20)&7)*0.04f);
        quad4(px-q,py,RGB(90,80,72),px,py-q*0.8f,RGB(130,116,100),px+q,py+q*0.2f,RGB(60,52,48),px-q*0.2f,py+q,RGB(44,38,36)); }
      if(done>0) vgrad(x+3,y+3+(h-6)*(1-done),w-6,(h-6)*done,RGB(176,176,168),RGB(118,118,112));
      glow(cx,cy,w*(0.8f+0.1f*k),RGBA(140,255,60,(int)(100*(1-done*0.85f))));
    } break;
    default: break;
  }

  /* amber ticks mark the input face, a bright arrow marks the output face */
  {
    int has_in = !any_side(type) && has_input(type);
    int has_out = has_output(type);
    int split = two_outputs(type);
    uint32_t lane[2];
    int face, s, len;
    if(split && has_out){
      int k, rc=(b && b->recipe>=0 && b->recipe<NRECIPES && RECIPES[b->recipe].machine==type && RECIPES[b->recipe].out[1].item)?b->recipe:-1;
      for(k=0;rc<0 && k<NRECIPES;k++) if(RECIPES[k].machine==type && RECIPES[k].out[1].item) rc=k;
      for(k=0;k<2;k++) lane[k]=ITEMS[RECIPES[rc].out[k].item].color;
    }
    for(face=0;face<2;face++){
      int d = face? rot : ((rot+2)&3);
      if(face?!has_out:!has_in) continue;
      len=(d&1)?tw:th;
      for(s=0;s<len;s++){
        float ex=d==0?x+w:d==2?x:x+(s+0.5f)*ts, ey=d==1?y+h:d==3?y:y+(s+0.5f)*ts;
        float dx=DX[d], dy=DY[d], q=ts*(face?0.30f:0.24f);
        if(face){
          uint32_t ac=RGB(120,246,206);
          if(split){ int li=(d==0||d==3)?s:len-1-s;
            ac=lane[li<len/2?0:1]; }
          tri(ex-dx*q-dy*q,ey-dy*q+dx*q,ac,ex+dx*1,ey+dy*1,ac,ex-dx*q+dy*q,ey-dy*q-dx*q,ac);
        } else {
          line(ex-dy*q,ey+dx*q,ex+dy*q,ey-dx*q,p+1,RGB(255,178,66));
        }
      }
    }
  }
}

/* -------------------------------------------------------------- pipes */
static void channel(float cx,float cy,int d,float ts,float len,float half,uint32_t c){
  /* strip from the tile centre toward side d */
  float dx=DX[d],dy=DY[d],ex=cx+dx*len,ey=cy+dy*len, bx=cx-dx*half, by=cy-dy*half;
  quad4(bx-dy*half,by+dx*half,c,ex-dy*half,ey+dx*half,c,ex+dy*half,ey-dx*half,c,bx+dy*half,by-dx*half,c);
}
static int feeds(int x,int y,int from){ /* does the neighbour on side `from` send into (x,y)? */
  int nx=x+DX[from], ny=y+DY[from], back=(from+2)&3, bi;
  if(nx<0||ny<0||nx>=MW||ny>=MH) return 0;
  bi=(int)W.bmap[ny][nx]-1;
  if(bi>=0) return W.b[bi].rot==back && has_output(W.b[bi].type);
  if(W.pipe[ny][nx].type==P_PIPE) return W.pipe[ny][nx].dir==back;
  return W.pipe[ny][nx].type!=P_NONE;
}
static void draw_pipe_base(int x,int y,float px,float py,float ts,int pass,float t){
  const Pipe *p=&W.pipe[y][x];
  float cx=px+ts/2, cy=py+ts/2, half=ts*(pass?0.27f:0.37f);
  uint32_t c=pass?RGB(26,25,36):RGB(104,112,138);
  int d;
  if(p->type==P_PIPE){
    int any=0;
    channel(cx,cy,p->dir,ts,ts*0.5f,half,c);
    for(d=0;d<4;d++) if(d!=p->dir && feeds(x,y,d)){ channel(cx,cy,d,ts,ts*0.5f,half,c); any=1; }
    if(!any) channel(cx,cy,(p->dir+2)&3,ts,ts*0.5f,half,c);
    if(pass && ts>=11){
      float k=fmodf(t*1.6f,1.0f)-0.5f, ax=cx+DX[p->dir]*k*ts*0.7f, ay=cy+DY[p->dir]*k*ts*0.7f, q=ts*0.15f;
      float dx=DX[p->dir], dy=DY[p->dir]; uint32_t ac=RGBA(130,150,200,120);
      line(ax-dx*q-dy*q,ay-dy*q+dx*q,ax,ay,1.2f,ac); line(ax,ay,ax-dx*q+dy*q,ay-dy*q-dx*q,1.2f,ac);
    }
  } else if(p->type==P_JUNCTION){
    rect(px+(pass?2:0),py+(pass?2:0),ts-(pass?4:0),ts-(pass?4:0),pass?RGB(44,40,58):RGB(196,164,96));
    for(d=0;d<4;d++){ int nx=x+DX[d],ny=y+DY[d]; if(nx>=0&&ny>=0&&nx<MW&&ny<MH&&(W.pipe[ny][nx].type||W.bmap[ny][nx])) channel(cx,cy,d,ts,ts*0.5f,ts*(pass?0.2f:0.3f),c); }
    if(pass) disc(cx,cy,ts*0.16f,RGB(255,214,120),RGB(150,110,50),8);
  } else {
    for(d=0;d<4;d+=2) channel(cx,cy,d,ts,ts*0.5f,half,c);
    if(pass){ rect(cx-ts*0.37f,py,ts*0.74f,ts,RGB(104,112,138)); rect(cx-ts*0.27f,py,ts*0.54f,ts,RGB(40,38,54));
      rect(cx-ts*0.37f,cy-1,ts*0.74f,2,RGB(160,170,198)); }
    else for(d=1;d<4;d+=2) channel(cx,cy,d,ts,ts*0.5f,half,c);
  }
}

static int smoke_n;
static void draw_smoke(float x,float y,float ts,float t,int seed,uint32_t c,float amt){
  int i;
  if(smoke_n>=14) return;   /* the nearest-to-first 14 puffs are plenty and keep the frame cheap */
  smoke_n++; for(i=0;i<3;i++){
    float k=fmodf(t*0.45f+i/3.0f+seed*0.137f,1.0f), r=ts*(0.22f+k*0.7f)*(0.7f+0.5f*amt);
    float drift=W.weather==WX_WINDY||W.weather==WX_STORM?3.2f:1.4f;
    disc(x+k*ts*drift+sinf(t+i+seed)*ts*0.15f,y-k*ts*2.0f,r,alpha(c,(int)(100*(1-k)*(amt>1?1:amt))),alpha(c,0),10);
  }
}

/* smog thickens with the pollution level and cuts how far you can see */
static void draw_haze(float t){
  float p=W.pollution; int i;
  if(p>3) rect(0,0,SCR_W,SCR_H,RGBA(128,104,46,(int)(p*0.65f)));
  if(p>=40 && !gfx_low && !gfx_med){
    float k=(p-40)/60.0f; if(k>1)k=1;
    for(i=0;i<7;i++){
      float px=fmodf(i*131.0f+t*(7+i*1.7f),SCR_W+240)-120, py=30+(i*97)%220;
      glow(px,py,90+(i%3)*28,RGBA(150,126,70,(int)(30+70*k)));
    }
    vgrad(0,0,SCR_W,90,RGBA(120,96,50,(int)(130*k)),RGBA(120,96,50,0));
    vgrad(0,SCR_H-90,SCR_W,90,RGBA(120,96,50,0),RGBA(120,96,50,(int)(130*k)));
    hgrad(0,0,130,SCR_H,RGBA(120,96,50,(int)(130*k)),RGBA(120,96,50,0));
    hgrad(SCR_W-130,0,130,SCR_H,RGBA(120,96,50,0),RGBA(120,96,50,(int)(130*k)));
  }
}
static void draw_rain(float t,int n,float slant,uint32_t c){
  int i; for(i=0;i<n;i++){
    unsigned h=hash(i,517);
    float speed=230+(h>>8&127);
    float py=fmodf((h>>16&511)+t*speed,SCR_H+30)-15;
    float px=fmodf((h&1023)+py*slant+10000,SCR_W+20)-10;
    line(px,py,px+slant*9,py+9,1,c);
  }
}
static void draw_weather(float t){
  int i;
  if(gfx_low||gfx_med){   /* just the colour of the sky */
    if(W.weather==WX_ACID) rect(0,0,SCR_W,SCR_H,RGBA(60,110,20,42));
    else if(W.weather==WX_CLOUDY||W.weather==WX_RAIN||W.weather==WX_STORM) rect(0,0,SCR_W,SCR_H,RGBA(14,18,34,W.weather==WX_STORM?88:44));
    else if(W.weather==WX_FOG) rect(0,0,SCR_W,SCR_H,RGBA(180,186,170,46));
    return;
  }
  switch(W.weather){
    case WX_CLOUDY: case WX_STORM: case WX_RAIN: case WX_ACID:
      rect(0,0,SCR_W,SCR_H,W.weather==WX_ACID?RGBA(60,110,20,42):RGBA(14,18,34,W.weather==WX_STORM?88:44));
      for(i=0;i<4;i++){ float px=fmodf(i*173.0f+t*11,SCR_W+300)-150; glow(px,40+i*66,110,RGBA(8,8,16,70)); }
      if(W.weather==WX_RAIN) draw_rain(t,80,0.18f,RGBA(150,190,255,120));
      if(W.weather==WX_ACID) draw_rain(t,80,0.18f,RGBA(170,255,70,140));
      if(W.weather==WX_STORM){
        float k=fmodf(t,7.0f);
        draw_rain(t,120,0.5f,RGBA(170,200,255,130));
        if(k<0.09f||(k>0.16f&&k<0.2f)){
          float bx=60+(hash((int)(t/7),3)%360), by=0;
          rect(0,0,SCR_W,SCR_H,RGBA(210,220,255,70));
          for(i=0;i<6;i++){ float nx=bx+(int)(hash(i,(int)(t/7))%41)-20; line(bx,by,nx,by+26,2,RGB(240,244,255)); bx=nx; by+=26; }
        }
      }
      break;
    case WX_WINDY:
      for(i=0;i<22;i++){ unsigned h=hash(i,77); float px=fmodf((h&1023)+t*(180+(h>>10&63)),SCR_W+80)-40, py=(h>>17)%SCR_H+sinf(t*2+i)*5;
        hgrad(px,py,26+(h&15),1,RGBA(220,230,255,0),RGBA(220,230,255,110)); }
      break;
    case WX_FOG: {
      for(i=0;i<9;i++){ float px=fmodf(i*89.0f+t*(5+i),SCR_W+260)-130, py=20+(i*113)%240; glow(px,py,100+(i%3)*30,RGBA(180,186,170,64)); }
      /* the Fog Monster: something huge moving at the edge of sight */
      {
        float k=fmodf(t*0.035f,1.0f), mx=-90+k*(SCR_W+180), my=108+sinf(t*0.7f)*7;
        uint32_t body=RGBA(14,20,16,130), none=RGBA(14,20,16,0);
        disc(mx,my+30,62,body,none,20); disc(mx+8,my-14,34,body,none,16);
        for(i=0;i<4;i++){ float lx=mx-34+i*23, sw=sinf(t*1.4f+i*1.6f)*9;
          line(lx,my+38,lx+sw,my+104,7,RGBA(14,20,16,82)); }
        line(mx-6,my-36,mx-24,my-62,4,RGBA(14,20,16,100)); line(mx+22,my-36,mx+40,my-62,4,RGBA(14,20,16,100));
        if(fmodf(t,5.2f)>0.18f){
          glow(mx+0,my-18,11,RGBA(255,70,40,220)); glow(mx+20,my-18,11,RGBA(255,70,40,220));
          rect(mx-1,my-19,3,2,RGB(255,230,190)); rect(mx+19,my-19,3,2,RGB(255,230,190));
        }
      }
    } break;
    default: break;
  }
}

#ifdef PHASE_PROFILE
extern void phase_mark(const char *n);
#define PH(n) do{ gfx_flush(); phase_mark(n); }while(0)
#else
#define PH(n) ((void)0)
#endif
void draw_world(const View *v,float t,int show_wires){
  int ts=v->tile, x, y, i;
  int x0=(int)floorf(v->cx-SCR_W*0.5f/ts)-1, x1=(int)ceilf(v->cx+SCR_W*0.5f/ts)+1;
  int y0=(int)floorf(v->cy-SCR_H*0.5f/ts)-1, y1=(int)ceilf(v->cy+SCR_H*0.5f/ts)+1;
  int la,lb,lc,ld;
  float day=sun_level();
  uint32_t g0=mix(RGB(24,23,38),RGB(48,46,60),day), g1=mix(RGB(31,28,46),RGB(60,55,68),day);
  land_rect(W.land,&la,&lb,&lc,&ld);

  /* ground: big blended patches, drawn 4x4 tiles at a time */
  if(gfx_low) rect(0,0,SCR_W,SCR_H,mix(g0,g1,0.5f));
  else {
    int bx,by;
    for(by=y0&~3;by<y1;by+=4) for(bx=x0&~3;bx<x1;bx+=4){
      uint32_t a=mix(g0,g1,(hash(bx,by)&255)/255.0f), b=mix(g0,g1,(hash(bx+4,by)&255)/255.0f);
      uint32_t c=mix(g0,g1,(hash(bx+4,by+4)&255)/255.0f), d=mix(g0,g1,(hash(bx,by+4)&255)/255.0f);
      float px=sx(v,bx), py=sy(v,by), s=4*ts;
      quad4(px,py,a,px+s,py,b,px+s,py+s,c,px,py+s,d);
    }
  }
  if(ts>=12 && !gfx_low && !gfx_med) for(y=y0;y<y1;y++) for(x=x0;x<x1;x++){
    unsigned h=hash(x*3+7,y*5+1);
    if((h&7)==0) rect(sx(v,x)+(h>>8)%ts,sy(v,y)+(h>>16)%ts,2,1,RGBA(150,140,170,60));
    else if((h&31)==1) rect(sx(v,x)+(h>>8)%ts,sy(v,y)+(h>>16)%ts,1,1,RGBA(255,170,100,80));
  }
  /* plot grid */
  if(ts>=12 && !gfx_low && !gfx_med){
    for(x=x0;x<=x1;x++) if(x>=la&&x<=lc) rect(sx(v,x),sy(v,lb),1,(ld-lb)*ts,RGBA(170,160,210,22));
    for(y=y0;y<=y1;y++) if(y>=lb&&y<=ld) rect(sx(v,la),sy(v,y),(lc-la)*ts,1,RGBA(170,160,210,22));
  }
  PH("ground");
  /* outside the plot is dark, with a lantern-lit fence */
  {
    uint32_t dk=RGBA(6,5,12,185);
    float L=sx(v,la), R=sx(v,lc), T=sy(v,lb), B=sy(v,ld);
    if(T>0) rect(0,0,SCR_W,T,dk);
    if(B<SCR_H) rect(0,B,SCR_W,SCR_H-B,dk);
    if(L>0) rect(0,T,L,B-T,dk);
    if(R<SCR_W) rect(R,T,SCR_W-R,B-T,dk);
    frame(L-1,T-1,R-L+2,B-T+2,RGBA(255,164,84,150));
    for(x=la;x<=lc;x+=(lc-la)/6) { glow(sx(v,x),T,14,RGBA(255,150,60,110)); glow(sx(v,x),B,14,RGBA(255,150,60,110)); }
  }

  x0 = x0<0 ? 0 : x0; y0 = y0<0 ? 0 : y0;
  x1 = x1>MW ? MW : x1; y1 = y1>MH ? MH : y1;
  /* pipes: all outer walls first, then all channels, so joints merge.
     A crowded or far-off view switches to simple pipes to hold the frame rate
     and to stay inside the PSP's display list. */
  {
    int crowd=0, simple;
    for(y=y0;y<y1;y++) for(x=x0;x<x1;x++) if(W.pipe[y][x].type) crowd++;
    simple = ts<11 || crowd>(gfx_med?120:200) || gfx_low;
    for(i=0;i<2;i++) for(y=y0;y<y1;y++) for(x=x0;x<x1;x++){
      const Pipe *p=&W.pipe[y][x];
      if(!p->type) continue;
      if(simple && p->type==P_PIPE){ /* straight runs are one strip per pass */
        int hz=!(p->dir&1), n=1, ax=x-(hz?1:0), ay=y-(hz?0:1);
        float m=ts*(i?0.23f:0.11f); uint32_t c=i?RGB(26,25,36):RGB(104,112,138);
        if(ax>=x0 && ay>=y0 && W.pipe[ay][ax].type==P_PIPE && (W.pipe[ay][ax].dir&1)==(p->dir&1)) continue; /* not the start of a run */
        while(hz ? (x+n<x1 && W.pipe[y][x+n].type==P_PIPE && !(W.pipe[y][x+n].dir&1))
                 : (y+n<y1 && W.pipe[y+n][x].type==P_PIPE &&  (W.pipe[y+n][x].dir&1))) n++;
        if(hz) rect(sx(v,x),sy(v,y)+m,sx(v,x+n)-sx(v,x),ts-2*m,c);
        else rect(sx(v,x)+m,sy(v,y),ts-2*m,sy(v,y+n)-sy(v,y),c);
      } else draw_pipe_base(x,y,sx(v,x),sy(v,y),ts,i,t);
    }
    for(y=y0;y<y1;y++) for(x=x0;x<x1;x++){
      const Pipe *p=&W.pipe[y][x]; int k;
      if(!p->n) continue;
      for(k=0;k<p->n;k++){
        float q=p->pos[k], cx=sx(v,x)+ts*0.5f, cy=sy(v,y)+ts*0.5f, ix, iy;
        int in=p->idir[k], out=p->type==P_PIPE?p->dir:in;
        if(q<0.5f){ ix=cx-DX[in]*(0.5f-q)*ts; iy=cy-DY[in]*(0.5f-q)*ts; }
        else { ix=cx+DX[out]*(q-0.5f)*ts; iy=cy+DY[out]*(q-0.5f)*ts; }
        if(simple){ float h=ts*0.17f+1; if(!gfx_low||crowd<=200||((x+y)&1)==0) rect(ix-h,iy-h,h*2,h*2,ITEMS[p->item[k]].color); }
        else draw_item(p->item[k],ix,iy,ts*0.23f);
      }
    }
  }

  PH("pipes");
  /* machines */
  for(i=0;i<NB;i++){
    const Building *b=&W.b[i]; int w,h;
    if(!b->type) continue;
    footprint(b->type,b->rot,&w,&h);
    if(b->x+w<x0-2||b->x>x1+2||b->y+h<y0-2||b->y>y1+2) continue;
    draw_machine(b,b->type,b->rot,sx(v,b->x),sy(v,b->y),ts,gfx_med?0:t,gfx_med?0:b->anim,b->busy);
    if(ts>=7 && uses_power(b->type) && MACHINES[b->type].power>0 && (!b->nwire||b->status==ST_NOPOWER)){
      float bx=sx(v,b->x)+w*ts*0.5f, by=sy(v,b->y)+h*ts*0.5f, s=ts>12?6:4;
      if(fmodf(t,1.0f)<0.65f){
        disc(bx,by,s+2,RGBA(20,10,10,220),RGBA(20,10,10,220),10);
        tri(bx+s*0.35f,by-s,RGB(255,220,70),bx-s*0.65f,by+s*0.2f,RGB(255,200,40),bx+s*0.1f,by+s*0.2f,RGB(255,200,40));
        tri(bx-s*0.35f,by+s,RGB(255,220,70),bx+s*0.65f,by-s*0.2f,RGB(255,200,40),bx-s*0.1f,by-s*0.2f,RGB(255,200,40));
      }
    }
  }

  PH("machines");
  /* wires hang with a little sag; a spark runs along live ones */
  for(i=0;i<W.nwires;i++){
    const Building *a=&W.b[W.wire[i].a], *b=&W.b[W.wire[i].b];
    int aw,ah,bw,bh; float ax,ay,bx,by,mx,my;
    footprint(a->type,a->rot,&aw,&ah); footprint(b->type,b->rot,&bw,&bh);
    ax=sx(v,a->x)+aw*ts*0.5f; ay=sy(v,a->y)+ts*0.35f; bx=sx(v,b->x)+bw*ts*0.5f; by=sy(v,b->y)+ts*0.35f;
    if((ax<0&&bx<0)||(ay<0&&by<0)||(ax>SCR_W&&bx>SCR_W)||(ay>SCR_H&&by>SCR_H)) continue;
    mx=(ax+bx)/2; my=(ay+by)/2+ts*0.5f;
    if(gfx_low||gfx_med||ts<12){ line(ax,ay,bx,by,show_wires?1.6f:1.0f,show_wires?RGBA(120,210,255,235):RGBA(16,14,22,150)); continue; }
    {
      uint32_t wc=show_wires?RGBA(120,210,255,235):RGBA(16,14,22,150);
      line(ax,ay,mx,my,show_wires?1.6f:1.0f,wc); line(mx,my,bx,by,show_wires?1.6f:1.0f,wc);
    }
    if(a->busy||b->busy){
      float k=fmodf(t*0.9f+i*0.31f,1.0f), qx, qy;
      if(k<0.5f){ qx=ax+(mx-ax)*k*2; qy=ay+(my-ay)*k*2; } else { qx=mx+(bx-mx)*(k*2-1); qy=my+(by-my)*(k*2-1); }
      glow(qx,qy,show_wires?6:4,RGBA(110,190,255,show_wires?230:120));
    }
  }

  PH("wires");
  /* smoke, payouts */
  smoke_n=0;
  for(i=0;i<NB;i++){
    const Building *b=&W.b[i]; int w,h; float px,py;
    if(!b->type) continue;
    footprint(b->type,b->rot,&w,&h);
    px=sx(v,b->x); py=sy(v,b->y);
    if(px>SCR_W+40||py>SCR_H+40||px+w*ts<-40||py+h*ts<-40) continue;
    if(ts>=12 && !gfx_low && !gfx_med){
      if(b->type==B_CHIMNEY){ if(b->cargo_value>0.05f) draw_smoke(px+w*ts*0.5f,py+h*ts*0.4f,ts,t,i,RGB(176,150,110),0.35f+b->cargo_value/4); }
      else if(b->type==B_RUIN) draw_smoke(px+w*ts*0.5f,py+h*ts*0.4f,ts*1.6f,t,i,RGB(130,200,90),1);
      else if(b->type==B_BIG_COAL){ if(b->busy){ draw_smoke(px+w*ts*0.82f,py+h*ts*0.2f,ts,t,i,RGB(110,100,116),1.2f); draw_smoke(px+w*ts*0.27f,py+h*ts*0.27f,ts*0.8f,t,i+3,RGB(220,222,234),1); } }
      else if(b->busy && MACHINES[b->type].pollution>=3) draw_smoke(px+w*ts*0.68f,py+ts*0.4f,ts,t,i,RGB(150,140,160),0.85f);
    }
    if(b->pay_t>0){
      char s[24]; snprintf(s,sizeof(s),"+$%.0f",b->last_pay);
      text_c(px+w*ts*0.5f,py-4-(1.6f-b->pay_t)*12,RGBA(130,255,170,b->pay_t>1?255:(int)(255*b->pay_t)),s);
    }
  }

  PH("smoke");
  /* drifting ash and embers */
  if(!gfx_low && !gfx_med) for(i=0;i<46;i++){
    unsigned h=hash(i,99);
    float px=fmodf((h&1023)+t*(5+(h>>10&7))-v->cx*ts*0.25f+100000,SCR_W+20)-10;
    float py=fmodf((h>>13&511)+t*(3+(h>>22&7))-v->cy*ts*0.25f+100000,SCR_H+20)-10;
    py+=sinf(t*0.8f+i)*4;
    if(i<8){ glow(px,py,4,RGBA(255,128,50,170)); rect(px,py,1,1,RGB(255,210,150)); }
    else rect(px,py,1+(i&1),1+(i&1),RGBA(184,176,200,40+(int)(h>>25)));
  }
  PH("ash");
  draw_haze(t);
  /* night glow around busy machines */
  if(day<0.6f && !gfx_low && !gfx_med) for(i=0;i<NB;i++){
    const Building *b=&W.b[i]; int w,h;
    if(!b->type||!b->busy) continue;
    footprint(b->type,b->rot,&w,&h);
    glow(sx(v,b->x)+w*ts*0.5f,sy(v,b->y)+h*ts*0.5f,(w>h?w:h)*ts*1.1f,RGBA(255,158,84,(int)(46*(1-day/0.6f))));
  }
  PH("haze+night");
  draw_weather(t);
  PH("weather");
  /* vignette */
  if(gfx_low||gfx_med) return;
  vgrad(0,0,SCR_W,46,RGBA(4,3,10,170),RGBA(4,3,10,0));
  vgrad(0,SCR_H-46,SCR_W,46,RGBA(4,3,10,0),RGBA(4,3,10,170));
  hgrad(0,0,56,SCR_H,RGBA(4,3,10,120),RGBA(4,3,10,0));
  hgrad(SCR_W-56,0,56,SCR_H,RGBA(4,3,10,0),RGBA(4,3,10,120));
}

void draw_icon(int tool,float x,float y,float size,float t){
  if(tool==T_PIPE){
    rect(x,y+size*0.22f,size,size*0.56f,RGB(104,112,138)); rect(x,y+size*0.32f,size,size*0.36f,RGB(26,25,36));
    line(x+size*0.38f,y+size*0.36f,x+size*0.62f,y+size*0.5f,1.5f,RGB(150,180,230)); line(x+size*0.62f,y+size*0.5f,x+size*0.38f,y+size*0.64f,1.5f,RGB(150,180,230));
  } else if(tool==T_JUNCTION){
    rect(x+size*0.15f,y+size*0.15f,size*0.7f,size*0.7f,RGB(196,164,96)); rect(x+size*0.25f,y+size*0.25f,size*0.5f,size*0.5f,RGB(44,40,58));
    rect(x,y+size*0.4f,size,size*0.2f,RGB(90,96,120)); rect(x+size*0.4f,y,size*0.2f,size,RGB(90,96,120));
    disc(x+size/2,y+size/2,size*0.16f,RGB(255,214,120),RGB(150,110,50),8);
  } else if(tool==T_BRIDGE){
    rect(x,y+size*0.35f,size,size*0.3f,RGB(90,96,120));
    rect(x+size*0.28f,y,size*0.44f,size,RGB(140,150,180)); rect(x+size*0.37f,y,size*0.26f,size,RGB(40,38,54));
  } else if(tool==T_WIRE){
    disc(x+size*0.2f,y+size*0.75f,size*0.14f,RGB(255,240,200),RGB(200,150,80),8);
    disc(x+size*0.8f,y+size*0.25f,size*0.14f,RGB(255,240,200),RGB(200,150,80),8);
    line(x+size*0.2f,y+size*0.75f,x+size*0.5f,y+size*0.68f,1.6f,RGB(120,210,255)); line(x+size*0.5f,y+size*0.68f,x+size*0.8f,y+size*0.25f,1.6f,RGB(120,210,255));
  } else if(tool==T_ERASE){
    float l=size*0.3f, o=size*0.1f; uint32_t c=RGB(255,110,96);
    rect(x+o,y+o,l,2,c); rect(x+o,y+o,2,l,c); rect(x+size-o-l,y+o,l,2,c); rect(x+size-o-2,y+o,2,l,c);
    rect(x+o,y+size-o-2,l,2,c); rect(x+o,y+size-o-l,2,l,c); rect(x+size-o-l,y+size-o-2,l,2,c); rect(x+size-o-2,y+size-o-l,2,l,c);
    line(x+size*0.32f,y+size*0.32f,x+size*0.68f,y+size*0.68f,2,c); line(x+size*0.68f,y+size*0.32f,x+size*0.32f,y+size*0.68f,2,c);
  } else if(tool==T_COPY||tool==T_PASTE){
    float l=size*0.3f, o=size*0.1f; uint32_t c=tool==T_COPY?RGB(130,214,255):RGB(126,240,180);
    rect(x+o,y+o,l,2,c); rect(x+o,y+o,2,l,c); rect(x+size-o-l,y+o,l,2,c); rect(x+size-o-2,y+o,2,l,c);
    rect(x+o,y+size-o-2,l,2,c); rect(x+o,y+size-o-l,2,l,c); rect(x+size-o-l,y+size-o-2,l,2,c); rect(x+size-o-2,y+size-o-l,2,l,c);
    if(tool==T_COPY){ rect(x+size*0.38f,y+size*0.38f,size*0.24f,size*0.24f,RGBA(130,214,255,150)); }
    else { rect(x+size*0.3f,y+size*0.3f,size*0.4f,size*0.4f,RGB(196,164,96)); rect(x+size*0.38f,y+size*0.22f,size*0.24f,size*0.12f,RGB(120,100,60)); rect(x+size*0.36f,y+size*0.42f,size*0.28f,2,RGB(60,50,30)); rect(x+size*0.36f,y+size*0.54f,size*0.2f,2,RGB(60,50,30)); }
  } else {
    const MachineDef *m=&MACHINES[tool];
    int big=m->w>m->h?m->w:m->h; float ts=size/big;
    draw_machine(0,tool,0,x+(size-m->w*ts)/2,y+(size-m->h*ts)/2,ts,t,t*0.4f,0);
  }
}

void draw_ghost(const View *v,int tool,int x,int y,int rot,int ok){
  int w=1,h=1; float px,py,ts=v->tile;
  uint32_t c=ok?RGBA(110,255,190,255):RGBA(255,90,90,255);
  if(tool>0&&tool<100) footprint(tool,rot,&w,&h);
  px=sx(v,x); py=sy(v,y);
  if(tool>0&&tool<100){
    int d=rot;
    draw_machine(0,tool,rot,px,py,ts,0,0,0);
    rect(px,py,w*ts,h*ts,alpha(c,55));
    if(has_output(tool)){
      float ax=px+w*ts*0.5f+DX[d]*(w*ts*0.5f+7), ay=py+h*ts*0.5f+DY[d]*(h*ts*0.5f+7);
      tri(ax+DX[d]*6,ay+DY[d]*6,c,ax-DY[d]*5,ay+DX[d]*5,c,ax+DY[d]*5,ay-DX[d]*5,c);
    }
  } else if(tool==T_PIPE){
    float cx=px+ts*0.5f, cy=py+ts*0.5f;
    rect(px,py,ts,ts,alpha(c,45));
    tri(cx+DX[rot]*ts*0.4f,cy+DY[rot]*ts*0.4f,c,cx-DY[rot]*ts*0.25f-DX[rot]*ts*0.15f,cy+DX[rot]*ts*0.25f-DY[rot]*ts*0.15f,c,cx+DY[rot]*ts*0.25f-DX[rot]*ts*0.15f,cy-DX[rot]*ts*0.25f-DY[rot]*ts*0.15f,c);
  } else if(tool==T_JUNCTION||tool==T_BRIDGE) draw_icon(tool,px,py,ts,0);
  /* corner brackets */
  {
    float W_=w*ts, H=h*ts, l=ts*0.4f; if(l<4)l=4;
    rect(px-2,py-2,l,2,c); rect(px-2,py-2,2,l,c);
    rect(px+W_+2-l,py-2,l,2,c); rect(px+W_,py-2,2,l,c);
    rect(px-2,py+H,l,2,c); rect(px-2,py+H+2-l,2,l,c);
    rect(px+W_+2-l,py+H,l,2,c); rect(px+W_,py+H+2-l,2,l,c);
  }
}

/* the zone being selected for copying */
void draw_zone(const View *v,int x0,int y0,int x1,int y1,int erase){
  int t; float px,py,w,h;
  if(x0>x1){t=x0;x0=x1;x1=t;} if(y0>y1){t=y0;y0=y1;y1=t;}
  px=sx(v,x0); py=sy(v,y0); w=(x1-x0+1)*v->tile; h=(y1-y0+1)*v->tile;
  if(erase){ rect(px,py,w,h,RGBA(255,70,60,56)); frame(px,py,w,h,RGBA(255,130,110,240)); frame(px+1,py+1,w-2,h-2,RGBA(255,90,80,100)); return; }
  rect(px,py,w,h,RGBA(110,200,255,46)); frame(px,py,w,h,RGBA(150,226,255,235)); frame(px+1,py+1,w-2,h-2,RGBA(150,226,255,90));
}
/* the copied blueprint, floating at the cursor; red where something would not fit */
void draw_blueprint(const View *v,int ox,int oy){
  int i,nb=bp_nb(),np=bp_np(),bw,bh; float ts=v->tile;
  for(i=0;i<nb;i++){
    int type,rot,x,y,w,h,ok; float px,py;
    bp_building(i,&type,&rot,&x,&y); footprint(type,rot,&w,&h);
    px=sx(v,ox+x); py=sy(v,oy+y);
    if(px>SCR_W||py>SCR_H||px+w*ts<0||py+h*ts<0) continue;
    ok=can_place(type,ox+x,oy+y,rot);
    rect(px,py,w*ts,h*ts,ok?alpha(MACHINES[type].color,150):RGBA(255,70,70,150));
    frame(px,py,w*ts,h*ts,ok?RGBA(150,255,200,230):RGBA(255,110,110,240));
    if(ts>=10 && has_output(type)){
      float ax=px+w*ts*0.5f+DX[rot]*(w*ts*0.5f+1), ay=py+h*ts*0.5f+DY[rot]*(h*ts*0.5f+1);
      tri(ax+DX[rot]*4,ay+DY[rot]*4,RGB(255,255,255),ax-DY[rot]*3,ay+DX[rot]*3,RGB(255,255,255),ax+DY[rot]*3,ay-DX[rot]*3,RGB(255,255,255));
    }
  }
  for(i=0;i<np;i++){
    int type,dir,x,y,ok; float px,py,cx,cy;
    bp_pipe(i,&type,&dir,&x,&y);
    px=sx(v,ox+x); py=sy(v,oy+y);
    if(px>SCR_W||py>SCR_H||px+ts<0||py+ts<0) continue;
    ok=ox+x>=0&&oy+y>=0&&ox+x<MW&&oy+y<MH&&in_land(ox+x,oy+y)&&!W.bmap[oy+y][ox+x]&&!W.pipe[oy+y][ox+x].type;
    cx=px+ts*0.5f; cy=py+ts*0.5f;
    rect(px+ts*0.2f,py+ts*0.2f,ts*0.6f,ts*0.6f,ok?RGBA(170,190,230,170):RGBA(255,80,80,170));
    if(type==P_PIPE) line(cx-DX[dir]*ts*0.3f,cy-DY[dir]*ts*0.3f,cx+DX[dir]*ts*0.3f,cy+DY[dir]*ts*0.3f,1,RGB(255,255,255));
  }
  bp_size(&bw,&bh);
  frame(sx(v,ox)-1,sy(v,oy)-1,bw*ts+2,bh*ts+2,RGBA(255,230,180,150));
}
