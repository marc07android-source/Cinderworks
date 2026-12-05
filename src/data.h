#ifndef DATA_H
#define DATA_H
/* All game balance lives in data.c. The simulation AND the recipe book read
   these same tables, so the book can never disagree with the machines. */

enum {
  I_NONE, I_COAL, I_RAW_COPPER, I_RAW_IRON, I_WATER, I_SAND, I_CRUDE, I_BAUXITE, I_LOG,
  I_LIQ_COPPER, I_LIQ_IRON, I_COPPER_INGOT, I_IRON_INGOT, I_COPPER_PLATE, I_COPPER_WIRE,
  I_IRON_PLATE, I_IRON_COIL, I_NAILS, I_CHUNK, I_PLANKS, I_CHAIR, I_COKE, I_IRON_POWDER,
  I_IRON_MIX, I_STEEL_INGOT, I_STEEL_PLATE, I_STEEL_ROD, I_GEAR, I_CRANKSHAFT,
  I_NAPHTHA, I_HEAVY_OIL, I_DIESEL, I_PELLETS, I_CASING, I_GEARBOX, I_RUBBER,
  I_CRUSHED_BAUXITE, I_ALUMINA, I_ALUMINA_DUST, I_LIQ_ALU, I_ALU_INGOT, I_TIRE_RIM,
  I_TIRE, I_SILICON, I_MICROCHIP, I_STEAM,
  /* v2. New ids go at the END so old saves keep their meaning. */
  I_DISTILLED, I_HYDROGEN, I_OXYGEN, I_SALT, I_BRINE, I_CHLORINE, I_LYE, I_H2S, I_LIGHT_OIL,
  I_LIQ_SULFUR, I_SULFUR, I_SO2, I_SO3, I_SULFURIC, I_HCL, I_TREATED_IRON, I_TREATED_COPPER,
  I_GUNPOWDER, I_PAPER, I_EXHAUST, I_RESIDUE, I_CONCRETE, I_RAW_URANIUM, I_YELLOWCAKE,
  I_BORAX, I_BORIC, I_ENRICHED, I_DEPLETED, I_FUEL_ROD, I_SPENT_ROD, I_HOT_WATER, I_HP_STEAM,
  /* v3: oil refinery, workshop goods */
  I_HOT_CRUDE, I_CRUDE_DIESEL, I_POOR_DIESEL, I_REF_DIESEL, I_GASOLINE, I_BLACK_DYE, I_TOY,
  I_INS_WIRE, I_ELECTROMAGNET, I_DYNAMITE, I_BOTTLE, I_WATER_BOTTLE, I_FUEL_BOTTLE,
  I_COUNT
};
enum { SH_ORE, SH_INGOT, SH_PLATE, SH_COIL, SH_FLUID, SH_DUST, SH_ROD, SH_GEAR, SH_BOX, SH_LOG };

typedef struct {
  const char *name;
  unsigned int color;
  int shape;
  float value; /* sale price per unit */
  float rp;    /* Research Station II multiplier, 0 = no use */
} ItemDef;

enum {
  B_NONE,
  B_COAL_DRILL, B_COPPER_DRILL, B_IRON_DRILL, B_WATER_PUMP, B_TREE_FARM, B_SAND_QUARRY,
  B_OIL_PUMP, B_BAUXITE_DRILL,
  B_EFURNACE, B_MOLDER, B_PRESS, B_SAWMILL, B_ROLLER, B_SAW_FACTORY, B_GRINDER,
  B_BLAST, B_CRAFT, B_DISTILLERY, B_REACTOR, B_PLASTIC, B_IND_FURNACE,
  B_CRANK, B_SOLAR, B_WIND1, B_COAL_PLANT, B_WIND2, B_BOILER, B_TURBINE, B_GEOTHERMAL,
  B_DIESEL_GEN, B_POLE,
  B_DEPOT, B_HUGE_DEPOT, B_LAB1, B_LAB2, B_SCRUBBER,
  /* v2 */
  B_LIQ_DEPOT, B_DISTILL_PLANT, B_ELECTROLYSIS, B_SALT_WORKS, B_OIL_SEP, B_OXIDATION, B_FIREBOX,
  B_PAPER_MILL, B_BIG_COAL, B_CHIMNEY, B_GAS_FILTER, B_URANIUM_DRILL, B_BORAX_MINE, B_CENTRIFUGE,
  B_RCORE, B_HEATEX, B_MTURBINE, B_CONTROL, B_RUIN,
  /* v3 */
  B_LIQ_BOILER, B_CRUDE_SEP, B_DIESEL_REF, B_FOUNDRY, B_ADV_CRAFT, B_BOTTLER,
  /* sandbox only (research == SANDBOX_ONLY) */
  B_SB_POWER, B_SB_SOURCE, B_SB_VOID,
  B_COUNT
};
/* kinds are also the build menu tabs; only K_POWER changes behaviour */
enum { K_EXTRACTOR, K_FACTORY, K_CHEM, K_POWER, K_NUCLEAR, K_TRADE, K_KINDS };
/* special tools shown in the build menu */
enum { T_PIPE = 100, T_JUNCTION, T_BRIDGE, T_WIRE, T_COPY, T_PASTE, T_ERASE };

typedef struct {
  const char *name;
  int kind, w, h;
  int cost;
  float power;     /* kMF/s drawn while working */
  float gen;       /* kMF/s produced (generators) */
  int fuel;        /* generator fuel item */
  float fuel_time; /* seconds one fuel unit lasts at full output */
  float pollution; /* + emits while working, - scrubs */
  int research;    /* research node needed, -1 = from the start */
  unsigned int color;
  const char *desc;
  int fuel2;        /* second thing a generator burns */
  float fuel2_time;
} MachineDef;

typedef struct { int item, n; } Stack;
typedef struct {
  int machine;
  float time;
  Stack in[3];
  Stack out[2];
} Recipe;

typedef struct {
  const char *name;
  int cost;     /* research points */
  int req;      /* previous node or -1 */
  const char *desc;
  int clean;    /* 0, or pollution must be below this % to research it */
} ResearchDef;

enum { G_PLACED, G_MONEY, G_SOLD, G_RESEARCH };
typedef struct { const char *text; int type, arg, amount, reward; } GoalDef;

extern const ItemDef ITEMS[I_COUNT];
extern const MachineDef MACHINES[B_COUNT];
extern const Recipe RECIPES[];
extern const int NRECIPES;
extern const ResearchDef RESEARCH[];
extern const int NRESEARCH;
#define SANDBOX_ONLY (-2)
enum { RC_ALL, RC_ENERGY, RC_PRODUCTION, RC_CHEM, RC_UTILITY, RC_COUNT };
extern const char *RC_NAMES[RC_COUNT];
extern const unsigned char RES_CAT[];   /* category of each research node */
extern const GoalDef GOALS[];
extern const int NGOALS;
extern const char *KIND_NAMES[K_KINDS];

int is_fluid(int item);
int two_outputs(int machine); /* output face is split top / bottom */
float toxicity(int item);     /* pollution when vented from a chimney */
int machine_has_recipes(int m);

/* ratio planner (used by the recipe book) */
#define PLAN_MAX 48
typedef struct { int recipe; float count; } PlanRow;
typedef struct {
  int n;
  PlanRow row[PLAN_MAX];
  float power, income, pollution;
  int whole; /* smallest target machine count giving whole numbers, 0 = none <= 60 */
} Plan;
int default_recipe(int item);
void plan_build(int recipe, float machines, Plan *p);
#endif
