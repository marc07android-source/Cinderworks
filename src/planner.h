#ifndef PLANNER_H
#define PLANNER_H
#include <stdint.h>
#include "data.h"
/* The planner: a diagram of production steps (one node = one recipe) with a
   machine count each. Links are implied: whatever makes an item feeds whatever
   uses it. Counts marked "auto" follow the demand of the nodes after them. */
#define PL_MAX 28
#define PL_EDGES 96
typedef struct { int16_t recipe; uint8_t fixed; uint8_t pad; float count; } PlNode;
typedef struct { int n, target; PlNode nd[PL_MAX]; } PlanDoc;
extern PlanDoc PLAN;

typedef struct { int from, to, item; } PlEdge;
typedef struct { float x, y, w, h; int col; } PlBox;
typedef struct {
  float supply[I_COUNT], demand[I_COUNT];
  int machines; float power, pollution, income; double cost;
  int nedges; PlEdge edge[PL_EDGES];
  PlBox box[PL_MAX];
  int ncols; float width, height;
} PlanView;
extern PlanView PV;

void pl_clear(void);
int  pl_add(int recipe, float count, int fixed);  /* node index, or -1 when full */
void pl_remove(int i);
int  pl_build_chain(int recipe, float machines);  /* the whole supply chain; returns nodes made */
void pl_rebalance(void);                          /* every node except the target goes automatic */
void pl_solve(void);                              /* counts, flows, totals, links */
void pl_layout(int compact);                      /* columns left (raw) to right (product) */
float pl_rate_in(int node, int k);                /* items per second */
float pl_rate_out(int node, int k);
int  pl_in_state(int node, int k);                /* 0 fed, 1 short, 2 nothing makes it */
int  pl_out_state(int node, int k);               /* 0 used, 1 spare, 2 nobody uses it */
float pl_card_h(int node, int compact);
#endif
