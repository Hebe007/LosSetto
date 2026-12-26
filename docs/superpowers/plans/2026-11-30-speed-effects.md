# Speed Effects Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** GTA's motion blur and a light road shake grow with speed, so 100 km/h feels closer to 100; one F6 slider
"Speed effects" (0 = off, default 1) at the top of F6.

**Architecture:** A pure curve `speedFx(strength, kmh)` (new `gta/src/speed_fx.hpp/.cpp`, in `gtalogic`) gives the
blur scaling, blur maximum and shake amplitude; the Puppet applies it every linked frame through a new `Game`
virtual (no-op default), ShvGame calls GTA's camera natives.

**Tech Stack:** C++20, doctest; ScriptHookV natives.

**Spec:** `docs/superpowers/specs/2026-11-30-speed-effects-design.md`

## Global Constraints
- Nothing below 50 km/h; full at 200 km/h and above (AC's speed); times the strength (F6 0..2, default 1, step 0.1).
- At strength 1 and full speed: blur scaling 3, blur maximum strength 1, shake amplitude 0.25 (light); linear in
  between; strength 2 doubles the scaling increase and the shake (blur maximum stays at most 1).
- Natives: SET_GAMEPLAY_CAM_MOTION_BLUR_SCALING_THIS_UPDATE 0x487A82C650EB7799 (float),
  SET_GAMEPLAY_CAM_MAX_MOTION_BLUR_STRENGTH_THIS_UPDATE 0x0225778816FDC28C (float), SHAKE_GAMEPLAY_CAM
  0xFD55E49555E017CF ("ROAD_VIBRATION_SHAKE", amplitude), SET_GAMEPLAY_CAM_SHAKE_AMPLITUDE 0xA87E00932DB4D85D,
  IS_GAMEPLAY_CAM_SHAKING 0x016C090630DF1F89, STOP_GAMEPLAY_CAM_SHAKING 0x0EF93E9F3D08C178 (FALSE).
- Only while linked and not paused (F6 or the race menu open); one "all off" call when it stops.
- F6: "Speed effects (0 = off; blur needs GTA's Motion Blur on)", key `speed_effects`, the first line of the first
  section (World).

## Review Focus
- Unlinking or opening F6 while fast: the shake must stop at once (not keep rattling in a menu).
- Strength 0: no native calls that change GTA's own blur (GTA's default look untouched).
- Very high speeds (300+ km/h) and reversing: capped at full, speed by magnitude.

---

### Task 1: The curve, the puppet, the GTA side, F6; docs

**Files:** Create `gta/src/speed_fx.hpp`, `gta/src/speed_fx.cpp` (add to `gtalogic` in CMakeLists.txt); Modify
`gta/src/game.hpp`, `gta/src/game_shv.hpp/.cpp`, `gta/src/natives_min.hpp`, `gta/src/puppet.hpp/.cpp`,
`gta/src/main.cpp`; Test `tests/test_puppet.cpp`

**Interfaces:** Produces `struct SpeedFx { bool on = false; float blurScale = 1, blurMax = 0, shake = 0; };`
`SpeedFx speedFx(float strength, float kmh);` `virtual void speedEffects(const SpeedFx&) {}` on `Game`;
`PuppetOptions::speedEffects` (float, 1) and `PuppetOptions::speedFxPaused` (bool, false).

- [ ] **Step 1: Failing tests** (test_puppet.cpp):
  `"speed effects: nothing below 50 km/h, full from 200, times the strength, 0 = off"`:
  `speedFx(1, 40).on == false`; `speedFx(1, 200)` blurScale 3, blurMax 1, shake 0.25; `speedFx(1, 300)` same as
  200; `speedFx(1, 125)` halfway (blurScale 2, shake 0.125); `speedFx(2, 200).shake == 0.5`, blurMax <= 1;
  `speedFx(0, 200).on == false`; `speedFx(1, -200)` (reversing) same as 200.
  `"speed effects: applied while linked, all off once when unlinked or paused"`: FakeGame records each
  `speedEffects` call; linked at 88 km/h -> last call on with shake > 0; `o.speedFxPaused = true` -> one call with
  on false, then no further calls while paused; unlink -> a call with on false.
- [ ] **Step 2:** `cmake --build build -j8 && ./build/tests/test_puppet -tc="speed effects*"` -> FAIL (missing).
- [ ] **Step 3:** Implement per Global Constraints. ShvGame::speedEffects: on -> both blur natives this frame, shake
  started if not shaking and its amplitude set every frame; off -> STOP_GAMEPLAY_CAM_SHAKING(FALSE) if shaking,
  no blur calls. main.cpp: `o.speedFxPaused = settings.isOpen() || race.state() == Race::State::Menu` each frame;
  the F6 line first under World; ini default "1".
- [ ] **Step 4:** All tests pass (`ctest --test-dir build`); winchk game_shv.cpp main.cpp. Commit.
- [ ] **Step 5: Docs:** install.md (Speed effects, GTA's Motion Blur setting), changelog, status, the roadmap page
  (Done recently / Working on, "New since the first video", and the Full update log line with its count). Commit,
  push.
