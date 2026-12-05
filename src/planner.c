#include <string.h>
#include <math.h>
#include "planner.h"

PlanDoc PLAN;
PlanView PV;

void pl_clear(void){ memset(&PLAN,0,sizeof(PLAN)); PLAN.target=-1; memset(&PV,0,sizeof(PV)); }

float pl_rate_in(int j,int k){ const Recipe *r=&RECIPES[PLAN.nd[j].recipe]; return r->in[k].item? PLAN.nd[j].count*r->in[k].n/r->time : 0; }
float pl_rate_out(int j,int k){ const Recipe *r=&RECIPES[PLAN.nd[j].recipe]; return r->out[k].item? PLAN.nd[j].count*r->out[k].n/r->time : 0; }

int pl_add(int recipe,float count,int fixed){
  if(PLAN.n>=PL_MAX || recipe<0 || recipe>=NRECIPES) return -1;
  PLAN.nd[PLAN.n].recipe=(int16_t)recipe; PLAN.nd[PLAN.n].count=count; PLAN.nd[PLAN.n].fixed=(uint8_t)fixed; PLAN.nd[PLAN.n].pad=0;
  return PLAN.n++;
}
void pl_remove(int i){
  int k;
  if(i<0||i>=PLAN.n) return;
  for(k=i;k<PLAN.n-1;k++) PLAN.nd[k]=PLAN.nd[k+1];
  PLAN.n--;
  if(PLAN.target==i) PLAN.target=-1; else if(PLAN.target>i) PLAN.target--;
}
int pl_build_chain(int recipe,float machines){
  Plan p; int i;
  pl_clear();
  plan_build(recipe,machines,&p);
  for(i=0;i<p.n && PLAN.n<PL_MAX;i++) pl_add(p.row[i].recipe,p.row[i].count,i==0);
  PLAN.target=0;
  pl_solve();
  return PLAN.n;
}
void pl_rebalance(void){
  int i; for(i=0;i<PLAN.n;i++) PLAN.nd[i].fixed=(i==PLAN.target);
  pl_solve();
}

/* does node j make this item? */
static int makes(int j,int item){ const Recipe *r=&RECIPES[PLAN.nd[j].recipe]; return item && (r->out[0].item==item||r->out[1].item==item); }
static int uses(int j,int item){ const Recipe *r=&RECIPES[PLAN.nd[j].recipe]; return item && (r->in[0].item==item||r->in[1].item==item||r->in[2].item==item); }

void pl_solve(void){
  int pass,i,j,k,o,e;
  float need[I_COUNT], fixed_sup[I_COUNT];
  int autoc[I_COUNT];
  for(pass=0;pass<80;pass++){
    float delta=0;
    memset(need,0,sizeof(need)); memset(fixed_sup,0,sizeof(fixed_sup)); memset(autoc,0,sizeof(autoc));
    for(i=0;i<PLAN.n;i++){
      const Recipe *r=&RECIPES[PLAN.nd[i].recipe];
      for(k=0;k<3;k++) if(r->in[k].item) need[r->in[k].item]+=PLAN.nd[i].count*r->in[k].n/r->time;
      for(o=0;o<2;o++) if(r->out[o].item){
        if(PLAN.nd[i].fixed) fixed_sup[r->out[o].item]+=PLAN.nd[i].count*r->out[o].n/r->time;
        else autoc[r->out[o].item]++;
      }
    }
    for(j=0;j<PLAN.n;j++) if(!PLAN.nd[j].fixed){
      const Recipe *r=&RECIPES[PLAN.nd[j].recipe]; float c=0;
      for(o=0;o<2;o++){
        int it=r->out[o].item; float d, rem;
        if(!it) continue;
        d=need[it]; /* what everyone wants... */
        for(k=0;k<3;k++) if(r->in[k].item==it) d-=PLAN.nd[j].count*r->in[k].n/r->time; /* ...minus what this node eats itself */
        rem=d-fixed_sup[it]; if(rem<0) rem=0;
        rem/= (autoc[it]>0?autoc[it]:1);
        rem=rem*r->time/r->out[o].n;
        if(rem>c) c=rem;
      }
      if(c>999) c=999;
      delta+=fabsf(c-PLAN.nd[j].count); PLAN.nd[j].count=c;
    }
    if(delta<1e-4f) break;
  }
  /* flows, totals, links */
  memset(PV.supply,0,sizeof(PV.supply)); memset(PV.demand,0,sizeof(PV.demand));
  PV.machines=0; PV.power=PV.pollution=PV.income=0; PV.cost=0; PV.nedges=0;
  for(i=0;i<PLAN.n;i++){
    const Recipe *r=&RECIPES[PLAN.nd[i].recipe]; const MachineDef *m=&MACHINES[r->machine];
    int whole=PLAN.nd[i].count>0.001f ? (int)ceilf(PLAN.nd[i].count-0.001f) : 0;
    for(k=0;k<3;k++) if(r->in[k].item) PV.demand[r->in[k].item]+=pl_rate_in(i,k);
    for(o=0;o<2;o++) if(r->out[o].item) PV.supply[r->out[o].item]+=pl_rate_out(i,o);
    PV.machines+=whole; PV.power+=m->power*whole; if(m->pollution>0) PV.pollution+=m->pollution*whole;
    PV.cost+=(double)m->cost*whole;
  }
  for(k=1;k<I_COUNT;k++) if(PV.supply[k]>PV.demand[k]+1e-4f) PV.income+=(PV.supply[k]-PV.demand[k])*ITEMS[k].value;
  for(j=0;j<PLAN.n;j++) for(k=0;k<3;k++){
    int it=RECIPES[PLAN.nd[j].recipe].in[k].item;
    if(!it) continue;
    for(i=0;i<PLAN.n;i++) if(i!=j && makes(i,it) && PV.nedges<PL_EDGES){
      PV.edge[PV.nedges].from=i; PV.edge[PV.nedges].to=j; PV.edge[PV.nedges].item=it; PV.nedges++;
    }
  }
  (void)e;
}

int pl_in_state(int j,int k){
  int it=RECIPES[PLAN.nd[j].recipe].in[k].item, i, any=0;
  if(!it) return 0;
  for(i=0;i<PLAN.n;i++) if(i!=j && makes(i,it)) any=1;
  if(!any) return 2;
  return PV.supply[it] < PV.demand[it]*0.98f-1e-4f ? 1 : 0;
}
int pl_out_state(int j,int k){
  int it=RECIPES[PLAN.nd[j].recipe].out[k].item, i, any=0;
  if(!it) return 0;
  for(i=0;i<PLAN.n;i++) if(i!=j && uses(i,it)) any=1;
  if(!any) return 2;
  return PV.supply[it] > PV.demand[it]*1.02f+1e-4f ? 1 : 0;
}

/* ---- layout ---- */
float pl_card_h(int j,int compact){
  const Recipe *r=&RECIPES[PLAN.nd[j].recipe]; int ni=0,no=0,k,m;
  if(compact) return 28;
  for(k=0;k<3;k++) ni+=r->in[k].item!=0;
  for(k=0;k<2;k++) no+=r->out[k].item!=0;
  m=ni>no?ni:no; if(m<1) m=1;
  return 54.0f+13.0f*m+5.0f;
}
void pl_layout(int compact){
  int depth[PL_MAX], col[PL_MAX], i, e, pass, maxd=0, c;
  float cw=compact?124.0f:244.0f, gap=compact?30.0f:46.0f, rowgap=compact?8.0f:12.0f;
  float rowpos[PL_MAX];
  memset(depth,0,sizeof(depth));
  for(pass=0;pass<PL_MAX;pass++){
    int ch=0;
    for(e=0;e<PV.nedges;e++){
      int p=PV.edge[e].from, q=PV.edge[e].to;
      if(depth[p]<depth[q]+1 && depth[q]+1<=10){ depth[p]=depth[q]+1; ch=1; }
    }
    if(!ch) break;
  }
  for(i=0;i<PLAN.n;i++) if(depth[i]>maxd) maxd=depth[i];
  for(i=0;i<PLAN.n;i++) col[i]=maxd-depth[i];
  PV.ncols=maxd+1; PV.width=PV.height=0;
  for(i=0;i<PLAN.n;i++){ rowpos[i]=(float)i; }
  /* right to left: order each column by where its consumers sit, then stack it */
  for(c=PV.ncols-1;c>=0;c--){
    int ord[PL_MAX], n=0, a, b; float key[PL_MAX], y, total=0;
    for(i=0;i<PLAN.n;i++) if(col[i]==c){ ord[n++]=i; }
    for(a=0;a<n;a++){
      float s=0; int cnt=0;
      for(e=0;e<PV.nedges;e++) if(PV.edge[e].from==ord[a] && col[PV.edge[e].to]>c){ s+=rowpos[PV.edge[e].to]; cnt++; }
      key[a]=cnt? s/cnt : (float)ord[a]*0.001f+100.0f*0; /* unconnected ones keep index order at the end below */
      if(!cnt) key[a]=1000.0f+ord[a];
    }
    for(a=1;a<n;a++){ int o=ord[a]; float k=key[a]; b=a-1; while(b>=0 && key[b]>k){ ord[b+1]=ord[b]; key[b+1]=key[b]; b--; } ord[b+1]=o; key[b+1]=k; }
    for(a=0;a<n;a++) total+=(compact?28.0f:pl_card_h(ord[a],0))+(a?rowgap:0);
    y=-total/2;
    for(a=0;a<n;a++){
      float h=compact?28.0f:pl_card_h(ord[a],0);
      PV.box[ord[a]].x=c*(cw+gap); PV.box[ord[a]].y=y; PV.box[ord[a]].w=cw; PV.box[ord[a]].h=h; PV.box[ord[a]].col=c;
      rowpos[ord[a]]=y+h*0.5f; y+=h+rowgap;
      if(PV.box[ord[a]].y+h>PV.height) PV.height=PV.box[ord[a]].y+h;
    }
  }
  PV.width=PV.ncols*(cw+gap)-gap;
}
