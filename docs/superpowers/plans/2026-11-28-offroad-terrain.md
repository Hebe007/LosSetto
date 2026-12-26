# Offroad Terrain Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** GTA's sand paths drive like loose gravel, grass and beach sand get their own feel, offroad ground is a
little smoother, sharp edges in the lite track stop launching cars, and F7 shows the ground under each wheel.

**Architecture:** All terrain work is in the track builder (`tools/surfacegen`, Python + NumPy): the material table
and surfaces.ini profiles (Task 1), crease-angle corner normals in the kn5 writer (Task 2), a bounded height
smoothing pass on offroad corners before the meshes are built (Task 3). The F7 line needs the link protocol to
carry each wheel's surface from the AC app (CSP Lua) to the .asi (Task 4).

**Tech Stack:** Python 3.11 (tomllib), NumPy, pytest; C++20 + doctest; CSP Lua.

**Spec:** `docs/superpowers/specs/2026-11-28-offroad-terrain-design.md`

## Global Constraints
- Material split: `SAND_TRACK`, `SAND_COMPACT` -> `GRAVEL`; every other `SAND*` stays `SAND` (beaches).
- "rally" (default) values: GRAVEL FRICTION 0.72 DAMPING 0; GRASS FRICTION 0.70 DAMPING 0.02; SAND FRICTION 0.68
  DAMPING 0.04; offroad DAMPING never above 0.04; SIN_HEIGHT at most 0.01 m with `_EXT_PERLIN_NOISE=1`;
  `_EXT_SURFACE_TYPE` GRAVEL / GRASS / SAND / SNOW / ICE / KERB on those keys. ROAD and KERB values unchanged.
- Profiles `rally_loose` / `rally_firm`: offroad (GRAVEL, GRASS, SAND, SNOW) FRICTION 0.06 lower / higher than
  rally, everything else as rally; `circuit` unchanged.
- Crease angle (only with `--shared-corners`): default 30 degrees, CLI `--crease DEG`.
- Offroad smoothing: keys GRAVEL, GRASS, SAND, SNOW; heights only (GTA z), at most `--smooth-offroad` metres
  (default 0.05, 0 = off) from the original; corners used by any other key never move.
- Protocol v13: `LinkState` gains `float surfaceGrip[4]` then `uint32_t surfaceTypes` (wheel i in byte i: 0 unknown,
  1 road, 2 kerb, 3 grass, 4 gravel, 5 sand, 6 snow, 7 ice, 8 other) after `carName`: 264 bytes.
- The user's rebuild goes to layout `lite2` (the installer keeps building `lite` for new installs).
- No Rockstar data in the repo; tests use hand-made meshes.

## Review Focus
- The seam between an offroad mesh and a road mesh after smoothing: no crack (test in Task 3).
- Bumpy terrain must keep sharing corners (file size, AC memory): the existing "much smaller file" test stays green
  with the crease on (Task 2).
- A wheel on a surface CSP can't classify, or an AC app without the fields: F7 says unknown, nothing breaks (Task 4).
- Rebuilding into `lite2` leaves `lite` untouched: `write_track` writes only into the named layout (Task 3 test).
- Smoothing next to steep offroad faces kept drivable (rocks under the step height): moves stay within the cap
  (Task 3 test).

---

### Task 1: Surfaces - the split, new values, CSP surface types, two more profiles

**Files:** Modify `tools/surfacegen/surfacegen/materials.toml`, `tools/surfacegen/surfacegen/track.py`;
Test `tools/surfacegen/tests/test_surfaces.py`, `tools/surfacegen/tests/test_profile.py`

**Interfaces:** Produces `track.PROFILES` with keys `rally`, `rally_loose`, `rally_firm`, `circuit` (`surfacegen.profile
--profile` choices follow it); `surfaces_ini(keys, profile)` as now.

- [ ] **Step 1: Failing tests:**
  `test_sand_paths_are_gravel_beaches_stay_sand`: `classify(tri(mat=m), load_table())` is `"GRAVEL"` for
  `SAND_TRACK`, `SAND_COMPACT`, `DIRT_TRACK`, `GRAVEL_SMALL`; `"SAND"` for `SAND_LOOSE`, `SAND_WET`, `SAND_DRY_DEEP`.
  Rewrite `test_rally_profile_...` (test_profile.py) to the new values: GRAVEL has `FRICTION=0.72`, `DAMPING=0`,
  `_EXT_SURFACE_TYPE=GRAVEL`, `_EXT_PERLIN_NOISE=1`; GRASS `FRICTION=0.7`, `DAMPING=0.02`; SAND `FRICTION=0.68`,
  `DAMPING=0.04`; ROAD `FRICTION=0.99`; then `--profile rally_loose` gives GRAVEL `FRICTION=0.66` and
  `rally_firm` `FRICTION=0.78`; `circuit` still has `FRICTION=0.6`.
  `test_offroad_never_draggy_or_too_bumpy`: for every profile except circuit, every offroad section has
  DAMPING <= 0.04 and SIN_HEIGHT <= 0.01.
- [ ] **Step 2:** `cd tools/surfacegen && python3 -m pytest -q tests/test_surfaces.py tests/test_profile.py` -> FAIL.
- [ ] **Step 3:** `materials.toml`: exact entries `SAND_TRACK = "GRAVEL"`, `SAND_COMPACT = "GRAVEL"` (exact beats
  the `SAND*` prefix). `track.py`: RALLY values per Global Constraints (keep the dict style; float formatting must
  give `FRICTION=0.7` for 0.70), `_EXT_SURFACE_TYPE` on GRASS/SAND/GRAVEL/SNOW/ICE/KERB in every profile,
  RALLY_LOOSE / RALLY_FIRM derived from RALLY (frictions rounded to 3 decimals, so 0.72 - 0.06 prints 0.66). Unknown keys are ignored by AC, so no extended physics is needed.
- [ ] **Step 4:** Same command -> PASS; full `python3 -m pytest -q` in tools/surfacegen -> PASS. Commit.

### Task 2: Sharp edges keep their own normals (shared corners with a crease angle)

**Files:** Modify `tools/surfacegen/surfacegen/bulk.py` (`_with_normals`, `_chunks`, `write_kn5`),
`tools/surfacegen/surfacegen/cli.py`; Test `tools/surfacegen/tests/test_bulk.py`

**Interfaces:** Produces `bulk._with_normals(va, t, shared=False, crease_deg=30.0) -> BulkMesh`,
`bulk.write_kn5(..., shared_corners=False, crease_deg=30.0)`, CLI `--crease` (float, default 30).

- [ ] **Step 1: Failing tests:**
  `test_shared_corners_keep_sharp_edges_sharp`: flat road (AC space y up) `[0..4] x [0..1]` at y 0, a vertical 0.3 m
  step face at x 4, a 0.3 m wide strip below it (`[4..4.3]` at y -0.3; the bridge-joint case measured at 63
  degrees), all one ROAD mesh, `write_kn5(..., shared_corners=True)`: every vertex of the two flat parts has a
  normal within 1 degree of straight up; the step face's normals are horizontal.
  `test_shared_corners_still_average_gentle_bends`: two road faces meeting at a 10 degree bend share their edge
  corners (one vertex per corner, normal in between).
  Existing `test_shared_corners_same_triangles_much_smaller_file` stays as is (must still pass).
- [ ] **Step 2:** `python3 -m pytest -q tests/test_bulk.py -k shared` -> the new tests FAIL.
- [ ] **Step 3:** In `_with_normals(shared=True)`: per vertex a reference normal = area-weighted average of its
  faces within 45 degrees of up (all its faces if none are); a corner whose face normal is more than `crease_deg`
  from its vertex's reference keeps its own vertex and face normal (keyed like the unshared path: corner + quantised
  normal); the shared vertex's normal = area-weighted average of the corners that stayed. NumPy only (bincount), no
  Python loops over triangles (the million-triangle speed test must still pass). Thread `crease_deg` through
  `_chunks` and `write_kn5`; `cli.py` passes `--crease`.
- [ ] **Step 4:** Full `python3 -m pytest -q` -> PASS. Commit.

### Task 3: Smoother offroad (bounded height smoothing) and the lite2 rebuild

**Files:** Modify `tools/surfacegen/surfacegen/bulk.py`, `tools/surfacegen/surfacegen/cli.py`;
Test `tools/surfacegen/tests/test_bulk.py`, `tools/surfacegen/tests/test_track.py`

**Interfaces:** Produces `bulk.smooth_offroad(s: Soup, keys: np.ndarray, max_move: float, passes: int = 4) ->
tuple[Soup, int]` (new soup with moved z, number of corners moved); CLI `--smooth-offroad` (float m, default 0.05).

- [ ] **Step 1: Failing tests:**
  `test_smoothing_rounds_a_sharp_offroad_edge_within_the_cap`: a 10 x 10 GRASS grid (1 m cells, z 0) with one corner
  at z 0.20: after `smooth_offroad(..., 0.05)` that corner is lower by more than 0.02 and at most 0.05; no corner
  moved more than 0.05; x and y of every vertex unchanged.
  `test_smoothing_never_moves_roads_or_their_edges`: a ROAD strip sharing an edge with a bumpy GRAVEL patch: every
  vertex used by a ROAD triangle has its original z; GRAVEL-only corners moved.
  `test_smoothing_keeps_steep_offroad_faces_within_the_cap`: a 0.3 m rock step inside GRASS: no corner moves more
  than the cap.
  `test_smoothing_off`: `max_move=0` returns the soup unchanged and 0.
  `test_cli_builds_a_second_layout_beside_the_first` (test_track.py): build `--layout lite` then `--layout lite2`
  into the same folder: `lite/` files unchanged (bytes), `lite2/` written; the log says how many offroad corners
  were smoothed.
- [ ] **Step 2:** `python3 -m pytest -q tests/test_bulk.py tests/test_track.py -k "smooth or second_layout"` -> FAIL.
- [ ] **Step 3:** `smooth_offroad`: fixed = every vertex of a triangle whose key isn't GRAVEL/GRASS/SAND/SNOW;
  neighbours from triangle edges; each pass moves free vertices half way to their neighbours' mean z; after each
  pass clamp to original z +- max_move. In `cli.main` call it after `ramp_kerbs` and before `simplify`, log
  `smoothed N offroad corners (at most X cm)`.
- [ ] **Step 4:** Full `python3 -m pytest -q` -> PASS. Commit.

### Task 4: F7 shows the ground under each wheel (protocol v13); docs

**Files:** Modify `common/link_protocol.h`, `csp/GtaLink/link_layout.lua`, `csp/GtaLink/GtaLink.lua`,
`tools/linkpeek.py`, `gta/src/link_client.hpp/.cpp`, `gta/src/puppet.cpp`; Test `tests/test_seqlock.cpp`,
`tools/tests/test_linkpeek.py` (layout-match and Lua-layout tests run as they are), `tests/test_puppet.cpp`

**Interfaces:** Produces `LinkFrame::surfaceGrip[4]` (float, 0 = unknown) and `LinkFrame::surfaceType[4]`
(uint8, codes per Global Constraints); `std::string groundLine(const LinkFrame&)` in `puppet.cpp` (or a small
helper beside it).

- [ ] **Step 1: Failing tests:** `static_assert(sizeof(LinkState) == 264)` and the `surfaceGrip` offset 244 in
  test_seqlock.cpp; test_linkpeek: SIZE 264, 66 slots; test_puppet
  `"F7 shows the ground under each wheel"`: a frame with types {4, 4, 3, 3} and grips {0.72, 0.72, 0.70, 0.70}
  -> F7 shows `ground FL gravel x0.72  FR gravel x0.72  RL grass x0.70  RR grass x0.70`; all zero -> `ground: unknown`.
- [ ] **Step 2:** `cmake --build build -j8 && ctest --test-dir build`, `python3 -m pytest -q tools/tests` -> FAIL.
- [ ] **Step 3:** Header, Lua layout string and linkpeek FMT get the two fields; `LINK_VERSION` and `M.VERSION` 13.
  GtaLink.lua fills them each frame from CSP's wheel state (surface type and grip fields, each read in a `pcall`;
  CSP's own type names mapped to the codes; missing = 0). link_client copies them into LinkFrame; puppet's F7 block
  draws the ground line above the steering status (y 0.68).
- [ ] **Step 4:** All tests PASS (ctest, tools/tests, tools/surfacegen); winchk on main.cpp/puppet.cpp. Commit.
- [ ] **Step 5: Docs:** install.md (offroad surfaces, profiles, `--crease`, `--smooth-offroad`, the lite2 rebuild
  command), changelog, status (track builds: the lite2 command; open list: offroad and the bridge joints), the
  roadmap page (Hebe007/AC-X-GTA-PROGRESS index.html: offroad and bridge fix built, being tested). Commit, push.
