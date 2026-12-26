# Race opponents see traffic (2 December 2026)

## Why
The user (2 Dec): "The race director seems well build, but its really missing a tab for opponents or traffic,
objects ... have the race director know and account for this". Until now the race lines only asked "is any car
near this one spot" (IS_ANY_VEHICLE_NEAR_POINT) at two path points, and left everything else to GTA's AI steering
(drive style 787004). Opponents ran into slow traffic, parked cars and oncoming cars on their line.

## What
Each frame, for each opponent, the race lines look along its own line ahead:
- **What it sees:** GTA vehicles (moving, parked, coming the other way) and objects standing in the road near it,
  each with where it is, which way and how fast it goes, and how wide it is. Its own race's cars and you aren't
  traffic (the race lines already handle those).
- **In its way:** something on its line (sideways within both cars' half widths + 0.4 m), ahead of it, that it's
  closing on, within the distance it covers in 3 s at the closing speed (at least 20 m, at most 70 m).
- **Around it:** a lane beside the thing (3.5 m either side of it, the nearer to its line first) that is road and
  stays free while it gets past: nothing in that lane from 6 m behind to 15 m past the thing, counting where the
  cars there will be by then (a car coming the other way in it closes the lane), you and the race's other cars
  included (never round something into you). Once going round it keeps on unless one comes within 4 m (no
  flip-flopping). It moves over quickly (3 m/s
  sideways, a dodge, not a race move) and back onto its line once the thing is 6 m behind it.
- **No way around:** it follows at the thing's speed (1 m/s slower) from where it can still slow down to that
  (6 m/s2, plus half a second, plus 6 m; at least 12 m), and goes round as soon as a lane opens. New drive orders
  keep to that speed too. Behind traffic that keeps going it follows as long as it takes; behind something that
  has stood still for 6 s it gives up (GTA's AI steers round it, and the stuck rules) - until that thing drives on.
- **F6 race director info:** each opponent's line says what it's doing about traffic ("traffic 23 m: going round",
  "traffic 12 m: following").

Unchanged: GTA's AI still does the actual steering (and its own avoiding); the director still sets the speeds;
defending, passing, holding back behind you and the narrow-road rules stay as they are (a dodge takes over from a
defend or pass while it lasts).

## GTA side
`RaceWorld::obstaclesNear(at, radius, out)`: vehicles from ScriptHookV's worldGetAllVehicles (looked up at runtime:
without it, GET_PED_NEARBY_VEHICLES around you), position, velocity, half width from the model's width (not its
length); objects from worldGetAllObjects (only if available), standing (not attached), in a road (asked once per
object), within 2.5 m of the height, at least 0.5 m wide and 0.5 m tall, at most 8 m wide. Vehicles refreshed every
0.1 s; objects listed every 0.5 s and gone through 300 a frame (thousands at once would stutter). Your car is left out.

Reviewed once (fresh review, 2 Dec): giving up on moving traffic, dodging into you, late braking, car width,
given-up cars never counting again, the object scan in one frame, flip-flopping, new drive orders dropping the
speed cap - all fixed, with tests where the logic is portable.
