# Police Chase Rework Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Need for Speed style F10 chases: sight-based pursuit and search, heavy crashes wreck police cars,
roadblocks ahead that slow them too, 3/4/5 stars with heat and the 5-star build-up.

**Architecture:** `Pursuit` (`gta/src/pursuit.hpp/.cpp`) gets a phase (pursuit / search), per-car sight and damage,
roadblocks and heat; it reuses `fightFor` from the race director for ramming and boxing in. GTA is reached through
new `RaceWorld` virtuals with defaults (implemented in `race_shv.cpp`).

**Tech Stack:** C++20, doctest; ScriptHookV natives.

**Spec:** `docs/superpowers/specs/2026-11-28-police-chase-design.md`

## Global Constraints
- Sight: within 150 m and a clear line of sight (HAS_ENTITY_CLEAR_LOS_TO_ENTITY 0xFCDFF7B72D23A1AC, trace 17), once a second per car.
- Pursuit while any car saw you in the last 2 s; search after that; escape after 10 / 15 / 20 s (3 / 4 / 5 stars) unseen and outside the search circle (radius 150 m around the last-seen spot).
- Cars are brought up behind you only in pursuit. Cars: 3 stars 2, 4 stars 3; 5 stars: 3, a 4th faster at 45 s, all faster at 90 s, a 5th at 180 s that comes from ahead or a side street (the only one).
- F10: 3 -> 4 -> 5 -> off. F6 "Chase gets harder over time" (`police_heat`, default on): +1 star after 90 s in pursuit or 3 cars wrecked, up to 5.
- Damage from your hits on a police car: change of speed > 8 m/s engine damage, > 18 m/s wrecked, > 25 m/s on fire; a wrecked car is replaced after 5 s.
- Roadblocks from 4 stars every 60 s (5 stars 40 s), ~500 m ahead on your road, out of sight; spikes at 5 stars; police cars within 40 m of one capped to 8 m/s.
- Busted and the standstill head start as today.

## Review Focus
- You stop inside the search circle: the search must not end the chase; seen again → pursuit.
- A roadblock where the road ahead isn't found (off-road, airport): none placed, no crash.
- A police car wrecked while fighting/at a roadblock: dropped from both, replaced.
- F10 off mid-search or mid-roadblock: everything released, GTA's police back to normal.
- Heat reaching 5 during a 4-star chase: the 5-star build-up starts from that moment, not from the chase start.

---

### Task 1: Phases, sight, stars and heat
**Files:** Modify `gta/src/pursuit.hpp`, `gta/src/pursuit.cpp`, `gta/src/race.hpp` (RaceWorld virtuals, `police()` cycle 3-4-5-off), `gta/src/race.cpp`; Test `tests/test_race.cpp`
**Interfaces:** Produces `RaceWorld::copSeesYou(int car)` (default: distance < 150 m), `RaceWorld::searchArea(Vec3 centre, float radius, bool show)` (default no-op); `Pursuit::phase()` (`kPursuit`, `kSearch`), `Pursuit::stars()`; `PursuitOptions::heat` (true).
- [ ] Failing tests: `"pursuit: out of sight for 2 s - searching, nobody brought up; seen again - pursuit"`, `"pursuit: unseen and outside the circle for 10 s at 3 stars - escaped"`, `"pursuit: heat - a star more after 90 s in pursuit, up to 5"`, `"F10 cycles 3, 4, 5, off"`, `"pursuit: 5 stars builds up - 3 cars, a 4th at 45 s, a 5th from ahead at 180 s"`.
- [ ] Run → FAIL; implement; run → PASS; full ctest; commit.

### Task 2: Crash damage, fights, roadblocks
**Files:** Modify `gta/src/pursuit.cpp/.hpp`, `gta/src/race.hpp`, `gta/src/race_shv.cpp/.hpp`, `gta/src/natives_min.hpp`, `gta/src/puppet.cpp` (hits on a police car reported), `gta/src/main.cpp`; Test `tests/test_race.cpp`
**Interfaces:** Consumes `fightFor` (race director Task 4). Produces `RaceWorld::damageRacer(int car, float level)` (0..1 engine, 1 = wrecked, >1 = fire), `RaceWorld::spawnRoadblock(Vec3 at, float headingDeg, bool spikes) -> int` and `removeRoadblock(int)`, `Pursuit::crashed(int car, float dvMs)` (main forwards the puppet's hits on cars).
- [ ] Failing tests: `"pursuit: a heavy crash wrecks the car, a new one comes after 5 s"`, `"pursuit: light taps don't"`, `"pursuit: 4 stars - a roadblock ahead every 60 s, cars near it slowed"`, `"pursuit: police cars ram and box you in (fight targets)"`.
- [ ] Run → FAIL; implement; run → PASS; ctest 100%; winchk race_shv.cpp main.cpp; docs (install.md, changelog, status, roadmap page); commit and push.
