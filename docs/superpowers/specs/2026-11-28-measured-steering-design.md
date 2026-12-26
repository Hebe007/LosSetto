# Measured steering: GTA's wheels at AC's angle on every car (design)

Approved by the user on 2026-11-28 (with their calibration-sweep idea).

## Intent
GTA's front wheels should show the AC car's real front-wheel angle (times a "Wheel turn" taste factor) on every GTA
car, and also while standing still. Today they don't: some cars turn less (the user's F8 car, the ZR350, most of all),
bigger sedans and trucks look closer, and standing still the wheels stay at a small angle. The user tuned Wheel turn
to 2.75 to make up for GTA showing less than asked.

Why it goes wrong today: the script asks GTA for an angle (AC angle x Wheel turn, as a share of the GTA car's
steering lock, plus a fixed "GTA gives about 3/4" factor) and never checks what GTA actually draws. GTA gives each
wheel its own share (it keeps a per-wheel steering multiplier), that share differs per car, and standing still GTA
seems not to update its wheels at all. So: measure what GTA draws and correct towards it.

## Goals
- The same look on every GTA car without tuning per car.
- Standing still the wheels follow too.
- Nothing for the user to do apart from what they do anyway (link a car, drive).

## Non-goals / anti-goals
- No patching of GTA's code (Manual Transmission's way): fragile, and no Enhanced patterns are published.
- No per-car manual tuning.
- Anti-goal: anything that can crash GTA or disturb its physics (writes go only to values proven to be the wheels'
  angles, and only while standing still).

## Approaches considered
1. Measure GTA's own wheels and correct per car (chosen by the user).
2. A Wheel turn saved per car, set by eye (simple, but tuning every car; standing still stays a guess).
3. Take over GTA's steering by patching its code (most exact, most fragile; no Enhanced patterns).

## Design
**Finding where GTA keeps each wheel's angle** (GTA V Enhanced: unknown; Legacy mods had it at wheel + 0x1BC, with
the wheel list at vehicle + 0xB40 and its count at + 0xB48):
- The wheel lists: a pointer in the vehicle to N wheel pointers with N right after it (as the steering test build
  does, `VehicleMemory::scanWheels`).
- **Calibration sweep on linking** (the user's idea, like a Thrustmaster wheel calibrating at start-up): when a car
  is linked standing still, the script steers GTA's wheels itself for about 2 s: full left, full right, back to the
  centre (AC's input is ignored for that moment; the player's own wheel doesn't move, only GTA's). Every float of
  every wheel is watched (`SteerScan`); the wheel's angle is the slot that follows the sweep closely on both front
  wheels, at the same offset, while the rear wheels' same slot stays still. On screen: "Calibrating steering...".
- **If nothing moves during the sweep** (GTA not updating its wheels while standing - the suspected cause of "stuck
  standing still"), the slot is found the same way from your own steering in the first seconds of driving.
- The found offsets (wheel list, angle slot) are saved per GTA build in `settings.ini` and checked on the next car
  (a short sweep confirms them); a GTA update just means searching again.

**Correcting per car:**
- GTA's share for this car, `g` = drawn angle / asked angle, measured all the time while steering (smoothed, only
  when the asked angle is clearly away from centre and steady for a moment).
- Asked = wanted / g, within GTA's steering input range; wanted = AC's real angle x Wheel turn. The soft end uses the
  largest angle this GTA car can really draw (g x its lock) instead of the fixed 3/4.
- **Wheel turn** keeps its F6 line but now means "x AC's real angle as GTA draws it": a new setting key
  (`wheel_turn_seen`, default 1.0), so the old 2.75 (made for the hidden 3/4 factor) doesn't carry over.

**Standing still:** if the found slot doesn't follow while the car stands (< 1 m/s), the script writes both front
wheels' angle slot directly each frame, and keeps doing so only if reading it back shows GTA keeps it.

**Safety net:** no slot found or a doubtful one (front wheels disagree, rear wheels move too): today's steering, and
F7 says so. F7 shows the slot, this car's g and whether the standing-still write is on.

## Left to the builder
Thresholds (correlation, how steady), sweep timing and shape, smoothing, the exact F7 wording, what counts as "the
same GTA build" for the saved offsets. Unit-test the finding and the correction against a fake GTA (as
`SteerScan` is tested), the memory parts are Windows-only.
