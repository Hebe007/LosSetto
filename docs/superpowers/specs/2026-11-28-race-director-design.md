# Race director: close, fair street races whatever AC car you drive (design)

Approved by the user on 2026-11-28: approach A, big gaps option C.

## Intent
The user wants races that feel like this (their words): the cars stay quite close as a pack; maybe one crashes into
traffic, which is fine because it's GTA street racing; the rest stay grouped and there are multiple overtakes; you
weave past traffic but also past the opponents, and they defend and attack.

Why now: every round of tuning has moved the problem around. With a slow AC car (BMW M1, the BDC M3 drift car) the
opponents were too hard in town and still beatable on highways; with a fast one (Audi Sport quattro E2) it's the
other way; mixed fields had one fast car pulling away (fixed: mixed groups of similar cars, random each race). The
root cause: GTA's AI drives with GTA's physics (corners far faster than a real car could, but GTA's own top speeds),
the player drives a real AC car, and the script only has blunt controls that know nothing about the corner ahead or
the AC car's pace.

## Goals
1. **A pack:** opponents stay close to each other and to you, ahead and behind, during the whole race, without being
   put back on the road (that stays only for wrecked or stuck cars).
2. **Fair pace for any AC car:** on straights and in corners the opponents go about as fast as you can in your AC
   car - measured, not set by hand.
3. **Corners like a real car:** no opponent takes a hairpin at a speed no real car could.
4. **Fights:** an opponent right ahead of you defends (moves across when you try to pass); one right behind you
   attacks (aims beside you to pass). Overtakes happen both ways, several per race.
5. **Levels still mean something:** easy to chaotic change where the pack sits against you and how hard it fights.

## Non-goals
- Writing our own driving AI (option B below).
- Using AC's own AI drivers (option C below, the plan B).
- Police chases (a later piece of work; it may reuse the director).

## Anti-goals (a failure even if it works technically)
- Visible rubber-banding: a car suddenly rocketing past or crawling.
- Processions: a pack that's close but never changes order.
- Races you can't lose on easy, or can't win on chaotic with a good drive.
- Opponents constantly wrecking each other (or you) because of blocking.

## Approaches
- **A. A director on top of GTA's own AI (chosen).** GTA keeps driving the cars; about once a second the script sets
  each opponent's top speed for the road ahead, its power, and short-lived target points for blocking and passing.
  Builds on what exists (routes with dense path points, grid start, levels, catch-up, unstick, rejoin).
- **B. The script drives the opponents itself** (racing lines, braking points, overtakes; GTA only the physics).
  Full control, but a whole self-driving system including traffic; slow to get right. Rejected for now.
- **C. AC's own AI opponents** (the user's suggestion: AC-based opponents). They would race with the same physics as
  you and race properly, but AC needs a racing line for every route (can be generated from the recorded points), AC
  can only add AI opponents when a session starts (so a race would mean restarting AC with that route), and AC's AI
  doesn't see GTA's traffic. Kept as the plan B if A can't get there.

## Design (approach A)

### The route ahead
Every opponent drives along the AI path (recorded route points, or GTA's GPS line for waypoint races). For each path
point the director knows the corner's tightness from the points around it (radius from three points, looked at a
little ahead so braking starts in time), and the distance to the finish.

### Your pace
- While you race, the script records your speed at every path point (and your top speed on straights). That's your
  pace for this route in this AC car.
- It's saved per route and AC car (next to the best times), and the best (fastest clean) run is what opponents are
  measured against next time.
- A route you haven't raced in this car yet: the corner rule below, and a straight-line speed that starts from your
  top speed so far and updates as you drive.

### Opponents' speed (each second, for each opponent)
- **Corner limit:** the speed for the tightest point in the next stretch: from your recorded pace there, or else from
  a sideways-grip rule (v = sqrt(grip x radius)) with a grip per level.
- **Straights:** your pace there (or your top speed), times a level factor.
- **Pack:** on top of that, a small push or ease-off by where the car is against you and the others: a car far ahead
  of the pack eases off, one far behind gets a bit more, so the field stays together. Changes are gradual (no
  rocketing), and kept small enough that the order can change.
- These go to GTA as the drive task's cruise speed and, where needed, the car's power and top speed.

### Fights
- **Defend:** when you're within about 15 m behind an opponent and closing, it moves its target point towards your
  side for a second or two (a block), at most every few seconds, and not into traffic or off the road.
- **Attack:** when an opponent is within about 15 m behind you, it aims at a point beside you (the side with more
  road) to pass.
- How often and how hard depends on the level (and on GTA's aggressiveness setting, which already exists).
- Between opponents the same, but gentler, so they overtake each other too.

### Levels
Easy to chaotic set: the level factor on your pace (easy a bit slower than you, chaotic a bit faster), the grip in the
corner rule, how hard the pack holds together, and how often they fight. Wrong-side overtakes stay off for easy and
medium (as now).

*Call made in the design (not the user's):* "wrong-side overtakes off" means GTA's own driving-style flag (how GTA
chooses its way), not the director's passing. A director pass aims beside you on the side with more road, which on a
two-lane road is the oncoming lane - that's how overtaking works there. On easy and medium the director attacks less
often and gives up when there isn't room (GTA's own avoid-vehicles flags still keep them off oncoming cars).

### A big gap (you crash into traffic and lose 15-20 s, or you drive away from them)
*The user's choice (option C; option A if C feels too unforgiving or annoying):* it depends on the level.
- **Easy** waits for you: the pack closes a big gap again, faster while you can't see the cars (out of sight:
  far enough away, or behind you while you look ahead).
- **Medium and hard** close it partly: the same, but only part of the gap, and slower.
- **Chaotic** never waits: only the small, gradual pack pull of the normal race.
(Option A = every level closes it like easy does.) Needs a "can you see it" test in the GTA interface and its fake.

### What stays
Grid start, hold until GO, rewind, unstick, rejoin for wrecked/stuck cars far behind, best times per AC car, mixed
groups, waypoint races along the GPS line.

### Showing it
During the race: your position and the gap to the car ahead and behind (in seconds) in the race line on screen.

## Constraints
- GTA's AI takes a target point, a cruise speed and a driving style; its skill and aggressiveness; its power and top
  speed can be raised. The cruise speed can be changed without giving a new task; a new target point means a new task.
- Everything has to be testable without the game (the race logic runs against a fake GTA in the tests); only the user
  can test in the game, so the first version should show enough in F7 to tune from (each opponent's target speed,
  corner limit, pack push, fight state).

## Left to the builder
Constants (how far ahead to look for corners, grip per level, pack strength, fight distances and timing), how the
pace is stored, how gaps are measured, what F7 shows.
