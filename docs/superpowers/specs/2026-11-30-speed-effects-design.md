# Speed effects (short design)

Talked through with the user on 2026-11-30 (option 1 chosen; approved with the default 1 and the setting high up in F6).

## Intent
The user's friends (not sim racers) feel AC speeds as far slower in GTA: 100 km/h feels like 60 in first person,
about 75 in third; highways are closer, twisty "touge" roads feel the most off. The user wants little of
it, but for people new to sims it would help a lot: so one adjustable setting, 0 = off.

## Goals / non-goals / anti-goals
- Goal: speed feels closer to the real number, in first and third person, by GTA's own screen effects growing with
  speed: stronger motion blur and a light camera shake.
- Goal: one F6 slider "Speed effects" (0 = off); the user turns it down or off, friends up.
- Non-goal: changing the field of view or our own camera (option 2, later if this isn't enough).
- Anti-goal: anything that makes driving harder to read (heavy shake, blur at low speed), or effects in menus or
  when you're not driving a linked car.

## Approaches
1. **GTA's own screen effects (chosen):** motion blur scaled up with speed (GTA's per-frame gameplay-camera motion
   blur natives) and GTA's road-vibration camera shake with its amplitude growing with speed. Small; works in every
   view. Blur needs GTA's own Motion Blur setting above 0 (the F6 line says so).
2. Our own camera with a view widening with speed: strongest, much bigger (rebuilds GTA's cameras).

## Design
- Strength `speed_effects` (F6 "Speed effects (0 = off)", 0..2, default 1 = made for people new to sims), high up
  in F6 (the user asked: quick to change) - the first line of the first section.
- Both effects start above about 50 km/h and reach their full amount at about 200 km/h (AC's speed), times the
  strength; nothing below 50 km/h. The shake stays light even at full (a hint of road, not a rattle).
- Only while linked and driving; off when unlinked, in menus, or at 0; the shake is stopped when it drops to 0.
- Portable curve (strength x speed -> blur amount, shake amplitude) tested in doctest; the GTA side (natives,
  hashes checked against the natives list) behind `Game` virtuals with no-op defaults.

## Left to the builder
The exact curve shape and maximums (within "light"), which GTA shake name, how blur scaling and maximum strength
combine.
