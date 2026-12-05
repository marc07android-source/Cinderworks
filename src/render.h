#ifndef RENDER_H
#define RENDER_H
#include <stdint.h>
#include "sim.h"
extern const int ZOOM_TILE[8];
int zoom_tile(int z);   /* pixels per tile at zoom -4..3 */
#define ZOOM_MIN (-4)
#define ZOOM_MAX 3
typedef struct {
  float cx, cy;     /* view centre in tiles */
  int tile;
} View;
void draw_world(const View *v, float t, int show_wires);
void draw_item(int item, float x, float y, float r);
void draw_machine(const Building *b, int type, int rot, float x, float y, float tile, float t, float anim, int active);
void draw_icon(int tool, float x, float y, float size, float t);
void draw_zone(const View *v, int x0, int y0, int x1, int y1, int erase);
void draw_blueprint(const View *v, int ox, int oy);
void draw_ghost(const View *v, int tool, int x, int y, int rot, int ok);
float sx(const View *v, float tx);
float sy(const View *v, float ty);
#endif
