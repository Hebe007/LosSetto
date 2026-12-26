# Car Matching and Tidier F6 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Shift+F8 (or F8 with the F6 switch on) links a GTA lookalike of the AC car; F6 sections start closed,
remember which are open, most used first.

**Architecture:** A portable matcher (`gta/src/car_match.hpp/.cpp`): a lookalike list (built in, plus the player's
own `Documents\GtaAcLink\car_match.txt` first) and a fallback by kind. The AC app reads the car's `ui/ui_car.json`
(new `csp/GtaLink/link_carinfo.lua`, pure and tested under LuaJIT) and sends name, brand, tags, power, weight and
year (protocol v14). The Puppet picks the model on linking; SettingsMenu headings become open/close rows.

**Tech Stack:** C++20 + doctest, CSP Lua (LuaJIT tests through pytest), CMake.

**Spec:** `docs/superpowers/specs/2026-11-28-car-matching-design.md`

## Global Constraints
- Protocol v14: `LinkState` gains, after `surfaceTypes` (offset 264): `uint32_t carTitle[12]` (48 chars),
  `uint32_t carBrand[6]` (24), `uint32_t carTags[16]` (64: the ui class then the tags, lowercase, comma-separated),
  `float carBhp`, `float carKg`, `uint32_t carYear` -> 412 bytes; strings packed like `carName` (4 chars per word,
  first in the lowest byte, 0 after the end).
- List format (built-in and `car_match.txt`): one rule per line, `words ... = gta_model`, `#` comments; a rule
  matches when every word is in "brand name folder" (lowercase); the rule with the most words wins; the player's
  file is searched before the built-in list.
- Kinds, in this order: drift (tag/name "drift"), rally ("rally"), truck (tags truck/suv/pickup/van, or >= 2000
  kg), classic (tags vintage/classic, or a year before 1985), race (class "race", tags race/gt3/gt2/lmp), muscle
  (tag muscle, or brand ford/chevrolet/dodge/plymouth/pontiac/shelby with >= 300 bhp), super (>= 550 bhp, or >= 0.4
  bhp/kg), compact (< 1050 kg and < 180 bhp), else sports. Each kind has a pool of GTA models; the pick is a stable
  hash of the AC car's folder name (the same AC car always gets the same GTA car).
- Shift + the link key (F8) = link with the lookalike once; F6 "GTA car like the AC car" (`match_car`, off) makes
  F8 do it always. Linking from inside a GTA car keeps that car. A lookalike that can't be spawned falls back to the
  configured `model`.
- F7 shows "car: <AC name> -> <model> (list | kind: drift)".
- F6: headings are rows; Enter (or Left/Right) on one opens or closes it; all closed by default; the open ones are
  saved as `menu_open` (comma-separated titles) in settings.ini. Order: World, Car, Steering, Races, Police, Drift
  scoring, GUI, Fuel, Hits, GTA dashboard.

## Review Focus
- An AC car whose ui_car.json is missing or broken (mod cars): name from CSP, no tags -> still a sensible match.
- Names and tags longer than their fields, or with non-ASCII characters: cut cleanly, no garbage in GTA.
- A rule in car_match.txt naming a model GTA doesn't have: falls back to the configured model, says so.
- F6 opened with every section closed: the selection lands on the first heading, Up/Down move between headings.
- An older settings.ini without `menu_open`: everything closed, nothing breaks.

---

### Task 1: The matcher

**Files:** Create `gta/src/car_match.hpp`, `gta/src/car_match.cpp` (add to `gtalogic`), `tests/test_car_match.cpp`
(add to tests/CMakeLists.txt)

**Interfaces:** Produces `struct CarInfo { std::string id, name, brand, tags; float bhp = 0, kg = 0; int year = 0; };`
`struct MatchRule { std::vector<std::string> words; std::string model; };`
`std::vector<MatchRule> parseMatchList(const std::string& text);` `const std::vector<MatchRule>& builtInMatchList();`
`struct CarMatch { std::string model, why; };`
`CarMatch matchCar(const CarInfo& car, const std::vector<MatchRule>& own);` (own rules first, then built-in, then kind)
`std::string carKind(const CarInfo& car);`

- [ ] **Step 1: Failing tests:**
  `"car match: the list - BMW M3 E30 is the Sentinel Classic"`: `{"bmw_m3_e30","BMW M3 E30","BMW","street"}` ->
  `sentinel3`, why contains "list".
  `"car match: the most specific rule wins; the player's own list first"`: rules "toyota supra = jester3" and
  "toyota supra a90 = jester4": "Toyota Supra A90" -> jester4; own list "supra = elegy" -> elegy.
  `"car match: kinds"`: drift tag -> pool of drift; 2200 kg -> truck; year 1970 -> classic; class race -> race;
  Ford 450 bhp -> muscle; 650 bhp -> super; 900 kg 120 bhp -> compact; else sports; why "kind: <kind>".
  `"car match: the same AC car always gets the same GTA car"`: two calls equal; two different folders of the same
  kind may differ.
  `"car match: no info at all - a sports car"`: empty CarInfo -> a sports-pool model.
  `"car match list: comments, blanks, bad lines skipped"`.
- [ ] **Step 2:** build + `./build/tests/test_car_match` -> FAIL (missing).
- [ ] **Step 3:** Implement; the built-in list as a text constant parsed once (popular AC cars with clear GTA
  lookalikes only; every entry a real GTA model name).
- [ ] **Step 4:** PASS; commit.

### Task 2: The AC app sends the car (protocol v14)

**Files:** Create `csp/GtaLink/link_carinfo.lua`, `tools/tests/test_lua_carinfo.py`; Modify
`common/link_protocol.h`, `csp/GtaLink/link_layout.lua`, `csp/GtaLink/GtaLink.lua`, `tools/linkpeek.py`,
`gta/src/link_client.hpp/.cpp`; Test `tests/test_seqlock.cpp`, `tools/tests/test_linkpeek.py`,
`tests/test_link_client.cpp`

**Interfaces:** Produces `LinkFrame::carTitle, carBrand, carTags` (std::string), `carBhp, carKg` (float),
`carYear` (int); Lua `M.fromUi(ui, id, name, tags) -> {title, brand, tags, bhp, kg, year}` (ui: the decoded
ui_car.json table or nil; name/tags: CSP's ac.getCarName / ac.getCarTags) and `M.words(s, n)` (uint32 words).

- [ ] **Step 1: Failing tests:** seqlock: size 412, offsets carTitle 264, carBrand 312, carTags 336, carBhp 400,
  carKg 404, carYear 408. linkpeek: SIZE 412, 103 slots, decode gives title/brand. link_client: a state with those
  fields -> LinkFrame strings and numbers, non-printable characters replaced. Lua: `fromUi` with
  `{name="BMW M3 E30", brand="BMW", class="street", tags={"Drift","RWD"}, specs={bhp="195bhp", weight="1,200kg"},
  year=1986}` -> title "BMW M3 E30", tags "street,drift,rwd", bhp 195, kg 1200, year 1986; `fromUi(nil, ...)` uses
  the CSP name and tags; a 100-character title is cut to 48.
- [ ] **Step 2:** run ctest + `python3 -m pytest -q tools/tests` -> FAIL.
- [ ] **Step 3:** Implement; GtaLink.lua reads `ac.getFolder(ac.FolderID.ContentCars)..'/'..ac.getCarID(0)..
  '/ui/ui_car.json'` once (io.load + JSON.parse in pcalls) and writes the fields with the car name.
- [ ] **Step 4:** PASS; luajit parses GtaLink.lua; commit.

### Task 3: Linking the lookalike

**Files:** Modify `gta/src/game.hpp`, `gta/src/game_shv.hpp/.cpp`, `gta/src/puppet.hpp/.cpp`, `gta/src/main.cpp`;
Test `tests/test_puppet.cpp`

**Interfaces:** Consumes Task 1 and Task 2. Produces `virtual bool linkMatchKeyPressed() { return false; }` on
`Game` (ShvGame: the link key with Shift held; plain linkKeyPressed then doesn't fire);
`PuppetOptions::matchCar` (bool, false), `PuppetOptions::matchList` (std::vector<MatchRule>).

- [ ] **Step 1: Failing tests:** `"Shift+F8 links the GTA lookalike of the AC car, F8 the usual one"`;
  `"F6 'GTA car like the AC car' on: F8 links the lookalike"`; `"a lookalike GTA can't spawn: the usual car, and
  it says so"`; `"F7 shows the match and why"`.
- [ ] **Step 2:** FAIL. **Step 3:** Implement; main.cpp loads car_match.txt from Documents\GtaAcLink (missing:
  none), `match_car` from the ini, the F6 line under Car. **Step 4:** PASS, winchk game_shv.cpp main.cpp; commit.

### Task 4: F6 sections; docs

**Files:** Modify `gta/src/settings.hpp/.cpp`, `gta/src/main.cpp`; Test `tests/test_race.cpp`

**Interfaces:** Produces `SettingsMenu::setOpenSections(const std::string& csv)`; saves `menu_open`.

- [ ] **Step 1: Failing tests:** `"settings menu: sections start closed, Enter opens one, the open ones are
  remembered"` (open: lands on the first heading; Down goes to the next heading; Enter opens "Hits": its rows
  show and can be changed; saved["menu_open"] == "Hits"; a new menu given "Hits" starts with it open); the old
  "headings are skipped" test rewritten to open the sections first.
- [ ] **Step 2:** FAIL. **Step 3:** Implement (closed sections' rows hidden; a heading shows +/- ); main.cpp:
  sections reordered per Global Constraints, `menu_open` loaded. **Step 4:** PASS; ctest; winchk; commit.
- [ ] **Step 5: Docs:** install.md (car matching, Shift+F8, car_match.txt, F6 sections), changelog, status, the
  roadmap page (working on, new since the video, update log line and count). Commit, push.
