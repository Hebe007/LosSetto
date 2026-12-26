# Measured Steering Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** GTA's front wheels show AC's real wheel angle (x Wheel turn) on every GTA car and standing still, by finding
where GTA keeps each wheel's angle (calibration sweep on linking) and correcting towards what GTA really draws.

**Architecture:** A portable `MeasuredSteering` (owned by `Puppet`) runs the sweep, finds the angle slot with
`SteerScan`, measures this car's share and writes the wheels directly when standing still. It reaches GTA's wheels
only through four new `Game` virtuals; `ShvGame` implements them with `VehicleMemory` (wheel lists found as in the
steering test build). The puppet's steering formula uses the measured share instead of the fixed `kGtaSteerShare`.

**Tech Stack:** C++20, doctest, CMake; ScriptHookV + guarded memory reads/writes (Windows-only parts).

**Spec:** `docs/superpowers/specs/2026-11-28-measured-steering-design.md`

## Global Constraints
- Nothing written to GTA's wheels except a slot proven to be the wheel's angle, and only while standing still (< 1 m/s).
- No change of GTA's code (no patches).
- If nothing is found, steering works exactly as today (all existing puppet tests keep passing unchanged).
- New setting `wheel_turn_seen` (default 1.0, F6 "Wheel turn" line uses it once measured); `wheel_turn` unchanged for the fallback.
- Found offsets saved per GTA build in `settings.ini` `[memory]` (`wheel_list`, `wheel_slot`, `build`).

## Review Focus
- A motorbike (2 wheels) or a car with 6 wheels: finding must still work or fall back, never write to a rear wheel.
- The car moving when linked (trainer spawn at speed): no sweep while moving; learn from driving instead.
- Unlinking or switching cars mid-sweep: the sweep stops, steering goes back to AC's at once.
- A slot that follows only because AC's input happened to be steady (no steering yet): never "found" before the
  asked angle has moved over a real range (both directions, at least 0.3 of the lock).
- Read-back after a standing-still write differs (GTA overwrote it): stop writing for that car, keep correcting.

---

### Task 1: Wheel access in the Game interface and ShvGame

**Files:**
- Modify: `gta/src/game.hpp`, `gta/src/game_shv.hpp`, `gta/src/vehicle_mem.hpp`, `gta/src/vehicle_mem.cpp`
- Test: none (Windows-only; syntax-check with the stub headers)

**Interfaces:**
- Produces (`Game`, defaults return 0/false so the fake and old code are unaffected):
  - `virtual int wheelLists(int vehicle)` — how many wheel lists this vehicle seems to have (0 = unknown)
  - `virtual int wheelCount(int vehicle, int list)`
  - `virtual int wheelListOffset(int vehicle, int list)` — byte offset in the vehicle (for saving)
  - `virtual bool wheelFloat(int vehicle, int list, int wheel, int slot, float& out)`
  - `virtual bool setWheelFloat(int vehicle, int list, int wheel, int slot, float v)`
- `VehicleMemory` gets the same five as public members; `scanWheels` (the test tool) is rebuilt on them.

- [ ] **Step 1:** Move the wheel-list search out of `VehicleMemory::scanWheels` into a cached `findWheelLists(vehicle)` (same rule: pointer at +o to N wheel pointers, N at +o+8, 0x400..0x2000, max 4 lists); implement the five members with guarded reads/writes (`slot` = float index 0..255).
- [ ] **Step 2:** Override the five virtuals in `ShvGame` forwarding to `mem_`.
- [ ] **Step 3:** Syntax-check: `scratchpad/winchk.sh gta/src/vehicle_mem.cpp gta/src/game_shv.cpp gta/src/main.cpp` → only the stub's IMPORT warning.
- [ ] **Step 4:** Build and run all tests (`cmake --build build && ctest --test-dir build`) → 100% pass. Commit.

### Task 2: MeasuredSteering (portable)

**Files:**
- Create: `gta/src/measured_steering.hpp`, `gta/src/measured_steering.cpp` (add to `gtalogic` in `CMakeLists.txt`)
- Test: `tests/test_puppet.cpp` (a `FakeWheels` part of `FakeGame`)

**Interfaces:**
- Consumes: `SteerScan` (`gta/src/steer_scan.hpp`), the Task 1 virtuals.
- Produces:
  ```cpp
  struct WheelSlot { int list = -1, slot = -1; std::vector<int> front; float share = 0; bool valid() const; };
  // the angle slot from a scan: same slot following on >= 1 wheel (|corr| >= 0.97, same slope sign, |slope| in
  // 0.1..3) while the same slot on at least one other wheel of that list doesn't follow (|corr| < 0.5)
  WheelSlot findWheelAngle(const SteerScan& scan, bool moving);
  class MeasuredSteering {
   public:
    explicit MeasuredSteering(Game& g);
    void start(int vehicle, double now, bool standing, int knownListOffset, int knownSlot);  // on linking
    void stop();                                    // unlinked / another car
    bool sweeping(double now) const;                 // the calibration sweep runs: steer with sweepInput()
    float sweepInput(double now) const;              // -1..1: 0 -> +1 -> -1 -> 0 over kSweepSeconds (2.0)
    // every frame after steering: input = the steering input sent (-1..1, + left), lock = GTA's lock (rad)
    void tick(int vehicle, double now, float input, float lock, float speedMs, float wantedRad);
    bool found() const;
    float share() const;                             // |drawn| / |input x lock| for this car (smoothed)
    bool standingWrite() const;                      // writing the wheels while standing still
    const WheelSlot& slot() const;
    std::string status() const;                      // for F7
  };
  ```

- [ ] **Step 1: Failing tests** (fake: 1 list, 4 wheels; wheels 0 and 1 hold `share x input x lock` at slot 111, the
  rear ones 0 there; every other slot constant; `standingUpdates` decides whether slot 111 follows while < 1 m/s):
  - `"measured steering: the sweep on linking finds the wheel angle standing still and this car's share"`: share 0.6,
    standingUpdates true → after `kSweepSeconds` `found()`, `slot().slot == 111`, `share() ≈ 0.6` (±0.02), `sweeping()` false.
  - `"measured steering: standing still stuck - found from driving, then the wheels are written standing still"`:
    standingUpdates false → not found after the sweep; then 10 s at 8 m/s steering ±0.5 → found; then standing,
    wantedRad 0.3 → `setWheelFloat` called on wheels 0 and 1 slot 111 with ≈ 0.3 (sign of the slope), not on 2 and 3.
  - `"measured steering: GTA overwriting the standing-still write stops it"`: fake ignores writes → `standingWrite()` false after 2 frames.
  - `"measured steering: no sweep while moving; nothing found before the steering has moved both ways"`.
  - `"measured steering: known offsets are confirmed by a short sweep"`: `start(..., knownListOffset, 444)` with the fake's list at that offset → found after 1.0 s.
- [ ] **Step 2:** Run `./build/tests/test_puppet -tc="measured*"` → FAIL (no such class).
- [ ] **Step 3:** Implement. Sweep shape: piecewise linear 0→+1 (0..0.5 s) → −1 (0.5..1.5 s) → 0 (1.5..2 s); confirm sweep half as long. Each frame feed every slot of every wheel of every list to a `SteerScan` (asked = input x lock), standing and moving apart; `findWheelAngle` on the standing data after the sweep, on the moving data while driving (checked once a second). Share: EMA (time constant 1 s) of |drawn| / |input x lock| over the front wheels when |input x lock| > 0.05 rad. Standing write when found, speed < 1 m/s and the standing data didn't find it (or GTA's drawn angle stays > 0.05 rad off): write `wantedRad x sign(slope)` to each front wheel; read back next frame, stop if off by > 0.01.
- [ ] **Step 4:** Run the tests → PASS; full `ctest` → 100%. Commit.

### Task 3: Puppet uses it; settings, saving, F7

**Files:**
- Modify: `gta/src/puppet.hpp`, `gta/src/puppet.cpp`, `gta/src/main.cpp`, `docs/install.md`, `docs/status.md`, `docs/changelog.md`
- Test: `tests/test_puppet.cpp`

**Interfaces:**
- Consumes: `MeasuredSteering` (Task 2).
- Produces: `PuppetOptions::wheelTurnSeen` (float, 1.0), `PuppetOptions::knownWheelList` (int, 0), `PuppetOptions::knownWheelSlot` (int, -1); `Puppet::wheelSlotChanged()` (bool, once) + `Puppet::wheelSlotSaved(int& listOffset, int& slot)` for main to save.

- [ ] **Step 1: Failing tests:**
  - `"steering measured: GTA's drawn wheels end at AC's angle x wheel_turn_seen on any share"`: fake shares 0.5 and 0.9 → after the sweep and 1 s steady at AC 10°, the fake's drawn angle ≈ 10° (±0.5°) both times.
  - `"steering measured: during the sweep GTA gets the sweep, not AC's steering; F7 says calibrating"`.
  - existing steering tests unchanged (FakeGame without wheels → fallback).
- [ ] **Step 2:** Run → FAIL.
- [ ] **Step 3:** In `Puppet::link` call `ms_.start(veh_, now, speed < 1 m/s, opt_.knownWheelList, opt_.knownWheelSlot)`; `unlink` → `stop()`. Steering block: while `sweeping` send `sweepInput` (as input and direct, no lead); when `found` use `share()` in place of `kGtaSteerShare` and `wheelTurnSeen` in place of `wheelTurn` (soft end with `share() x lock`); else as today. After `setSteer`/`setSteerDirect` call `ms_.tick(...)`. F7 first line: `ms_.status()` appended.
- [ ] **Step 4:** main: read `[memory] build`, `wheel_list`, `wheel_slot` (build = GTA exe file size + timestamp string; if different, ignore); save when `wheelSlotChanged()`. F6 Steering: "Wheel turn" edits `wheelTurnSeen` (key `wheel_turn_seen`, 0.5..3, 0.05) and the old line is renamed "Wheel turn (not measured)". The F6 "Steering test" line stays (it shows what was searched).
- [ ] **Step 5:** Tests → PASS; `ctest` → 100%; winchk on main.cpp. Docs: install.md (calibration on linking, wheel_turn_seen, [memory]), changelog (player words), status open list. Commit and push to `main`.
