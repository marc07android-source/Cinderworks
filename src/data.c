#include "data.h"
#include <string.h>
#include <math.h>
#define C(r,g,b) (0xff000000u | ((b)<<16) | ((g)<<8) | (r))

const ItemDef ITEMS[I_COUNT] = {
 {"-",0,0,0,0},
 {"Coal",C(70,72,86),SH_ORE,5.2f,0},
 {"Raw Copper",C(214,124,74),SH_ORE,5.51f,0},
 {"Raw Iron",C(168,150,148),SH_ORE,7.4f,0},
 {"Water",C(70,150,235),SH_FLUID,0.1f,0},
 {"Sand",C(222,200,132),SH_DUST,2,0},
 {"Crude Oil",C(66,48,72),SH_FLUID,6,0},
 {"Raw Bauxite",C(176,98,82),SH_ORE,9,0},
 {"Oak Log",C(142,100,58),SH_LOG,7,0},
 {"Liquid Copper",C(255,140,50),SH_FLUID,5,0},
 {"Liquid Iron",C(255,108,70),SH_FLUID,5,0},
 {"Copper Ingot",C(236,146,86),SH_INGOT,9,1.5f},
 {"Iron Ingot",C(190,196,210),SH_INGOT,12,1.0f},
 {"Copper Plate",C(240,160,100),SH_PLATE,14,6},
 {"Copper Wire",C(255,176,96),SH_COIL,7.31f,0},
 {"Iron Plate",C(172,182,200),SH_PLATE,15,1.5f},
 {"Iron Coil",C(150,170,198),SH_COIL,24,4},
 {"Nails",C(206,210,222),SH_ROD,4,0},
 {"Chunk Plank",C(180,130,76),SH_LOG,6,0},
 {"Planks",C(214,166,100),SH_PLATE,5,0},
 {"Chair",C(196,142,84),SH_BOX,420,0},
 {"Coke Fuel",C(104,98,120),SH_ORE,16,9},
 {"Iron Powder",C(154,142,150),SH_DUST,7,0},
 {"Iron Mix",C(140,112,116),SH_DUST,24,0},
 {"Steel Ingot",C(128,170,196),SH_INGOT,62,10},
 {"Steel Plate",C(118,162,190),SH_PLATE,70,12},
 {"Steel Rod",C(146,196,214),SH_ROD,84,0},
 {"Gear",C(160,200,216),SH_GEAR,80,0},
 {"Crankshaft",C(110,210,224),SH_ROD,758,24},
 {"Naphtha",C(222,206,90),SH_FLUID,9,0},
 {"Heavy Oil",C(108,70,46),SH_FLUID,6,0},
 {"Diesel",C(224,164,48),SH_FLUID,22,0},
 {"Plastic Pellets",C(226,230,240),SH_DUST,30,0},
 {"Plastic Casing",C(232,236,246),SH_BOX,145,0},
 {"Gearbox",C(92,226,176),SH_GEAR,2552,40},
 {"Rubber",C(84,84,96),SH_COIL,34,0},
 {"Crushed Bauxite",C(190,112,94),SH_DUST,13,0},
 {"Alumina",C(230,222,214),SH_ORE,30,0},
 {"Alumina Dust",C(240,232,226),SH_DUST,38,0},
 {"Liquid Aluminium",C(205,226,255),SH_FLUID,50,0},
 {"Aluminium Ingot",C(214,230,244),SH_INGOT,96,14},
 {"Tire Rim",C(190,214,236),SH_GEAR,2400,0},
 {"Tire",C(60,62,74),SH_GEAR,5200,30},
 {"Silicon",C(122,132,170),SH_INGOT,26,5},
 {"Microchip",C(72,216,120),SH_BOX,9765,35},
 {"Steam",C(200,220,232),SH_FLUID,0.1f,0},
 {"Distilled Water",C(150,215,255),SH_FLUID,1,0},
 {"Hydrogen",C(240,170,200),SH_FLUID,4,0},
 {"Oxygen",C(170,240,250),SH_FLUID,3,0},
 {"Table Salt",C(244,240,236),SH_DUST,4,0},
 {"Salt Solution",C(190,220,220),SH_FLUID,6,0},
 {"Chlorine",C(190,236,90),SH_FLUID,18,0},
 {"Sodium Hydroxide",C(214,200,240),SH_FLUID,16,0},
 {"Hydrogen Sulfide",C(196,206,92),SH_FLUID,8,0},
 {"Light Oil",C(196,150,80),SH_FLUID,12,0},
 {"Liquid Sulfur",C(240,176,40),SH_FLUID,20,0},
 {"Sulfur",C(250,220,60),SH_ORE,26,3},
 {"Sulfur Dioxide",C(214,214,150),SH_FLUID,24,0},
 {"Sulfur Trioxide",C(230,226,176),SH_FLUID,34,0},
 {"Sulfuric Acid",C(250,238,110),SH_FLUID,55,8},
 {"Hydrochloric Acid",C(150,250,150),SH_FLUID,70,0},
 {"Treated Raw Iron",C(150,190,150),SH_ORE,34,0},
 {"Treated Raw Copper",C(150,206,130),SH_ORE,34,0},
 {"Gunpowder",C(96,92,96),SH_DUST,95,12},
 {"Paper",C(246,244,232),SH_PLATE,38,6},
 {"Exhaust",C(116,104,112),SH_FLUID,0,0},
 {"Residue",C(120,96,72),SH_DUST,0.5f,0},
 {"Concrete Block",C(168,166,160),SH_BOX,18,4},
 {"Raw Uranium",C(120,200,80),SH_ORE,24,0},
 {"Yellowcake",C(236,220,56),SH_DUST,52,0},
 {"Borax",C(220,214,232),SH_ORE,14,0},
 {"Boric Acid",C(206,170,255),SH_FLUID,60,0},
 {"Enriched Uranium",C(120,255,120),SH_INGOT,900,60},
 {"Depleted Uranium",C(110,150,110),SH_INGOT,60,0},
 {"Fuel Rod",C(90,255,160),SH_ROD,2600,0},
 {"Spent Fuel Rod",C(130,140,90),SH_ROD,0,0},
 {"Hot Distilled Water",C(255,150,150),SH_FLUID,1,0},
 {"HP Steam",C(255,225,225),SH_FLUID,1,0},
 {"Hot Crude Oil",C(214,96,52),SH_FLUID,14,0},
 {"Crude Diesel",C(168,128,60),SH_FLUID,22,0},
 {"Poor Quality Diesel",C(196,140,52),SH_FLUID,28,0},
 {"Refined Diesel",C(240,190,70),SH_FLUID,46,0},
 {"Gasoline",C(250,214,110),SH_FLUID,62,0},
 {"Black Dye",C(46,44,56),SH_DUST,18,0},
 {"Toy",C(236,96,110),SH_BOX,170,12},
 {"Insulated Wire",C(220,150,60),SH_COIL,60,5},
 {"Electromagnet",C(120,140,214),SH_GEAR,420,18},
 {"Dynamite",C(214,70,60),SH_ROD,330,15},
 {"Plastic Bottle",C(190,214,236),SH_BOX,20,0},
 {"Water Bottle",C(110,170,250),SH_BOX,55,6},
 {"Fuel Bottle",C(250,200,70),SH_BOX,260,20},
};

int is_fluid(int i){ return ITEMS[i].shape==SH_FLUID; }
int two_outputs(int m){
  int r; for(r=0;r<NRECIPES;r++) if(RECIPES[r].machine==m && RECIPES[r].out[1].item) return 1;
  return 0;
}
float toxicity(int i){
  switch(i){
    case I_EXHAUST: return 1.0f;
    case I_H2S: case I_SO2: case I_SO3: case I_CHLORINE: return 1.2f;
    case I_NAPHTHA: case I_HEAVY_OIL: case I_CRUDE: case I_LIGHT_OIL: case I_DIESEL:
    case I_HOT_CRUDE: case I_CRUDE_DIESEL: case I_POOR_DIESEL: case I_REF_DIESEL: case I_GASOLINE:
    case I_SULFURIC: case I_HCL: case I_LIQ_SULFUR: case I_BORIC: case I_BRINE: case I_LYE: return 0.7f;
    default: return 0; /* water, steam, hydrogen, oxygen are harmless */
  }
}

const char *KIND_NAMES[K_KINDS]={"DIG","MAKE","CHEM","POWER","NUKE","TRADE"};

/* research node ids = index in RESEARCH[] */
enum { R_COPPER, R_COAL, R_IRON, R_LAB2, R_POLE, R_WIND2, R_WOOD, R_GRIND, R_CRAFT, R_STEEL,
       R_SCRUB, R_STEAM, R_GEO, R_HDEPOT, R_OIL, R_PLASTIC, R_ALU, R_SILICON, R_DIESEL,
       R_LIQUID, R_CHEM, R_SULFUR, R_COALPP, R_FILTER, R_PAPER, R_URANIUM, R_NUCLEAR,
       R_REFINE, R_FOUNDRY, R_ADV };

const ResearchDef RESEARCH[] = {
 {"Copper Processing",120,-1,"Electric Furnace, Ingot Molder, Press, Roller"},
 {"Compact Coal Power",180,-1,"Compact Coal Power Plant"},
 {"Iron Processing",350,R_COPPER,"Iron Drill and Sawmill"},
 {"Research Station II",750,R_COPPER,"Turns items into research points"},
 {"MV Poles",1000,R_COAL,"Power poles that join many machines"},
 {"Wind Turbine II",900,R_COAL,"Stronger clean power"},
 {"Forestry",1600,R_IRON,"Water Pump, Tree Farm, Saw Factory"},
 {"Grinding",2500,R_IRON,"Grinder and Blast Furnace"},
 {"Craft Assembler",4000,R_IRON,"Two-part products: Chair and more"},
 {"Steel",15000,R_GRIND,"Steel ingots, plates, rods, gears, crankshafts"},
 {"Scrubbers",3000,R_WOOD,"Water-fed pollution scrubber"},
 {"Steam Power",6000,R_WOOD,"Boiler and Steam Turbine"},
 {"Geothermal",5000,R_WIND2,"Clean, steady 130k generator"},
 {"Huge Truck Depot",2000,R_IRON,"Bigger, faster exports"},
 {"Oil Refining",20000,R_STEEL,"Oil Pump, Distillery, Chemical Reactor"},
 {"Plastics",25000,R_OIL,"Plastic Casing and Gearbox"},
 {"Aluminium",35000,R_STEEL,"Bauxite chain, Tire Rim, Tire"},
 {"Microchips",50000,R_ALU,"Sand Quarry, Silicon, Microchip (clean-room tech)",25},
 {"Diesel Power",40000,R_OIL,"Diesel and the Diesel Generator"},
 {"Liquid Trucks",1500,R_IRON,"Liquid Truck Depot: tankers that sell fluids"},
 {"Basic Chemistry",8000,R_WOOD,"Distilled water, electrolysis, salt, concrete"},
 {"Sulfur Chemistry",18000,R_CHEM,"Oil Separator to Sulfuric Acid, acid-treated ore, gunpowder"},
 {"Coal Power",9000,R_CHEM,"500k Coal Power Plant and Chimney"},
 {"Gas Filtering",12000,R_COALPP,"Gas Filter cleans exhaust"},
 {"Paper Making",6000,R_CHEM,"Paper Mill"},
 {"Uranium Processing",45000,R_SULFUR,"Uranium, centrifuge, fuel rods, boric acid",35},
 {"Nuclear Power",70000,R_URANIUM,"Reactor Core, Heat Exchanger, Modular Turbine, Control Room",35},
 {"Crude Refining",30000,R_OIL,"Liquid Boiler, Crude Oil Separator, Diesel Refinery"},
 {"Foundry",20000,R_STEEL,"Foundry: ore and Coke straight to ingots"},
 {"Advanced Assembly",40000,R_PLASTIC,"Advanced Assembler and Bottling Plant"},
};
const int NRESEARCH = sizeof(RESEARCH)/sizeof(RESEARCH[0]);
const char *RC_NAMES[RC_COUNT]={"All","Energy","Production","Chemistry","Utility"};
const unsigned char RES_CAT[]={
 /* COPPER */ RC_PRODUCTION, /* COAL */ RC_ENERGY, /* IRON */ RC_PRODUCTION, /* LAB2 */ RC_UTILITY, /* POLE */ RC_ENERGY,
 /* WIND2 */ RC_ENERGY, /* WOOD */ RC_PRODUCTION, /* GRIND */ RC_PRODUCTION, /* CRAFT */ RC_PRODUCTION, /* STEEL */ RC_PRODUCTION,
 /* SCRUB */ RC_UTILITY, /* STEAM */ RC_ENERGY, /* GEO */ RC_ENERGY, /* HDEPOT */ RC_UTILITY, /* OIL */ RC_CHEM,
 /* PLASTIC */ RC_CHEM, /* ALU */ RC_PRODUCTION, /* SILICON */ RC_PRODUCTION, /* DIESEL */ RC_ENERGY,
 /* LIQUID */ RC_UTILITY, /* CHEM */ RC_CHEM, /* SULFUR */ RC_CHEM, /* COALPP */ RC_ENERGY, /* FILTER */ RC_UTILITY,
 /* PAPER */ RC_CHEM, /* URANIUM */ RC_ENERGY, /* NUCLEAR */ RC_ENERGY, /* REFINE */ RC_CHEM, /* FOUNDRY */ RC_PRODUCTION, /* ADV */ RC_PRODUCTION };

const MachineDef MACHINES[B_COUNT] = {
 {"-",0,0,0,0,0,0,0,0,0,-1,0,""},
 /* name, kind, w,h, cost, power, gen, fuel, fueltime, pollution, research, colour */
 {"Coal Drill",K_EXTRACTOR,2,2,50,1.95f,0,0,0,0.15f,-1,C(96,100,126),"Digs 1 Coal every 4 s. Needs no deposit."},
 {"Copper Drill",K_EXTRACTOR,2,2,120,1.2f,0,0,0,0.1f,-1,C(180,104,70),"Digs 1 Raw Copper every 6 s."},
 {"Iron Drill",K_EXTRACTOR,2,2,350,1.5f,0,0,0,0.1f,R_IRON,C(134,126,142),"Digs 1 Raw Iron every 6 s."},
 {"Water Pump",K_EXTRACTOR,2,2,400,2,0,0,0,0,R_WOOD,C(66,122,176),"Pumps 2 Water per second."},
 {"Tree Farm",K_EXTRACTOR,3,3,1500,3,0,0,0,-0.2f,R_WOOD,C(76,132,84),"Feed Water, harvest Oak Logs."},
 {"Sand Quarry",K_EXTRACTOR,2,2,2500,4,0,0,0,0.3f,R_SILICON,C(172,150,98),"Digs Sand."},
 {"Oil Pump",K_EXTRACTOR,2,2,12000,12,0,0,0,0.8f,R_OIL,C(104,82,112),"Pumps Crude Oil."},
 {"Bauxite Drill",K_EXTRACTOR,2,2,6000,8,0,0,0,0.4f,R_ALU,C(158,88,76),"Digs Raw Bauxite."},
 {"Electric Furnace",K_FACTORY,2,2,300,3,0,0,0,0.3f,R_COPPER,C(176,88,66),"Melts raw ore into liquid metal."},
 {"Ingot Molder",K_FACTORY,2,2,250,1.5f,0,0,0,0,R_COPPER,C(128,106,148),"Casts liquid metal into ingots."},
 {"Press",K_FACTORY,2,2,300,1,0,0,0,0,R_COPPER,C(88,112,158),"Presses ingots into plates, 1 : 1."},
 {"Sawmill",K_FACTORY,2,2,500,1,0,0,0,0,R_IRON,C(150,122,86),"Cuts 1 Iron Ingot into 4 Iron Plates."},
 {"Roller",K_FACTORY,2,2,411,0.75f,0,0,0,0,R_COPPER,C(82,132,136),"Rolls wire, coil, nails, rods, gears."},
 {"Saw Factory",K_FACTORY,2,2,900,3,0,0,0,0,R_WOOD,C(130,104,70),"Cuts Oak Logs into Chunk Planks."},
 {"Grinder",K_FACTORY,3,2,10000,33,0,0,0,1,R_GRIND,C(132,112,100),"Grinds solids into powder."},
 {"Blast Furnace",K_FACTORY,3,3,60000,15,0,0,0,4,R_GRIND,C(162,74,62),"Coke, Iron Mix, Steel, Alumina, Silicon."},
 {"Craft Assembler",K_FACTORY,3,2,1000,4,0,0,0,0,R_CRAFT,C(78,118,152),"Joins two parts into one product."},
 {"Distillery",K_CHEM,3,2,45000,30,0,0,0,3,R_OIL,C(122,104,66),"Splits Crude: top Naphtha, bottom Heavy Oil."},
 {"Chemical Reactor",K_CHEM,2,2,30000,20,0,0,0,2,R_OIL,C(76,138,110),"Mixes fluids into new materials."},
 {"Plastic Molder",K_CHEM,2,2,18000,10,0,0,0,0.5f,R_PLASTIC,C(150,156,180),"Naphtha into pellets, pellets into casings."},
 {"Industrial Furnace",K_FACTORY,3,3,80000,60,0,0,0,1,R_ALU,C(140,96,120),"Smelts Alumina Dust."},
 {"Hand Crank",K_POWER,2,2,100,0,8,0,0,0,-1,C(176,140,80),"Hold X on it to make power."},
 {"Solar Panel",K_POWER,2,2,90,0,1.2f,0,0,0,-1,C(54,84,150),"Free power in daylight only."},
 {"Wind Turbine I",K_POWER,2,2,250,0,3,0,0,0,-1,C(150,170,186),"Clean power. Output follows the wind."},
 {"Compact Coal Plant",K_POWER,3,3,900,0,60,I_COAL,4.0f/3,5,R_COAL,C(112,92,92),"Burns 0.75 Coal/s (3 drills). Starts charged."},
 {"Wind Turbine II",K_POWER,3,3,2500,0,14,0,0,0,R_WIND2,C(186,206,222),"Large clean turbine."},
 {"Boiler",K_FACTORY,3,2,8000,0,0,0,0,3,R_STEAM,C(150,98,70),"Coal + Water into Steam. Needs no power."},
 {"Steam Turbine",K_POWER,3,2,15000,0,150,I_STEAM,0.5f,0,R_STEAM,C(92,140,170),"Turns 2 Steam/s into 150k."},
 {"Geothermal Plant",K_POWER,3,3,6726,0,130,0,0,0,R_GEO,C(170,100,80),"Steady clean power."},
 {"Diesel Generator",K_POWER,3,2,90000,0,400,I_DIESEL,2,5,R_DIESEL,C(180,132,54),"Burns 0.5 Diesel/s."},
 {"MV Pole",K_POWER,1,1,60,0,0,0,0,0,R_POLE,C(200,184,120),"Joins up to 10 wires. Auto-wires nearby."},
 {"Truck Depot",K_TRADE,3,3,200,0,0,0,0,0,-1,C(88,132,92),"Sells anything. Accepts from any side."},
 {"Huge Truck Depot",K_TRADE,4,4,3200,0,0,0,0,0,R_HDEPOT,C(70,144,112),"Large export hub."},
 {"Research Station I",K_TRADE,2,2,75,1,0,0,0,0,-1,C(78,102,168),"Slow research. Soft cap 200 RP each."},
 {"Research Station II",K_TRADE,3,3,5000,12,0,0,0,0,R_LAB2,C(104,86,180),"Eats 0.5 items/s. RP x item multiplier."},
 {"Scrubber",K_TRADE,2,2,4000,10,0,0,0,-6,R_SCRUB,C(90,160,150),"1 Water/s: -6%. Distilled Water: -16%. Leaves Residue."},
 {"Liquid Truck Depot",K_TRADE,3,3,600,0,0,0,0,0,R_LIQUID,C(64,118,160),"Tanker trucks sell fluids. Accepts from any side."},
 {"Distillation Plant",K_CHEM,2,2,6000,8,0,0,0,0.3f,R_CHEM,C(96,156,190),"Atmospheric distillation of water."},
 {"Electrolysis Plant",K_CHEM,3,2,14000,25,0,0,0,0.3f,R_CHEM,C(110,120,186),"Splits fluids with power. Two outputs."},
 {"Salt Works",K_EXTRACTOR,2,2,3000,4,0,0,0,0.1f,R_CHEM,C(180,176,180),"Digs Table Salt."},
 {"Oil Separator",K_CHEM,3,2,50000,25,0,0,0,3,R_SULFUR,C(130,112,70),"Steam + Crude: top Sulfide gas, bottom Light Oil."},
 {"Oxidation Plant",K_CHEM,2,2,25000,15,0,0,0,1.5f,R_SULFUR,C(160,140,80),"Reacts gases with Oxygen."},
 {"Industrial Firebox",K_CHEM,2,2,20000,5,0,0,0,3,R_SULFUR,C(170,96,50),"Burns Liquid Sulfur into Sulfur Dioxide."},
 {"Paper Mill",K_CHEM,3,2,15000,12,0,0,0,2,R_PAPER,C(136,160,130),"Oak Log + Chlorine into Paper."},
 {"Coal Power Plant",K_POWER,6,6,120000,0,500,I_COAL,2.0f/3,0,R_COALPP,C(96,84,90),"Burns 1.5 Coal + 2 Distilled/s. Pipe its Exhaust away.",I_DISTILLED,0.5f},
 {"Chimney",K_CHEM,2,2,2000,0,0,0,0,0,R_COALPP,C(124,100,96),"Vents any fluid, 6/s. Dirty gases pollute heavily."},
 {"Gas Filter",K_CHEM,3,3,30000,20,0,0,0,3,R_FILTER,C(90,140,120),"Cleans 3 Exhaust/s with Water. Leaves Residue."},
 {"Uranium Drill",K_NUCLEAR,2,2,40000,20,0,0,0,0.8f,R_URANIUM,C(88,140,70),"Digs Raw Uranium."},
 {"Borax Mine",K_EXTRACTOR,2,2,8000,6,0,0,0,0.3f,R_URANIUM,C(150,140,170),"Digs Borax."},
 {"Centrifuge",K_NUCLEAR,3,4,75000,40,0,0,0,0.5f,R_URANIUM,C(90,150,130),"Enriches uranium. Top: enriched, bottom: depleted."},
 {"Reactor Core",K_NUCLEAR,6,6,250000,0,0,0,0,0,R_NUCLEAR,C(106,124,130),"Heats Distilled Water. WILL MELT DOWN without coolant. Starts shut down."},
 {"Heat Exchanger",K_NUCLEAR,4,4,40000,0,0,0,0,0,R_NUCLEAR,C(150,110,110),"Top: HP Steam. Bottom: cooled water (spare is vented). Pipe both inputs separately."},
 {"Modular Turbine",K_POWER,6,4,60000,0,1500,I_HP_STEAM,0.5f,0,R_NUCLEAR,C(106,150,180),"2 HP Steam/s into 1500k. Always draws steam."},
 {"Control Room",K_NUCLEAR,4,3,80000,5,0,0,0,0,R_NUCLEAR,C(90,96,128),"Powered and wired to a reactor, it SCRAMs at 80% heat."},
 {"Melted Core",K_NUCLEAR,6,6,0,0,0,0,0,0,R_NUCLEAR,C(70,66,54),"Radiation! Pipe in 100 Concrete Blocks to seal it."},
 {"Liquid Boiler",K_CHEM,2,2,60000,12,0,0,0,1,R_REFINE,C(200,100,60),"Heats Crude Oil into Hot Crude Oil."},
 {"Crude Oil Separator",K_CHEM,3,3,90000,18,0,0,0,3,R_REFINE,C(150,112,64),"Hot Crude: top Crude Diesel, bottom Gasoline."},
 {"Diesel Refinery",K_CHEM,3,2,70000,11,0,0,0,2,R_REFINE,C(168,128,56),"Upgrades diesel one grade per pass. Leaves a little Residue."},
 {"Foundry",K_FACTORY,3,3,55000,20,0,0,0,4,R_FOUNDRY,C(150,70,50),"Raw ore + Coke straight into ingots."},
 {"Advanced Assembler",K_FACTORY,3,3,120000,25,0,0,0,0,R_ADV,C(70,100,170),"Electromagnets, dynamite and other late products."},
 {"Bottling Plant",K_FACTORY,3,2,40000,8,0,0,0,0,R_ADV,C(110,170,200),"Molds Plastic Bottles from Pellets and fills them with water or refined diesel."}, {"Infinite Power",K_POWER,2,2,0,0,1000000,0,0,0,SANDBOX_ONLY,C(255,214,90),"Sandbox: endless power for every machine wired to it."},
 {"Infinite Source",K_EXTRACTOR,2,2,0,0,0,0,0,0,SANDBOX_ONLY,C(110,226,200),"Sandbox: endless supply of any item. Press X on it to choose which."},
 {"Void",K_TRADE,2,2,0,0,0,0,0,0,SANDBOX_ONLY,C(70,44,96),"Sandbox: destroys whatever is fed into it. No sale."},
};

#define R1(m,t,a,an,o,on) {m,t,{{a,an}},{{o,on}}}
#define R2(m,t,a,an,b,bn,o,on) {m,t,{{a,an},{b,bn}},{{o,on}}}
/* The FIRST recipe listed for an item is the one the ratio planner uses. */
const Recipe RECIPES[] = {
 {B_COAL_DRILL,4,{{0,0}},{{I_COAL,1}}},
 {B_COPPER_DRILL,6,{{0,0}},{{I_RAW_COPPER,1}}},
 {B_IRON_DRILL,6,{{0,0}},{{I_RAW_IRON,1}}},
 {B_WATER_PUMP,2,{{0,0}},{{I_WATER,4}}},
 R1(B_TREE_FARM,8,I_WATER,4,I_LOG,2),
 {B_SAND_QUARRY,4,{{0,0}},{{I_SAND,2}}},
 {B_OIL_PUMP,2,{{0,0}},{{I_CRUDE,2}}},
 {B_BAUXITE_DRILL,4,{{0,0}},{{I_BAUXITE,2}}},
 R1(B_EFURNACE,2,I_RAW_COPPER,1,I_LIQ_COPPER,1),
 R1(B_EFURNACE,2,I_RAW_IRON,1,I_LIQ_IRON,1),
 R1(B_MOLDER,2,I_LIQ_COPPER,5,I_COPPER_INGOT,5),
 R1(B_MOLDER,2,I_LIQ_IRON,5,I_IRON_INGOT,5),
 R1(B_MOLDER,2,I_LIQ_ALU,2,I_ALU_INGOT,2),
 R1(B_PRESS,4,I_COPPER_INGOT,3,I_COPPER_PLATE,3),
 R1(B_SAWMILL,4,I_IRON_INGOT,1,I_IRON_PLATE,4),
 R1(B_PRESS,4,I_IRON_INGOT,3,I_IRON_PLATE,3),
 R1(B_PRESS,4,I_STEEL_INGOT,2,I_STEEL_PLATE,2),
 R1(B_ROLLER,4,I_COPPER_PLATE,3,I_COPPER_WIRE,18),
 R1(B_ROLLER,4,I_IRON_PLATE,5,I_IRON_COIL,5),
 R1(B_ROLLER,4,I_IRON_INGOT,1,I_NAILS,5),
 R1(B_ROLLER,8,I_STEEL_INGOT,2,I_STEEL_ROD,2),
 R1(B_ROLLER,4,I_STEEL_PLATE,2,I_GEAR,2),
 R1(B_SAW_FACTORY,4,I_LOG,2,I_CHUNK,2),
 R1(B_SAWMILL,4,I_CHUNK,1,I_PLANKS,4),
 R1(B_GRINDER,12,I_RAW_IRON,16,I_IRON_POWDER,12),
 R1(B_GRINDER,12,I_ALUMINA,6,I_ALUMINA_DUST,6),
 R1(B_GRINDER,12,I_BAUXITE,12,I_CRUSHED_BAUXITE,12),
 R2(B_BLAST,2,I_COAL,2,I_LOG,2,I_COKE,2),
 R2(B_BLAST,2,I_COAL,2,I_IRON_POWDER,4,I_IRON_MIX,4),
 R2(B_BLAST,3,I_COKE,2,I_IRON_MIX,4,I_STEEL_INGOT,4),
 R2(B_BLAST,3,I_COKE,4,I_CRUSHED_BAUXITE,6,I_ALUMINA,6),
 R2(B_BLAST,2,I_COKE,2,I_SAND,4,I_SILICON,2),
 R2(B_CRAFT,15,I_STEEL_ROD,2,I_GEAR,4,I_CRANKSHAFT,1),
 R2(B_CRAFT,15,I_PLANKS,12,I_NAILS,20,I_CHAIR,1),
 R2(B_CRAFT,15,I_CRANKSHAFT,1,I_CASING,2,I_GEARBOX,1),
 R2(B_CRAFT,15,I_ALU_INGOT,2,I_STEEL_INGOT,4,I_TIRE_RIM,1),
 R2(B_CRAFT,15,I_TIRE_RIM,1,I_RUBBER,4,I_TIRE,1),
 R2(B_CRAFT,15,I_SILICON,4,I_COPPER_WIRE,20,I_MICROCHIP,1),
 {B_DISTILLERY,4,{{I_CRUDE,4}},{{I_NAPHTHA,2},{I_HEAVY_OIL,2}}},
 R1(B_PLASTIC,6,I_NAPHTHA,3,I_PELLETS,2),
 R2(B_REACTOR,6,I_NAPHTHA,3,I_HEAVY_OIL,3,I_RUBBER,4),
 R2(B_REACTOR,4,I_HEAVY_OIL,2,I_WATER,2,I_DIESEL,2),
 R1(B_PLASTIC,6,I_PELLETS,2,I_CASING,1),
 R1(B_IND_FURNACE,5,I_ALUMINA_DUST,2,I_LIQ_ALU,2),
 R2(B_BOILER,4,I_COAL,1,I_WATER,8,I_STEAM,8),
 /* chemistry */
 R1(B_DISTILL_PLANT,2,I_WATER,8,I_DISTILLED,8),
 {B_ELECTROLYSIS,3,{{I_WATER,6}},{{I_HYDROGEN,4},{I_OXYGEN,2}}},
 {B_ELECTROLYSIS,2,{{I_BRINE,4}},{{I_CHLORINE,2},{I_LYE,2}}},
 {B_SALT_WORKS,4,{{0,0}},{{I_SALT,2}}},
 R2(B_REACTOR,4,I_SALT,2,I_WATER,4,I_BRINE,4),
 {B_OIL_SEP,4,{{I_STEAM,4},{I_CRUDE,4}},{{I_H2S,2},{I_LIGHT_OIL,2}}},
 R1(B_DISTILLERY,4,I_LIGHT_OIL,3,I_DIESEL,2),
 R2(B_OXIDATION,4,I_H2S,2,I_OXYGEN,1,I_LIQ_SULFUR,2),
 R2(B_FIREBOX,4,I_LIQ_SULFUR,2,I_OXYGEN,2,I_SO2,2),
 R2(B_OXIDATION,4,I_SO2,2,I_OXYGEN,1,I_SO3,2),
 R2(B_REACTOR,4,I_SO3,2,I_WATER,2,I_SULFURIC,2),
 R1(B_MOLDER,2,I_LIQ_SULFUR,2,I_SULFUR,2),
 {B_REACTOR,6,{{I_CHLORINE,2},{I_HYDROGEN,2},{I_DISTILLED,2}},{{I_HCL,4}}},
 R2(B_REACTOR,4,I_RAW_IRON,2,I_HCL,2,I_TREATED_IRON,2),
 R2(B_REACTOR,4,I_RAW_COPPER,2,I_HCL,2,I_TREATED_COPPER,2),
 R1(B_EFURNACE,2,I_TREATED_IRON,1,I_LIQ_IRON,2),
 R1(B_EFURNACE,2,I_TREATED_COPPER,1,I_LIQ_COPPER,2),
 {B_REACTOR,6,{{I_WATER,2},{I_SULFUR,2},{I_COAL,2}},{{I_GUNPOWDER,2}}},
 {B_PAPER_MILL,6,{{I_LOG,2},{I_LYE,2},{I_CHLORINE,1}},{{I_PAPER,4}}},
 R2(B_CRAFT,6,I_SAND,4,I_WATER,4,I_CONCRETE,4),
 R2(B_GAS_FILTER,2,I_EXHAUST,6,I_WATER,2,I_RESIDUE,1),
 /* nuclear */
 {B_URANIUM_DRILL,4,{{0,0}},{{I_RAW_URANIUM,1}}},
 {B_BORAX_MINE,4,{{0,0}},{{I_BORAX,2}}},
 R1(B_GRINDER,12,I_RAW_URANIUM,6,I_YELLOWCAKE,6),
 {B_CENTRIFUGE,10,{{I_YELLOWCAKE,5},{I_SULFURIC,2}},{{I_ENRICHED,1},{I_DEPLETED,4}}},
 {B_CENTRIFUGE,20,{{I_SPENT_ROD,1}},{{I_ENRICHED,1},{I_DEPLETED,1}}},
 R2(B_CRAFT,15,I_ENRICHED,2,I_STEEL_PLATE,2,I_FUEL_ROD,1),
 R2(B_REACTOR,4,I_BORAX,2,I_SULFURIC,2,I_BORIC,4),
 {B_RCORE,40,{{I_FUEL_ROD,1},{I_DISTILLED,320}},{{I_HOT_WATER,320},{I_SPENT_ROD,1}}},
 {B_HEATEX,2,{{I_HOT_WATER,8},{I_DISTILLED,8}},{{I_HP_STEAM,8},{I_DISTILLED,8}}},
 /* v3: crude refining, in the order the oil flows */
 R1(B_LIQ_BOILER,2,I_CRUDE,8,I_HOT_CRUDE,8),
 {B_CRUDE_SEP,2,{{I_HOT_CRUDE,8}},{{I_CRUDE_DIESEL,4},{I_GASOLINE,2}}},
 {B_DIESEL_REF,3,{{I_CRUDE_DIESEL,5}},{{I_POOR_DIESEL,4},{I_RESIDUE,1}}},
 {B_DIESEL_REF,3,{{I_POOR_DIESEL,4}},{{I_DIESEL,3},{I_RESIDUE,1}}},
 {B_DIESEL_REF,3,{{I_DIESEL,4}},{{I_REF_DIESEL,3},{I_RESIDUE,1}}},
 {B_DIESEL_REF,3,{{I_REF_DIESEL,4}},{{I_GASOLINE,3},{I_RESIDUE,1}}},
 R2(B_FOUNDRY,4,I_RAW_COPPER,2,I_COKE,1,I_COPPER_INGOT,2),
 R2(B_FOUNDRY,4,I_RAW_IRON,2,I_COKE,1,I_IRON_INGOT,2),
 R1(B_GRINDER,4,I_COAL,2,I_BLACK_DYE,2),
 R2(B_CRAFT,15,I_BLACK_DYE,2,I_PLANKS,4,I_TOY,1),
 R2(B_CRAFT,8,I_RUBBER,1,I_COPPER_WIRE,6,I_INS_WIRE,4),
 R2(B_ADV_CRAFT,12,I_INS_WIRE,4,I_STEEL_ROD,2,I_ELECTROMAGNET,1),
 R2(B_ADV_CRAFT,10,I_GUNPOWDER,2,I_PAPER,2,I_DYNAMITE,2),
 R1(B_BOTTLER,4,I_PELLETS,1,I_BOTTLE,2),
 R2(B_BOTTLER,4,I_WATER,4,I_BOTTLE,4,I_WATER_BOTTLE,4),
 R2(B_BOTTLER,4,I_REF_DIESEL,4,I_BOTTLE,4,I_FUEL_BOTTLE,4),
};
const int NRECIPES = sizeof(RECIPES)/sizeof(RECIPES[0]);

const GoalDef GOALS[] = {
 {"Place a Coal Drill",G_PLACED,B_COAL_DRILL,1,50},
 {"Place a Truck Depot",G_PLACED,B_DEPOT,1,50},
 {"Power the drill and sell 10 Coal",G_SOLD,I_COAL,10,150},
 {"Place a Research Station I",G_PLACED,B_LAB1,1,100},
 {"Research Copper Processing",G_RESEARCH,R_COPPER,1,400},
 {"Sell 100 Copper Wire",G_SOLD,I_COPPER_WIRE,100,800},
 {"Research Compact Coal Power",G_RESEARCH,R_COAL,1,500},
 {"Research Research Station II",G_RESEARCH,R_LAB2,1,2000},
 {"Sell 500 Iron Coil",G_SOLD,I_IRON_COIL,500,5000},
 {"Unlock the Craft Assembler",G_RESEARCH,R_CRAFT,1,4000},
 {"Earn $100,000 total",G_MONEY,0,100000,10000},
 {"Research Steel",G_RESEARCH,R_STEEL,1,20000},
 {"Sell 20 Crankshafts",G_SOLD,I_CRANKSHAFT,20,30000},
 {"Sell 20 Gearboxes",G_SOLD,I_GEARBOX,20,100000},
 {"Sell 100 Microchips",G_SOLD,I_MICROCHIP,100,500000},
 {"Earn $10,000,000 total",G_MONEY,0,10000000,1000000},
 {"Sell 200 Sulfuric Acid by tanker",G_SOLD,I_SULFURIC,200,100000},
 {"Build a Coal Power Plant",G_PLACED,B_BIG_COAL,1,50000},
 {"Build a Reactor Core",G_PLACED,B_RCORE,1,250000},
 {"Earn $100,000,000 total",G_MONEY,0,100000000,10000000},
};
const int NGOALS = sizeof(GOALS)/sizeof(GOALS[0]);

int machine_has_recipes(int m){
  int i; for(i=0;i<NRECIPES;i++) if(RECIPES[i].machine==m) return 1; return 0;
}
int default_recipe(int item){
  int i,o; for(i=0;i<NRECIPES;i++) for(o=0;o<2;o++) if(RECIPES[i].out[o].item==item && item) return i;
  return -1;
}

/* Demand propagation: repeat until stable so shared ingredients are summed.
   A two-output recipe runs enough machines for its most wanted output. */
void plan_build(int recipe, float machines, Plan *p){
  float need[I_COUNT], cnt[128];
  int pass, r, k, i;
  memset(cnt,0,sizeof(cnt));
  cnt[recipe]=machines;
  for(pass=0;pass<40;pass++){
    memset(need,0,sizeof(need));
    for(r=0;r<NRECIPES;r++) if(cnt[r]>0)
      for(k=0;k<3;k++) if(RECIPES[r].in[k].item)
        need[RECIPES[r].in[k].item]+=cnt[r]*RECIPES[r].in[k].n/RECIPES[r].time;
    for(r=0;r<NRECIPES;r++) if(r!=recipe) cnt[r]=0;
    for(i=1;i<I_COUNT;i++) if(need[i]>0){
      int d=default_recipe(i), o;
      if(d<0||d==recipe) continue;
      for(o=0;o<2;o++) if(RECIPES[d].out[o].item==i){
        float c=need[i]*RECIPES[d].time/RECIPES[d].out[o].n;
        if(c>cnt[d]) cnt[d]=c;
      }
    }
  }
  memset(p,0,sizeof(*p));
  /* target first, then suppliers from the end of the table back to the drills */
  p->row[p->n].recipe=recipe; p->row[p->n++].count=machines;
  for(r=NRECIPES-1;r>=0;r--) if(r!=recipe && cnt[r]>1e-5f && p->n<PLAN_MAX){
    p->row[p->n].recipe=r; p->row[p->n++].count=cnt[r];
  }
  for(i=0;i<p->n;i++){
    const MachineDef *m=&MACHINES[RECIPES[p->row[i].recipe].machine];
    float whole=ceilf(p->row[i].count-0.001f);
    p->power+=m->power*whole;
    if(m->pollution>0) p->pollution+=m->pollution*whole;
  }
  for(k=0;k<2;k++) if(RECIPES[recipe].out[k].item)
    p->income+=machines*RECIPES[recipe].out[k].n/RECIPES[recipe].time*ITEMS[RECIPES[recipe].out[k].item].value;
  p->whole=0;
  {
    int t;
    for(t=1;t<=60 && !p->whole;t++){
      int ok=1;
      for(i=0;i<p->n;i++){
        float c=p->row[i].count/machines*t;
        if(fabsf(c-floorf(c+0.5f))>0.004f){ok=0;break;}
      }
      if(ok) p->whole=t;
    }
  }
}
