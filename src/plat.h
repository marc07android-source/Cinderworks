#ifndef PLAT_H
#define PLAT_H
#include <stdint.h>
#define SCR_W 480
#define SCR_H 272
#define ATLAS 128
typedef struct { float u, v; uint32_t color; float x, y, z; } Vtx;

enum { BTN_UP=1, BTN_DOWN=2, BTN_LEFT=4, BTN_RIGHT=8, BTN_CROSS=16, BTN_CIRCLE=32,
       BTN_SQUARE=64, BTN_TRIANGLE=128, BTN_L=256, BTN_R=512, BTN_START=1024, BTN_SELECT=2048 };
typedef struct { unsigned int buttons; float ax, ay; } Pad;

void plat_init(const uint32_t *atlas);
void plat_begin(uint32_t clear);
void plat_draw(const Vtx *v, int n, int additive);
void plat_end(void);
#endif
