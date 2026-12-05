# Cinderworks (PSP homebrew, also runs on PC)

A 2D, top-down factory game for PSP modelled on Roblox's Industrialist.
Drill, smelt, shape and assemble, sell by truck, research the next tier.
Unofficial fan-style project; not affiliated with the Industrialist developers.

## Get EBOOT.PBP
**GitHub (nothing to install):** put these files in a new repository, keeping
the folders. `.github` is hidden; if your upload skips it, use *Add file >
Create new file*, name it `.github/workflows/build.yml` and paste the contents
in. Open *Actions*, wait for the build, download the `Cinderworks` artifact and
unzip it.

**Or locally** with PSPDEV (https://pspdev.github.io/) installed: `make`.

## Install
Needs custom firmware (for example ARK-4). Copy `EBOOT.PBP` to
`PSP/GAME/Cinderworks/`. The save (`cinderworks.sav`) sits beside it, so
replace only EBOOT.PBP to keep your factory.

## Controls
| Button | Action |
|---|---|
| D-pad / nub | Move cursor / move fast |
| Cross | Place. Hold + move to lay pipe or a row. Inspect. Hold on a Hand Crank to power |
| Square | Delete (hold + move to clear). Goes to storage; replacing is free |
| Triangle | Build menu (L/R tabs) |
| Circle | Put tool away / inspect |
| R | Turn tool, pipe or machine |
| L tap / L + Up, Down | Copy what is under the cursor / zoom |
| Select | Recipe Book (opens on the machine under the cursor) |
| Start | Research, land, statistics, auto-wire, save |

## Play on PC (Windows, Linux, macOS)
The same game code runs in an SDL2 window, with mouse and keyboard controls. Push to GitHub and the
**Build PC** workflow produces `Cinderworks-Windows` (Cinderworks.exe + SDL2.dll), `Cinderworks-Linux`
and `Cinderworks-macOS`. To build yourself, install SDL2 development files and run `make -f Makefile.pc`.
The save file lives in your user data folder (set `CINDER_PORTABLE=1` to keep it next to the program).
Offline gains work the same way, using the computer clock.

| Input | Action |
|---|---|
| Mouse | The build cursor follows the pointer |
| Left click / drag | Place, inspect, hold on a crank / lay pipe or a row of machines |
| Right click / drag | Delete (in menus: back) |
| Wheel | Zoom at the pointer (menus: scroll). `+` `-` also zoom |
| WASD / arrows (Shift) | Pan the view (faster) |
| Middle drag | Grab and move the view |
| B | Build menu |
| C / V | Copy Zone / Paste Zone tool |
| R | Turn the tool, pipe or machine |
| Q | Copy what is under the pointer |
| E | Put tool away / inspect |
| Tab | Recipe Book (Tab on a recipe pins it) |
| M or Esc | Menu (Esc first cancels a tool, wire or zone) |
| Del / X | Delete at the pointer |
| F11 or Alt+Enter | Fullscreen (window is resizable, pixels stay sharp) |

All on-screen hints show the PC key names automatically. Menus are driven by wheel, click, arrows and Enter
(no hover highlighting). Windows and macOS builds are only produced by the workflow; I could test the Linux
backend headless with the real SDL library, not those two platforms.

## First five minutes
1. Build a Truck Depot and a Coal Drill facing it.
2. Join them with pipe (or put them touching).
3. Add a Wind Turbine I, or a Hand Crank and hold Cross on it.
4. Add a Research Station I; spend points under Start > Research.

## Recipe Book
- **Items:** price, Research Station II multiplier, every recipe that makes it
  (machine, cycle time, power, amounts, rates) and everything that uses it.
- **Machines** (Triangle): cost, size, power, pollution, research, recipes.
- Cross moves into the page; follow any ingredient or machine; Circle goes back.
- **Ratio calculator** (Square): every upstream machine needed, exact and
  rounded counts, power, income and pollution. Left/Right changes the count,
  Square jumps to the smallest whole-number ratio, L/R switches recipe. Deeper
  ingredients use the first recipe listed in the book. Power counts rounded-up
  machines; income assumes no pollution penalty.

## What is in it
77 items and fluids, 55 buildings plus pipes, junctions and bridges, 45
recipes, 19 research unlocks, 16 goals. Chains: copper wire, iron coil, chair,
steel, crankshaft, gearbox, rubber, tire, microchip, diesel.
Power buffers and wired networks, MV poles, day/night solar, wind, coal, steam,
geothermal and diesel; truck depots; two research stations with a soft cap;
pollution that lowers prices, and scrubbers; five plot sizes up to 96x80.

## How close to Industrialist
This is an approximation from public guides and a community recipe list, not a
copy of the game's data.
- **From those sources:** which machine makes what for the main chains; the Iron
  Coil (15:5:1:10:8) and Copper Wire (9:3:1:2:2) ratios; the Research Station
  I and II behaviour; several prices (Coal, Raw Copper, Copper Wire,
  Crankshaft, Gearbox, Plastic Casing and some machine costs); craft time 15 s.
- **Tuned or made up here:** most cycle times, quantities, power figures,
  research costs, other prices, Blast Furnace speed, microchip recipe, and the
  alumina and plastic steps (Plastic Pellets are made in the Plastic Molder).
- **Left out:** HV and logic power, some late-game chemistry, multiplayer.

All balance is in `src/data.c`. The game and the Recipe Book read the same
tables, so changing a recipe updates both.

## Design and tests
Like Ashen Vow: no image files, shapes drawn by the GPU (one small texture for
font and soft light is generated at boot), 16-bit framebuffers, batched
triangles, no depth buffer, fixed pools (700 buildings, 1500 wires). The factory
simulates at 30 Hz; drawing targets 60 fps. Crowded views simplify pipes.

`sh tests/run.sh` (PC, gcc) checks every recipe, simulates both reference
lines, and tests power, research, pipes, saving, button controls and random
input. `sh tools/shots.sh` renders screenshots (needs Pillow). The PC renderer
is a software stand-in for the PSP's GPU.

## Not included yet
Sound and music.


## Version 2 additions

**Offline gains.** On Continue (and after the PSP wakes from sleep) you are paid for the time you were away, up to 12 hours, at the rate of your last ~8 minutes of play (money, research and sold items). Research stops at your soft cap (then 2%). Nothing can melt down or run dry while you are away. Needs a correct PSP clock.

**Coal Power Plant** (4x4, 500 kMF): 1.5 Coal + 2 Distilled Water per second, gives off 3 Exhaust/s. Vent it in a Chimney (pollutes) or clean it in a Gas Filter (Water in, Residue out).

**Liquid Truck Depot** sells fluids. Normal depots now sell solids only.

**Chemistry:** Distillation Plant, Electrolysis Plant, Salt Works, Oil Separator, Oxidation Plant, Industrial Firebox, Paper Mill, with sulfur, sulfuric acid, chlorine, HCl, treated ore, gunpowder, paper and concrete recipes. See the Recipe Book.

**Nuclear:** Uranium Drill, Borax Mine, Centrifuge, Reactor Core, Heat Exchanger, Modular Turbine, Control Room. Build the Control Room and cooling loop first. No coolant = meltdown; seal the Melted Core with 100 Concrete Blocks.

**Pollution:** six levels (Pristine to Critical) change sale prices, solar, wind, research speed, tree farms and truck speed; Microchips stop at 40%; some research needs clean air; weather includes Acid Rain and the Fog Monster. See START > Pollution & Weather.

### What is from the game and what is my own design
The *ideas* (pollution lowers prices and visibility, Fog Monster at extreme pollution, scrubbers better with distilled water, nuclear parts and safety systems) come from public Industrialist guides. I could not load the wiki's exact pollution table, so **all percentages, tier thresholds, weather numbers, the nuclear fuel chain and most recipe amounts/timings are my own balance** (all in `src/data.c` / `src/sim.c`). Tell me the real numbers and I will match them.

Old v1 saves load and are upgraded automatically. Still never run on real PSP hardware or built into an EBOOT here.

### Chemistry realism pass
Recipes follow the real reactions where the game allows: electrolysis of water gives H2 : O2 at 2 : 1; brine gives Cl2 and NaOH (lye); H2 + Cl2 gives HCl (absorbed in distilled water); 2 H2S + O2 gives sulfur (Claus process); S + O2 gives SO2; 2 SO2 + O2 gives 2 SO3; SO3 + water gives sulfuric acid; borax + sulfuric acid gives boric acid; HCl pickles raw ore; paper uses lye pulping plus chlorine bleaching.
Simplifications: Concrete is Sand + Water (no cement or limestone item exists), Gunpowder uses Sulfur + Coal + Water (no saltpeter item), uranium enrichment is one Centrifuge step with sulfuric acid, and amounts are game units, not moles.

### Big structures
Coal Power Plant 6x6, Reactor Core 6x6 (and its Melted Core), Modular Turbine 6x4, Heat Exchanger 4x4, Control Room 4x3, Centrifuge 3x4, Gas Filter 3x3. A full nuclear loop (core, 2 exchangers, 4 turbines, piping) takes roughly 25x25 tiles, so plan your plot.

### Recipe book, zones and pins
- **Used in:** an item page lists every recipe that uses it as a full card (machine, time, power, inputs, outputs). Select a card's "> Product" link to jump to that product's page; Circle goes back.
- **Copy Zone / Paste Zone** (build menu, PIPES tab): X marks one corner, move, X marks the other. It captures every machine, pipe and wire fully inside. Then X pastes at the cursor, as often as you want; R turns it a quarter turn. Anything blocked, locked, or unaffordable is skipped and reported. The copy lives until you quit (it is not saved).
- **Pins:** in the Recipe Book, move onto a recipe card (X, then Up/Down) and press SELECT to pin it (up to 6). Pinned recipes stay on screen while you play. START > Pinned Recipes hides or shows them. Pins are saved.
- In the book, START now closes it and SELECT pins.

## Version 2.2
- **Graphics option** (START > Graphics, saved in `cinderworks.sav.cfg`): *High* is the old look. *Low* drops glows, shadows, smoke, weather particles, ash, vignette, text shadows and machine artwork (plain tinted blocks with a dot for what they make and a status light) and always draws simple pipes. In a 200-machine test field Low draws about 2-4x fewer triangles. High is also cheaper than before: straight pipe runs are one strip, smoke is capped at 14 puffs, far-zoom wires are single lines, and recipe lookups are cached.
- **Erase Zone** (build menu, PIPES tab, next to Copy and Paste): X marks one corner, move, X again deletes every machine, pipe and wire fully inside. All of it goes to storage. A running reactor or a melted core is skipped and counted.
- **Prices:** iron now sells for more than copper at every stage. Raw Iron $7.40 (copper 5.51), Iron Ingot $12 (copper 9), Iron Plate $15 (copper 14), Iron Coil $24 (was 17.5).
- **Offline gains after a full power-off:** the game now reads the PSP's real-time clock directly instead of the C library's `time()`, saves when the power switch or sleep is used (so the timestamp is right), and autosaves every 60 s instead of 150 s. This has not been tested on real hardware. The PSP clock must be set correctly.

## Version 2.3: Planner and more Industrialist recipes
- **Planner** (START > Planner): pick a product and it lays out its whole supply chain as linked cards, raw inputs on the left, the product on the right. Each card shows the recipe, machine, cycle time, power, pollution, a big machine count (and how many whole machines to place) and green input / red output chips with items per second. Links are drawn between a producer's output chip and the consumer's input chip.
  - The target has a count you set; every other step is AUTO and follows what the steps after it need, including spare output. Press X on a card to edit: UP/DOWN +-1, LEFT/RIGHT +-0.1, L/R halve or double, TRIANGLE round up, SQUARE back to automatic.
  - TRIANGLE on a card adds a step (it offers whatever makes a missing input); SQUARE removes one; L/R switch between detailed and compact cards; SELECT opens the recipe book on that item and returns to the plan; START menu: new plan, rebalance, pin recipe, zoom to fit, clear.
  - The bottom strip totals machines, power, pollution, build cost and the value of spare output. Up to 28 steps.
  - The recipe book calculator now has TRIANGLE: "to planner".
  - The plan is saved with the game (save format version 3; old saves still load and upgrade).
- **New machines:** Liquid Boiler, Crude Oil Separator, Diesel Refinery, Foundry, Advanced Assembler, Bottling Plant (with Crude Refining, Foundry and Advanced Assembly research).
- **New items and recipes:** Hot Crude Oil, Crude Diesel, Poor Quality Diesel, Refined Diesel, Gasoline, Black Dye, Toy, Insulated Wire, Electromagnet, Dynamite, Plastic Bottle, Water Bottle, Fuel Bottle.
- **Honest limits:** the quantities, cycle times and power numbers of the new recipes are my own balance, not copied from Industrialist, and the Separator has two outputs (the real game has a third). The planner assumes every producer of an item shares its output with every consumer, and does not model belt or pipe throughput. Like the rest of the PSP build, this has been tested with the host test suite and rendered screenshots only; it has not been compiled for or run on real PSP hardware here.

## Version 2.4: wires
- **No wire slot cap:** machines used to take 3 wires, generators 6 and MV Poles 10. Any machine now takes as many as you need (internal safety stop at 250). The factory-wide pool of 1500 wires is unchanged.
- **Reach rings:** a wire still has a maximum length, now shown instead of guessed. With the Wire Tool, hover a machine for a faint ring and press X for a bright one, with every machine inside the reach outlined (blue = already wired to it). Green is 12 tiles, centre to centre. The dashed amber ring is 16 tiles, the reach to an MV Pole (a pole itself reaches 16 to anything).
- **When building:** holding an MV Pole or any power generator shows its ring on the placement ghost, and for 5 seconds after you place one (when no tool is held). The old fixed 9-tile ring on the pole ghost was wrong and is removed.

- **Menu art:** `ICON0.PNG` and `PIC1.PNG` are now drawn from scratch by `tools/make_cover.py` (skyline at dusk, three machines on a belt, wordmark), with no in-game menu or buttons in them.

## Version 2.5: worlds, sandbox, limits, graphics, lists

- **Zoom and map.** Zoom now goes down to 2 px per tile, and the map is 256 x 256 tiles (it was 96 x 80). Old saves load; their land keeps its coordinates.
- **Medium graphics** (MENU > Graphics: High / Medium / Low). Medium keeps the machine drawings but drops animations and glow. Low is unchanged.
- **World Settings** (MENU): max machines (up to 50000, about 71x the default of 700), max wires (up to 100000, about 66x), offline gains cap and research speed. Raising limits shows a warning about frame rate. You cannot set a limit below what is already built.
- **Worlds.** Up to 8 saved worlds, each with a name and a mode tag (NORMAL or SANDBOX). Title screen > Worlds: X open or create, TRIANGLE rename, SQUARE delete. New Game creates a world in a free slot.
- **Sandbox mode.** Infinite money, all research done, free building, all land. Extra machines on the build menu's SAND tab: **Infinite Power** (1,000,000 kMF/s), **Infinite Source** (press X on it to pick any item) and **Void** (destroys anything fed in, no sale). They are hidden in normal worlds.
- **Recipe book.** L / R now switch between Items and Machines. TRIANGLE cycles the sort: items Default, A-Z, Price high / low, Research use; machines Default, A-Z, Cost low / high, Power use, Power made.
- **Research.** L / R pick a category (All, Energy, Production, Chemistry, Utility), TRIANGLE cycles the sort (Default, A-Z, Cost low / high).
- **Statistics.** Total in-game time (time played plus time credited while away), items sold, machines built, power produced, meltdowns, land owned.
- **Power poles.** Inspect (X) a pole to see power flow: wires that send power in on the left, wires that take it on the right, with totals. The split is computed along the wire tree, so on loops it is an approximation.

### Honest limits
- The PSP build has never been compiled or run on hardware here; everything was checked with the PC test build and the host renderer.
- At the 50000 limit the PC simulates about 15000 idle machines (all the map fits) in 0.5 ms per tick. A PSP is far slower, and the render loops still visit every machine each frame, so huge factories will need Medium or Low graphics and zooming out. Autowire also scans all machines.
