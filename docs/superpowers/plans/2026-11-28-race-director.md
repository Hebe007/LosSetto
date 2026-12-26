# Race Director Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Close, fair street races for any AC car: the opponents' speed comes from the corner ahead and your own
measured pace, a pack pull keeps the field together (with the big-gap rule per level), and opponents defend and attack.

**Architecture:** A portable `Director` (new `gta/src/director.hpp/.cpp`) is called by `Race::racing` once per second
per opponent and returns a target speed, a power and an optional short "fight" target point. It replaces the old
distance-based catch-up formula. Route geometry (corner radius per path point) and your pace profile (your speed at
every path point, saved per route and AC car) are small pure functions/structures beside it. GTA is reached only
through `RaceWorld` (new virtuals with defaults, so the police code and tests are unaffected).

**Tech Stack:** C++20, doctest, CMake; ScriptHookV natives in `race_shv.cpp`.

**Spec:** `docs/superpowers/specs/2026-11-28-race-director-design.md`

## Global Constraints
- Levels (difficulty 0 easy, 1 medium, 2 hard, 3 chaotic) map to these director values (pace factor on your pace;
  grip in g for v = sqrt(grip x 9.81 x radius); pack strength; big-gap closing; seconds between fights):
  easy 0.94 / 0.85 / 0.6 / 1.0 / 12 s, medium 0.98 / 0.95 / 0.5 / 0.5 / 8 s, hard 1.01 / 1.05 / 0.4 / 0.5 / 5 s,
  chaotic 1.04 / 1.15 / 0.25 / 0.0 / 3 s. (Big-gap closing 1.0 = easy waits fully; 0 = never: the user's option C;
  option A later = 1.0 on every level.)
- `race_catch_up` (F6 "Catch-up for opponents") becomes "Pack strength (x the level's)", same key, default 1.0.
- Wrong-side overtakes: only GTA's driving-style flag (as today); director passes aim beside you on the side with
  more road; easy and medium fight less often and give up if that side isn't road.
- Changes are gradual: an opponent's target speed moves at most 3 m/s per second (no rocketing or crawling).
- Rejoin (putting a car back on the road out of sight) only for a car stuck or wrecked far behind (speed < 5 m/s
  while far behind), not for a slow one.
- Everything stays testable against `FakeWorld` (tests/test_race.cpp); F6 "Race director info" shows per opponent:
  target speed, corner limit, pack push, fight.

## Review Focus
- A route with only 2-3 points (short sprint) or a GPS race (dense, wiggly GTA line): corner radius must not read a
  GPS zigzag as a hairpin (smooth over neighbours ~30 m apart, cap radius at 1000 m).
- No pace saved yet for this route and car: corner rule + your top speed so far; never 0 m/s targets at the start.
- Races to the map waypoint: the AI path is GTA's GPS line from where you are, so it differs every time; a saved pace
  is only used when it has the same number of points and starts within 50 m of this path's start (recorded routes),
  otherwise the corner rule and your top speed so far (the director works the same, just without your best run).
- You stopped (crash, rewind) right after the start: pack and big-gap rules must not make everyone stop dead.
- Circuits: pace profile and corner radius wrap around laps (the AI path repeats per lap).
- An opponent fighting when the race ends or it gets stuck: the fight target is dropped, it goes back to its path.

---

### Task 1: Route geometry and your pace

**Files:**
- Create: `gta/src/director.hpp`, `gta/src/director.cpp` (add to `gtalogic` in `CMakeLists.txt`)
- Test: `tests/test_race.cpp`

**Interfaces:**
- Produces:
  ```cpp
  // corner radius (m) at each path point from the points ~30 m before and after it; straight = 1000
  std::vector<float> cornerRadius(const std::vector<Vec3>& path);
  struct Pace { std::vector<float> speed; double total = -1; };  // your m/s at each path point, the run's time
  std::string paceToText(const std::string& key, const Pace& p);           // "key|t|v;v;v" one line
  bool paceFromLine(const std::string& line, std::string& key, Pace& p);
  ```
- [ ] **Step 1: Failing tests:** `"cornerRadius: straight 1000, a 90 degree corner of 30 m radius ~30"` (points every
  10 m along a quarter circle of 30 m between two straights → radius at the corner 25..35, on the straights 1000);
  `"cornerRadius: a GPS zigzag of 1 m isn't a corner"` (straight line with ±1 m jitter → all > 300);
  `"pace round trip"`.
- [ ] **Step 2:** Run `./build/tests/test_race -tc="cornerRadius*,pace*"` → FAIL.
- [ ] **Step 3:** Implement (circumradius of the points ~30 m back and ahead along the path, capped at 1000).
- [ ] **Step 4:** Tests → PASS; commit.

### Task 2: The Director

**Files:**
- Modify: `gta/src/director.hpp`, `gta/src/director.cpp`
- Test: `tests/test_race.cpp`

**Interfaces:**
- Consumes: Task 1.
- Produces:
  ```cpp
  struct DirectorLevel { float pace, grip, pack, gapClose; double fightEvery; };
  DirectorLevel directorFor(int difficulty);  // the Global Constraints table
  struct OpponentView {           // what the director needs about one opponent this second
    size_t next;                  // its index in the AI path
    float behind;                 // metres further from the finish than you (> 0 behind you)
    float speed;                  // its m/s now
    bool visible;                 // on your screen
  };
  struct Order { float targetSpeed; float power; };
  class Director {
   public:
    void begin(const std::vector<Vec3>& aiPath, const Pace* yourBest, const DirectorLevel& lvl, float packScale, float basePower);
    void yourSpeed(size_t pathIndex, float speedMs);   // as you pass each path point (records this run's pace)
    Order order(const OpponentView& o, double now, float lastTarget) const;
    const Pace& thisRun() const;
  };
  ```
  `order`: look-ahead = max(60 m, speed x 3 s) from `next`; limit = min over those points of (best pace there x lvl.pace,
  or sqrt(lvl.grip x 9.81 x radius) capped by your top speed so far x lvl.pace); pack factor =
  1 + 0.15 x lvl.pack x packScale x clamp((behind - 30) / 150, -1, 1); big gap (|behind| > 200 m) and not visible:
  ahead → x (1 - 0.35 x lvl.gapClose), behind → x (1 + 0.3 x lvl.gapClose); result moved at most 3 m/s from
  lastTarget; power = basePower x (1 + max(0, pack factor - 1) x 2).
- [ ] **Step 1: Failing tests:** `"director: slows for the hairpin ahead, full speed on the straight"`;
  `"director: uses your best pace on this route when there is one"` (pace 20 m/s at a point, easy → 18.8);
  `"director: the pack - far ahead eases off, far behind gets more"`;
  `"director: a big gap out of sight - easy closes it, chaotic doesn't, visible cars don't"`;
  `"director: never jumps more than 3 m/s a second"`; `"director: your stop at the start doesn't stop everyone"`
  (your top speed so far 0 → straight cap at least 25 m/s).
- [ ] **Step 2:** Run → FAIL. **Step 3:** Implement. **Step 4:** PASS; commit.

### Task 3: Race uses the director; pace saved; gaps on screen

**Files:**
- Modify: `gta/src/race.hpp`, `gta/src/race.cpp`, `gta/src/race_shv.hpp`, `gta/src/race_shv.cpp`, `gta/src/natives_min.hpp`, `gta/src/main.cpp`
- Test: `tests/test_race.cpp`

**Interfaces:**
- Consumes: Task 2.
- Produces (`RaceWorld`, with defaults): `virtual void setRacerSpeed(int car, float ms) {}` (drive task cruise
  speed; ShvRaceWorld = `setCopSpeed`'s body), `virtual bool racerVisible(int car) { return true; }`
  (IS_ENTITY_ON_SCREEN 0xE659E47AF827484B), `virtual std::string loadPace() { return ""; }`,
  `virtual void savePace(const std::string&) {}` (`Documents\GtaAcLink\race_pace.txt`).
- [ ] **Step 1: Failing tests:** `"race: opponents get the director's speed each second instead of the old catch-up"`;
  `"race: your pace is saved after a finished run and used next time (per route and AC car)"` (key = the records key);
  `"race: rejoin only for a car stuck far behind, not a slow one"`; `"race: the race line shows the gaps ahead and behind in seconds"`.
- [ ] **Step 2:** Run → FAIL.
- [ ] **Step 3:** In `racing`: record your speed at each AI path point you pass (`Director::yourSpeed`); each second per
  opponent build `OpponentView`, apply `Order` (setRacerSpeed + setRacerPower); remove the old catch-up block; rejoin
  condition adds speed < 5 m/s; race line adds "ahead +1.2 s  behind 0.8 s" (gap m / max(your speed, 8)). Save the pace
  when you finish and it's your best for that key. F6 "Race director info" (key `race_director_info`) draws one line per opponent.
- [ ] **Step 4:** Tests → PASS; `ctest` 100%; winchk race_shv.cpp main.cpp. Commit.

### Task 4: Fights (defend and attack)

**Files:**
- Modify: `gta/src/director.hpp/.cpp`, `gta/src/race.cpp`
- Test: `tests/test_race.cpp`

**Interfaces:**
- Produces:
  ```cpp
  struct Fight { bool on = false; Vec3 target{}; double until = 0; };
  // opponent at `pos` heading `fwd`; you at `me` heading `myFwd` at `mySpeed`; its own speed; gap > 0 = it's ahead
  Fight fightFor(Vec3 pos, Vec3 fwd, float speed, Vec3 me, Vec3 myFwd, float mySpeed, float gapAhead,
                 const DirectorLevel& lvl, double now, double lastFight, const std::function<bool(Vec3)>& onRoad);
  ```
  Defend: it's 0..15 m ahead and you're closing (mySpeed > speed + 1) → target = pos + fwd x 25 m + 3 m towards your
  side, for 1.5 s. Attack: it's 0..15 m behind you → target = me + myFwd x 15 m + 3.5 m to the side with more road
  (both sides tried with onRoad; none = no fight), for 3 s. At most every lvl.fightEvery s; easy/medium only if the
  side is road. Race drives to the target while `on`, then back to its path (`drive(r, dr)`). Between opponents:
  the same function with the other opponent in your place, at twice lvl.fightEvery (so they overtake each other too).
- [ ] **Step 1: Failing tests:** `"fight: you closing on it from behind - it moves across to your side"`;
  `"fight: it right behind you - it aims beside you on the side with road"`; `"fight: not again before fightEvery"`;
  `"fight: over when it ends - back on its path"`; `"fight: two opponents close together fight each other, less often"`.
- [ ] **Step 2:** FAIL. **Step 3:** Implement. **Step 4:** PASS; `ctest` 100%.
- [ ] **Step 5:** Docs: install.md (races: pace, pack, levels, fights, race_pace.txt), changelog, status open list, the
  roadmap page (Hebe007/AC-X-GTA-PROGRESS index.html: races rework built, being tested). Commit and push to `main`.
