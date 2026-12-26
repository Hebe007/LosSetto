# Offroad terrain rework (design)

Talked through with the user on 2026-11-28 (approach 2 chosen, with their additions: smoother paths, the bridge and
interior glitches, a backup).

## Intent
Offroad should feel like what it is. Almost all of GTA's offroad is sand paths; nobody can see the ground in AC, so
they should drive like gravel: gravel is more drivable on ordinary tyres than sand. Loose enough that a rally car
(the user drove the Quattro) can be held in a slide - a rally feel - while road cars get slippery but stay
manageable; slicks (F1 cars) may be awful, which is fair. Grass should feel like grass. Today offroad is too grippy:
the Quattro can be floored through corners without the rear stepping out, and road cars slide only a little.

Two things on the same rebuild: GTA's paths are exactly as rough as GTA's collision, which is hard on most cars, so
the sharpest small edges should be rounded off (without the GTA car visibly floating or sinking); and since the
optimised ("lite", shared corners) track, some bridges and interiors throw the car up or stop it dead at speed.

## Goals
1. GTA's sand paths drive like gravel: a rally car can hold a slide; road cars slippery but manageable.
2. Grass: a little slipperier than the paths, with a little drag; most cars still get up grassy mountain slopes.
3. Beach sand (deep, loose) its own sand, a bit draggier than the paths - never so draggy you're stuck crawling
   back for minutes.
4. Paths a little smoother: the sharpest small edges rounded by at most a few centimetres; no gaps, no visible
   mismatch between GTA's car and the ground.
5. Bridges and interiors: no launches or dead stops from sharp edges in the lite track.
6. F7 shows the surface under your wheels and its grip, to tune by and to check a path really counts as gravel.
7. The current track stays as a backup: the new one is built as a separate layout.

## Non-goals
- Cars' tyres (TYPE_HINT and tyre physics stay whatever the AC car has).
- Changing grip live while driving (surfaces.ini is read when AC starts).
- AC's visual surface effects (AC is hidden); GTA's own handling.

## Anti-goals
- Anything draggy enough to trap you (you often fly off the road or into sand unintentionally).
- Grass you can't climb.
- Smoothing that opens cracks between surfaces or makes the GTA car's wheels visibly float or sink.
- A track AC can't load (memory) or that needs more than one rebuild to switch between old and new.

## Approaches
1. Retune only, no rebuild: GTA's sand (paths and beaches alike) gets gravel's values. Quick to switch versions;
   beaches drive like paths.
2. **Rebuild with a proper split (chosen by the user):** sand paths become gravel, beach sand stays its own sand;
   the same tuning afterwards (profiles switch values without a rebuild). Costs one track rebuild on the user's PC.
3. Live sliders in F6: only if CSP lets the AC app change surface grip while driving (unknown); maybe later.

## Design (approach 2)

### Surfaces (track builder, `tools/surfacegen`)
- Material split (`materials.toml`): GTA's path sands `SAND_TRACK`, `SAND_COMPACT` -> `GRAVEL` (with `DIRT_TRACK`,
  `GRAVEL_*`, mud and clay as now); beach sands `SAND_LOOSE`, `SAND_WET`, `SAND_DRY_DEEP`, `SAND_WET_DEEP`,
  `SAND_UNDERWATER` -> `SAND`. (Builder's call which GTA sands count as paths; the build log lists triangles per
  material so it can be checked.)
- New default values ("rally" profile), starting points to tune in game:
  - GRAVEL: FRICTION 0.72, DAMPING 0, gravel sound, CSP type `_EXT_SURFACE_TYPE=GRAVEL`.
  - GRASS: FRICTION 0.70, DAMPING 0.02, CSP type GRASS.
  - SAND (beaches): FRICTION 0.68, DAMPING 0.04, CSP type SAND.
  - Small natural bumps instead of the even wave: CSP `_EXT_PERLIN_NOISE=1` with SIN_HEIGHT at most 1 cm.
  - DAMPING stays at or below 0.04 everywhere offroad (the old "circuit" 0.1 stops you dead).
  Why these: 0.85 gravel let the Quattro be floored through corners; Kunos' gravel traps use 0.6-0.7 with heavy
  drag; 0.70 grass keeps climbing close to today's (0.75) while sliding more.
- Two more profiles beside it for quick comparison without a rebuild (`surfacegen.profile`): `rally_loose`
  (offroad friction about 0.06 lower) and `rally_firm` (about 0.06 higher); `circuit` stays.

### Sharp edges keep their own "up" (bridges and interiors)
- In the lite track (`--shared-corners`) each ground corner stores one normal, the average of every triangle
  meeting there; AC uses those normals for the tyres' contact. Where flat road meets a steep step kept drivable
  (bridge joints, kerbs, ramp lips; steps lower than the step height), the flat road's normals tilt towards the
  step: measured here, up to 63 degrees next to a 30 cm strip.
- Fix: a corner is shared only by triangles within a crease angle of each other (start 30 degrees); across a
  sharper edge each side keeps its own corner and normal. Gentle terrain still shares, so the file grows only a
  little.

### Smoother offroad
- Before writing the track: corners used only by offroad triangles (GRAVEL, GRASS, SAND, SNOW) move up or down
  towards their neighbours' average height, at most 5 cm in total (build setting `--smooth-offroad`, metres,
  0 = off; default 0.05), never sideways. Corners shared with road, kerb or wall triangles don't move (no cracks,
  roads exactly as GTA's). Rocks and real bumps stay; the sharpest small edges are rounded.

### F7: the ground under you
- The AC app reports each wheel's surface (type and grip, from CSP's wheel state) to GTA (protocol v13); F7 shows
  it, e.g. `ground: gravel x0.72 (front) / grass x0.70 (rear)`.

### Backup and rebuild
- The user's rebuild goes into a new layout (`lite2`) next to `lite`, which stays untouched: going back = choosing
  `lite` in Content Manager. The code's restore point is commit 138ceb1.
- The installer builds new installs with the new settings (crease angle, smoothing, split).
- AC needs a restart (new track and protocol v13).

## Constraints
- Built from the user's own `gta_collision.gtac` by `surfacegen` (no Rockstar data in the repo); tests are
  pytest in `tools/surfacegen` with hand-made meshes, C++/Lua protocol tests as before.
- CSP's `_EXT_SURFACE_TYPE` / `_EXT_PERLIN_NOISE` keys; if they need CSP's extended track physics switched on,
  check what else that changes before using them (else leave them out: friction and drag alone do the feel).

## Left to the builder
Exact values within the ranges above, the crease angle (20-45 degrees), smoothing passes and weights, which minor
GTA materials go where, CSP's wheel surface field names, the F7 wording.

## Builder check
Done by the author reading it as the builder (to save the user's usage). Settled as the author's calls: which GTA
sands are paths (SAND_TRACK, SAND_COMPACT); bumps at most 1 cm (the user wants smoother paths, but a little natural
bumpiness); smoothing on all offroad keys including snow; profiles rally_loose/rally_firm; layout name `lite2`.
