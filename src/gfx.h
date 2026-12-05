#ifndef GFX_H
#define GFX_H
#include <stdint.h>
#include "plat.h"
#define RGBA(r,g,b,a) ((uint32_t)(r)|((uint32_t)(g)<<8)|((uint32_t)(b)<<16)|((uint32_t)(a)<<24))
#define RGB(r,g,b) RGBA(r,g,b,255)

void gfx_init(void);
void gfx_begin(uint32_t clear);
void gfx_end(void);
void gfx_flush(void);
extern int gfx_level;   /* 0 high, 1 medium, 2 low */
extern int gfx_med;     /* medium: machine art without animation, no glows, smoke or particles */
void gfx_set_level(int level);
extern int gfx_low; /* 1 = Low graphics: no glows, shadows or particles, plain machines */
uint32_t shade(uint32_t c, float f);
uint32_t mix(uint32_t a, uint32_t b, float t);
uint32_t alpha(uint32_t c, int a);
void tri(float x0,float y0,uint32_t c0,float x1,float y1,uint32_t c1,float x2,float y2,uint32_t c2);
void quad4(float x0,float y0,uint32_t c0,float x1,float y1,uint32_t c1,float x2,float y2,uint32_t c2,float x3,float y3,uint32_t c3);
void rect(float x,float y,float w,float h,uint32_t c);
void vgrad(float x,float y,float w,float h,uint32_t top,uint32_t bot);
void hgrad(float x,float y,float w,float h,uint32_t l,uint32_t r);
void frame(float x,float y,float w,float h,uint32_t c);
void line(float x0,float y0,float x1,float y1,float th,uint32_t c);
void disc(float cx,float cy,float r,uint32_t in,uint32_t out,int seg);
void ring(float cx,float cy,float r,float th,uint32_t c,int seg);
void glow(float cx,float cy,float r,uint32_t c); /* additive soft light */
void shadow(float cx,float cy,float rx,float ry,int a);
const char *pc_text(const char *s);
int text(float x,float y,uint32_t c,const char *s);
int textf(float x,float y,uint32_t c,const char *fmt,...);
void text2(float x,float y,uint32_t c,int scale,const char *s);
int text_w(const char *s);
void text_r(float xr,float y,uint32_t c,const char *s);
void text_c(float xc,float y,uint32_t c,const char *s);
int text_wrap(float x,float y,int width,uint32_t c,const char *s); /* returns lines */
#endif
