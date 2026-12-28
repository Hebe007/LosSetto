# Install and run Los Setto

**Just want to play?** 1. [Script Hook V](#script-hook-v), 2. [Content Manager and CSP](#content-manager-and-custom-shaders-patch-csp),
3. [the setup](#with-the-players-zip-setupbat), 4. [run it](#run). Building the script yourself is for developers.

## First: what Los Setto needs
Have both already? Go on to [the setup](#with-the-players-zip-setupbat). Both are free; only get them from the pages below.

### Script Hook V
Lets GTA V load mods like this one.

1. Close GTA V. Go to [dev-c.com/gtav/scripthookv](https://www.dev-c.com/gtav/scripthookv/) and click **Download**, near
   the bottom of the page.
2. Open your GTA V folder, the one with `GTA5_Enhanced.exe` in it:
   - **Steam:** right-click GTA V, Manage, Browse local files.
   - **Epic:** Library, the three dots at GTA V, Manage, the folder icon at Installation.
   - **Rockstar Games Launcher:** Settings, GTA V, Open at the installation folder.
3. Open the zip and copy two files from its `bin` folder into that folder: `ScriptHookV.dll` and `xinput1_4.dll`.
   (`dinput8.dll` does the same job for the older GTA V Legacy and does nothing on Enhanced. `NativeTrainer.asi` is a
   cheat menu. Los Setto doesn't need either.)
4. Turn **BattlEye** off for GTA V, or no mod loads. Rockstar Games Launcher: Settings, GTA V; Steam (launch options) and
   Epic (additional command line arguments): `-nobattleye`.

**Every GTA update needs a new Script Hook V.** If GTA shows a Script Hook V error after an update, wait until the page has
a new version and copy the two files again. It closes the game when you go into GTA Online: story mode only. To play
online, take `xinput1_4.dll` out of the folder and turn BattlEye on again.

### Content Manager and Custom Shaders Patch (CSP)
Content Manager is a better launcher for Assetto Corsa. CSP is the patch that lets apps like ours move the car.

1. Start Assetto Corsa once from Steam and close it again, so it makes its settings.
2. Go to [acstuff.club/app](https://acstuff.club/app/) and click **Download directly**. Unzip it to a folder of its own and
   start `Content Manager.exe`. The first time it asks where Assetto Corsa is; it usually finds it by itself. The free
   version is all you need.
3. In Content Manager: **Settings** (top right), then **Custom Shaders Patch**, then **Install**. Take the recommended
   version; Los Setto is tested with 0.2.11. No Install button, or it fails? Get the recommended version from
   [acstuff.club/patch](https://acstuff.club/patch/) and drag the zip onto Content Manager's window.
4. Start any car on any track from Content Manager. If that works, you're ready for Los Setto.

## Build the GTA script (once, and after each `git pull` that changes `gta/` or `common/`)
Needs Visual Studio 2022 or newer with **Desktop development with C++**. No ScriptHookV SDK is needed: `gta/shv`
declares the few ScriptHookV functions the script uses. (Players don't need any of this: the release zip has the
finished script.)

Open **Developer PowerShell for VS** (Start menu), then:

    cd <the folder you downloaded the code to>
    cmake -S . -B build -A x64
    cmake --build build --config Release --target GtaAcLink

Result: `build\gta\Release\GtaAcLink.asi`.

## Updating (after any change)
In Developer PowerShell for VS, from the repo folder: `.\tools\update.ps1` (set your GTA and AC folders at the
top of the script once). It pulls, builds, installs the GTA script and the AC app, and checks each step.

## Install
1. **GTA:** copy `build\gta\Release\GtaAcLink.asi` and `gta\gta_link.ini` into the GTA V folder
   (next to `GTA5_Enhanced.exe` and `ScriptHookV.dll`).
2. **Assetto Corsa:** copy the folder `csp\GtaLink` to `<AC>\apps\lua\GtaLink`
   (so `<AC>\apps\lua\GtaLink\manifest.ini` exists).

### With the player's zip (setup.bat)
The setup finds GTA V (Steam, Epic, Rockstar Games Launcher; Enhanced first, Legacy with a warning and a question,
the Microsoft Store / Game Pass copy with a warning) and Assetto Corsa, installs everything, builds the track, and
registers **Los Setto** in Windows Settings > Apps. Uninstall from there or with `uninstall.bat`: it removes the GTA
script (and `gta_link.ini` and its logs), the AC app, the AC track and `%LOCALAPPDATA%\GtaAcLink`, then asks
whether to delete `Documents\GtaAcLink` too (default no). ScriptHookV and CSP stay, and so do other layouts of the
track that you built yourself. The setup's record of what it installed: `%LOCALAPPDATA%\GtaAcLink\install.json`, its
log: `setup_log.txt` next to it.

- Nothing has to be installed first except the games, ScriptHookV and CSP: the collision reader is built with a
  .NET SDK that is downloaded into the work folder and deleted afterwards.
- It asks for administrator rights only if the game folders are protected.
- The track gets a stamp (`gta_ls\lite\los_setto_track.json`). Running the setup again offers a rebuild when the
  track is from an older Los Setto or GTA was updated since; `setup.bat -RebuildTrack` always rebuilds, with the
  newest CodeWalker.
- **BattlEye must be off** for GTA V or no mod loads (story mode only): Rockstar Games Launcher: Settings, GTA V;
  Steam (launch options) and Epic (additional command line arguments): `-nobattleye`.
- Other options: `-NoTrack`, `-Yes` (no questions), `-GtaDir "..."`, `-AcDir "..."`.

To pack the zip yourself: build the GTA script and the track builder as in `.github/workflows/build.yml`, then
`installer\pack.ps1`. When the track builder or the collision reader changes what the track is like, raise
`$TrackVersion` in `installer\common.ps1`, so players are offered a rebuild.

## Run
1. Start AC on track **gta_ls**, layout **lite** (Practice) through Content Manager, windowed or borderless.
2. In AC, open the **GTA Link** app from the app sidebar. It should say `publishing` and the update count should climb.
3. Optional check: `python tools\linkpeek.py` should print `magic OK` with the position changing while you drive.
4. Start GTA V story mode, then press **F8**:
   - **on foot**: a new GTA car (`model` in the ini) appears where the AC car is;
   - **in a GTA car**: the AC car is moved to that car and the link uses it (handy with a trainer: spawn or
     teleport, then F8). If CSP refuses to move the AC car, it falls back to a new car at AC's position.
   The GTA Link window in AC also has teleport buttons (edit `places.lua` to add your own spots).
5. **F9** puts the AC car back on its wheels at your current spot (also automatic if you fall through the map).
   **F7** shows diagnostics. **F8** again (or getting out of the car) turns the link off. Reset the car in AC if you fall off the map.

## Keys
Change them in the game: F6, **Keys**, Enter on a line, then press the new key (Esc keeps the old one). It works at once
and is saved in `settings.ini`. A key Los Setto already uses is refused. The menus' own keys (arrows, Enter) can only be
changed in `gta_link.ini` (`key_menu_up`, ...), and so can all the others (`key_link`, `key_reset`, ...; restart GTA after).

| Key | Does |
|---|---|
| F6 | settings menu: hits, steering, car, races, drift, fuel, telemetry; changes apply at once |
| F7 | diagnostics |
| F8 | link / take over the GTA car you're in |
| F5 | rewind: back about 5 s along the road you drove, standing still (again: further) |
| F9 | put the AC car back on its wheels here |
| F10 | police chase: 3 stars, 4 stars, 5 stars, off |
| F11 | race menu (or cancel a race / a route recording) |
| arrows, Enter | in the F6 and F11 menus (GTA's phone is blocked while a menu is open) |

## Features
- **Hits:** GTA traffic, pedestrians and police push and spin your AC car (`hit_strength`, `hit_sideways`, `hit_spin`).
  The AC app learns how strongly to apply spin by itself (shown in its window as "hit spin: gain").
  Cars scraping along each other also drag and turn each other (`hit_friction`, 0 = off). When wheels clip as cars
  pass, GTA shoves along the road; such hits are pushed the way the two car bodies can push instead (F7: "snags").
- **Tyres:** spike strips and shot tyres blow the same tyre in AC; **Repair now** in the AC app fixes them.
- **Big jumps:** for about a second after landing a big jump (0.25 s or more in the air, or a 5 g blow from below),
  the AC app adds a damper at each wheel so the suspension settles instead of bouncing on and on. Normal driving,
  kerbs and small hops are untouched. "Calm the suspension after big jumps" in the AC app switches it off; the window
  counts the big landings and shows "settling" while it works.
- **Police pursuit (F10):** F10 goes 3 stars, 4, 5, off. During an F10 chase GTA's police cars are kept away and
  the script's own pursuit cars come from just behind you (out of sight; 2 at 3 stars, 3 at 4), with more power the
  further back they are (`police_catch_up`). While one of them can see you (within 150 m, nothing in the way) it's a
  pursuit: cars left behind are brought up behind you again (`police_jumps` per minute), and they ram you and cut
  across in front of you. Out of their sight for 2 s they search: a red circle on the map round where they last saw
  you (`police_lose_distance`, 150 m); outside it and unseen for 10 s (+5 s a star: `police_lose_seconds`) you've
  lost them. Your hits damage them: a hard one smokes the engine, a very heavy one wrecks it or sets it on fire; a
  new car comes 5 s later. From 4 stars: roadblocks about 500 m ahead (every 60 s; at 5 stars every 40 s with a spike
  strip in the gap); police cars slow down to get through them. Heat (`police_heat`, on): a star more after 90 s in
  pursuit or 3 wrecked cars, up to 5. 5 stars builds up: 3 cars, a faster 4th after 45 s, all faster after 90 s, a
  5th from ahead after 3 minutes. Started standing still, you get 8 s to get going. Stopped with a police car next to
  you for 5 s: busted (`police_busted`). GTA's helicopters at 4 stars or more. A wanted level GTA gives you itself
  brings GTA's own police as usual; `police_pursuit=0` gives GTA's own police back. F6 "Police info" shows a line
  per car (distance, sight, damage, what it's doing).
- **Heavy vehicles:** as a van, truck, bus or train the AC car gets heavier (`vehicle_weight`, up to 3x) and can't go
  faster than that kind of vehicle (`vehicle_top_speed`: vans 160, utility and military 140, trains 130, buses and
  lorries 115, industrial 95 km/h). A small vehicle in those classes (a lawnmower, golf cart, forklift: under 2 t in
  GTA's handling data) counts as an ordinary car instead (own weight, no top speed limit).
- **Races (F11):** to the map waypoint, or along a route you recorded by driving it (far from its start: you're
  taken there). A route that ends at its
  start is a **circuit** (laps). 0 opponents = **time trial**. **Their car**: one model, or a mixed group (tuners, sports, muscle, super, everything: a new random pick every
  race, nobody twice; default mixed sports). Opponents' driving: easy, medium (default), hard, chaotic
  (easy and medium don't overtake on the wrong side and have less power and top speed; `race_difficulty` 0..3).
  With F6 Traffic at 0, medium and up use the whole road (easy keeps its lane).
  Best time, the time at each checkpoint (live `+/-` against your best) and best lap are saved per route and AC car
  (`race_records.txt`: "Route 1 x3 @ ks_bmw_m1"; times from before this were saved without a car and aren't shown).
  A new route is named right after recording (GTA's on-screen keyboard; Esc keeps "Route 3 (2.1 km)"). With a saved
  route chosen in the menu, **Rename this route** and **Delete this route** (Enter twice) manage it; its best times
  go with it. **The race director** sets every opponent's speed once a second: slower before sharp corners (what a
  real car could do there, GTA's AI otherwise corners far too fast), on straights your own pace (recorded at every
  point of the route as you race, saved per route and AC car in `race_pace.txt`, your best run is the one they go
  by; waypoint races use the corner rule and your top speed so far), the pack held together (a car well ahead eases
  off, one well behind gets a bit more; `race_catch_up` = "Pack strength" scales it), and a big gap out of your sight
  closed by level (easy waits for you, medium and hard partly, chaotic never). Opponents defend (move across when
  you close in from behind) and attack (aim beside you from right behind), also against each other. The race line
  shows the gaps to the cars ahead and behind in seconds; F6 "Race director info" shows a line per opponent.
  You start on a grid two wide, at the back by default (**Your start** in the menu: back, middle,
  front; `race_start` 0/1/2); a narrow street lines them up one behind the other. Your car is held still until GO
  (the AC app). Opponents far behind get up to +150% power (`race_catch_up`, up to 3 in F6) and rejoin 100 m
  behind you after 200 m back for 4 s.
- **Drift tracks (F11):** in the race menu, **record a new drift track** (just before "record a new route"):
  Enter, drive the track, **Up** starts a drift zone and Up again ends it, Enter at the finish saves it. Choose it
  in the menu and Enter: no opponents, a countdown, then from the start to the finish your drift points count (the
  normal drift scoring, also with drift scoring off in F6), and **inside a zone they count double**. Your best score
  per track and AC car is kept (`drift_track_best.txt` in Documents\GtaAcLink); renaming or deleting the track takes it
  along.
- **Drift scoring:** points from your AC car's real slide angle and speed; the multiplier grows the longer you
  drift and with each change of direction; a crash (losing speed hard, not scraping past) or a spin loses the
  combo; F6 "Reset drift total and best combo" starts the counting again. A drift starts at 20 degrees and keeps
  going down to 10 (`drift_start_angle`, `drift_min_angle`, F6). A reset, teleport or race start banks a running
  combo. Best combo and total are saved (`drift_best.txt`: best, then total).
- **Fuel:** the AC car's own fuel. Low fuel shows the nearest gas station (its blip flashes, GPS route); stop next
  to a pump to refuel, paid from your character's money (`fuel_price`, 0 = free). AC has to use fuel: in
  Content Manager set the fuel rate above 0.
- **GTA dashboard:** in first person, GTA's rev needle shows AC's real rpm (F6 "Rev dial ends at" per car, asked
  the first time) and the speedometer shows AC's speed. GTA has no natives for
  these, so they are written into the GTA car's memory; where they are is found in GTA's code at the first link
  (patterns from Script Hook V .NET Enhanced). If this GTA version doesn't match, F7 says so and GTA keeps its own.
- **Steering:** GTA's front wheels turn as far as AC's really do (measured by the AC app), against the GTA car's own
  steering lock, so they no longer reach full lock early; the cabin steering wheel follows GTA's wheels.
- **Telemetry panel:** gear, speed, real rpm (yellow/red near the limit), pedals, tyre temperatures (blue cold,
  green right, orange/red hot), pressures, wear, fuel, ABS/TC, boost.

## Your files: `Documents\GtaAcLink`
- `settings.ini`: what the F6 menu saved. It overrides `gta_link.ini` (which sits in Program Files and needs
  admin rights to edit). Delete a line to go back to `gta_link.ini`'s value.
- `race_routes.txt` (one route per line, `name|points`; the F11 menu renames and deletes them), `race_records.txt` (best
  times), `race_results.txt` (every race), `drift_best.txt` (best combo, then the drift total),
  `drift_track_best.txt` (drift tracks: best score per track and AC car).
- For reporting trouble: `gta_link_resets.txt` (every automatic reset: when, where, why), `gta_link_bumps.txt`
  (every jolt your car met at speed: where, how fast, which way, how hard, what was under the wheels and whether
  GTA's road is at the same height there), `gta_link_steps.txt` (what the last link did, step by step).

## On-screen messages
- `waiting for Assetto Corsa`: AC stopped sending (closed, paused, loading). The GTA car is frozen; it resumes by itself.
- `Off the map - reset the car in Assetto Corsa`: the AC car is more than 5 m below GTA's ground.
- `the car was teleported`: something (e.g. the trainer) moved the GTA car; the link turned off. F8 to link again.

## Settings (`gta_link.ini`)
- `model`: the GTA car that represents yours (default `sultan`).
- `height_trim`: extra metres to raise (+) or lower (-) the GTA car. The height is matched automatically from both
  cars' wheels; use this only for fine-tuning.
- `frozen`: `1` GTA physics never moves the car, so trees, poles and walls that only GTA has can't
  shove or flip it; wheels may not animate. `0` (default) lets GTA physics act between updates.
- `steer_invert`: `1` if GTA's front wheels turn the opposite way to AC's.
- `steer_match`: `1` (default) GTA's front wheels turn to AC's real front-wheel angle (the AC app measures it), up to
  the GTA car's own steering lock (read from GTA's memory). F7 shows `front wheels ... (matched)` when this works.
- **Measured steering:** when you link a car standing still, GTA's steering sweeps full left, full right and back
  for 2 s by itself (a calibration, like a wheel at start-up; your own wheel doesn't move): the script finds where GTA
  keeps each front wheel's angle and how much of what it's asked this GTA car shows, and corrects for it, so every
  GTA car turns its wheels as far as AC's. If GTA doesn't move its wheels standing still, it's found from your
  steering in the first seconds of driving, and standing still the script sets the wheels itself. Saved per GTA
  build in `settings.ini` `[memory]`; F7 shows "steering measured (slot ..., GTA shows x0.62)".
  `wheel_turn_seen`: `1` (default) GTA's wheels at exactly AC's angle once measured (F6 "Wheel turn"); to taste.
- `wheel_turn`: `1.5` (default; only when the wheels aren't measured) GTA's front wheels turn 1.5 x as far as AC's really do (at 1 they looked far too
  small in GTA); set it by eye in F6.
- `steer_soft_end`: `1` (default) with a big wheel turn GTA's steering eases off smoothly towards its end, so GTA's
  full lock comes when AC's wheels are at full lock; `0` = evenly all the way (GTA's end comes earlier).
- `steer_full_lock`: `0` (default); `1` raises the GTA car model's steering lock when AC's wheels turn further (drift
  cars) while you're linked. Off by default: GTA turned its wheels less, not more, with a raised lock.
- `steer_scale`: only when the wheels aren't matched (`steer_match=0`, or GTA's lock unknown): lower it (e.g. `0.5`)
  if GTA's wheels reach full lock long before yours; raise it if they turn too little.
- `steer_offset`: centre correction (`+` = left), e.g. `0.05` if GTA's wheels point slightly right when you drive straight.
- `engine_audio`: `voltic` (default) keeps the GTA engine running with an electric car's near-silent sound so
  the dashboard works; `off` turns the engine off (silent, dashboard dark).
- `pedals`: `1` (default) passes AC's throttle and brake to GTA (rev counter moves, brake lights); `0` = off.
  While the rev needle shows AC's rpm (`dash_rpm`), GTA's engine gets no throttle (it isn't needed then).
- `dash_rpm` / `dash_speed`: `1` (default) GTA's rev needle / speedometer show AC's; `0` = GTA's own.
  `dash_rpm_real`: `1` (default) the needle at the real rpm; set **Rev dial ends at (this car)** in F6 to the number
  at the end of that car's dial (7000 for most, 10000 for some); `0` = AC's limiter at the end of the dial.
  `dash_rpm_ask`: `1` (default) a car whose dial Los Setto doesn't know (about 50 are built in) and that isn't saved
  yet asks for it once when you link it; what you save yourself always comes first. While it
  asks, GTA's needle is held where that number should be (Up/Down move it if it isn't on it). Where a dial's last
  number sits on GTA's needle differs per car (rev needle test, seven cars: 0.84 or 1.0 of the sweep on 7000 dials,
  0.8 on 8000 dials, 1.0 on 10000 dials), so it's kept per car: in F6, on **Rev dial ends at** or **Needle onto
  that number**, the needle is held where the last number should be; change **Needle onto that number** until it
  sits on it (`ZR350_needle=0.84`). Dial ends 1000 to 15000 (a lorry's x100 dial ending at 25 = 2500).
  While driving GTA pulls the rpm value towards its own engine's; the script measures that every frame and makes up
  for it (F7: `rev ... fix`).
  `dash_rpm_scale` / `dash_speed_scale` (default `1`) scale them. GTA's dials are drawn differently per car, so the F6
  menu keeps these per GTA car (`[dials]` in `settings.ini`, e.g. `ZR350_speed=0.86`).
- `traffic_weight`: `1.2` (default; 2 until 2 Dec) GTA cars count this many times their weight in a hit (tyres and
  brakes resist).
- `race_rejoin` / `race_teleport_start`: `1` (default) opponents left far behind rejoin out of sight; a recorded
  route's start far away takes you there (the race starts once the AC car has followed).
- `car_damage`: `1` (default) GTA dents your car (dents, broken glass, parts coming off; it can't be wrecked or catch
  fire); `0` keeps it like new (F6 > Quick). A 5-star police chase can wreck it either way. AC's own damage stays off.
- `shm_name`: shared-memory name. Only change if linkpeek shows the data under another name.

## Exporting the full map's collision (CodeWalker)
RPF Explorer: search `.ybn`, sort by **Path**. Select whole blocks (click first row, Shift+click last row), including
`hi@` and `ma@` files (the generator ignores `ma@` and uses `hi@` only where no normal file exists), and
**Export XML** each block into its own folder under `work\xml\`:

| Path starts with | Export into |
|---|---|
| `onigiri\...` (NaturalVision) | `work\xml\mods\` |
| `update\update.rpf\...` | `work\xml\update\` |
| `update\x64\dlcpacks\patchdayNNng\...` | `work\xml\patchdayNNng\` (one folder per patchday) |
| `update\x64\dlcpacks\<any other pack>\...` | `work\xml\dlc\` (all together) |
| `x64a.rpf` ... `x64w.rpf` | `work\xml\base\` |

The generator keeps the newest copy of each file: base < dlc < patchdays (by number) < update < mods.

## Generator: speed, memory and the cache
- Needs `pip install numpy scipy` once (the default `--engine bulk`; `--engine python` is the old slow path).
- The first run reads all XML and saves `work\surfacegen_cache_xml.npz`. Later runs with the same exported files
  reuse it ("using cache") and skip the slow reading, so changing materials, `--step-height`, walls etc. is quick.
  Re-exporting or changing files makes it read again automatically. `--no-cache` forces a fresh read.

## Interiors (tunnels etc.): exporting the map placement files
Tunnels and other interiors keep their collision in their own coordinates; the `.ymap` map files say where they go.
1. RPF Explorer: search `milo` (map files holding interior placements are usually named `..._milo_...`), keep the
   **Map Data** (`.ymap`) rows, and **Export XML** them into `work\ymap\<source>\` with the same source folders as the
   collision (`base`, `update`, `dlc`, `patchdayNNng`, `mods`).
2. Generate with `--ymap-dir ..\..\work\ymap`. The log says how many interiors it placed.
3. Drive through a tunnel to check. (The probe shows the raw cache, without placed interiors.)

## Collision straight from the game files (GtaExtract) - replaces the CodeWalker exports
GtaExtract reads GTA V's files with CodeWalker's library and writes all collision a car can touch, already placed:
map collision, interiors (tunnels, underpasses) and placed objects (freeway pieces, trees, ...). The newest
DLC/patch version of every file is used automatically.
1. Once: Visual Studio Installer -> Modify -> tick **.NET desktop development**.
2. Build: `powershell -ExecutionPolicy Bypass -File .\tools\build_extractor.ps1`
3. Extract: `tools\gtaextract\bin\Release\net8.0\GtaExtract.exe --gta "C:\Program Files\Epic Games\GTAVEnhanced" --out work\gta_collision.gtac`
   (`--fragments` also adds breakable objects such as lamp posts and fences; `--no-objects` leaves placed objects out)
4. Generate: `python -m surfacegen --collision ..\..\work\gta_collision.gtac --out <AC track folder> --layout lite --start ... --shared-corners`
   (`--shared-corners` stores each ground corner once: AC needs a fraction of the memory, around 0.5 GB instead of
   ~16 GB, for nearly the same terrain; leave it out, e.g. as layout `full`, for every face exactly as GTA has it)
   (no `--xml-dir`, `--ymap-dir` or `--materials-dat` needed)
   - With `--shared-corners`, ground across a sharp edge (bridge joints, kerbs, ramp lips) keeps its own facing on each
     side (`--crease`, degrees, default 30): no launches or dead stops at joints.
   - Off-road ground (gravel, grass, sand, snow) is rounded off by at most `--smooth-offroad` metres (default 0.05,
     heights only, towards the plane through each corner's neighbours, so even slopes stay as they are; roads, where
     off-road meets them and open mesh edges never move; 0 = exactly as GTA).
   - Build a second layout to compare: a new `--layout` name (e.g. `lite2`) leaves the others as they are; pick the
     layout in Content Manager.

## Car matching: a GTA car like your AC car
**Shift+F8** links with the GTA car that looks most like your AC car (a BMW M3 E30 shows as the Sentinel Classic, a
Supra as the Jester Classic, ...); F8 links your usual car as before. F6 Car -> "GTA car like the AC car" makes F8
always do it. Cars that aren't on the built-in list get a GTA car of the same kind (drift, rally, muscle, super,
classic, truck, ...), always the same one for the same AC car. F7 shows what it picked and why. Your own
lookalikes go in `Documents\GtaAcLink\car_match.txt`, one per line, checked before the built-in list:

    # words from the AC car's brand, name or folder = the GTA model
    bmw e36 = sentinel
    my_mod_car = elegy2

A GTA model your game doesn't have falls back to your usual car (it says so). The lookalike is only the look: the AC
car keeps its own weight and top speed (the GTA-vehicle weight settings don't apply). car_match.txt is read when GTA
starts: restart GTA after editing it.

It works on foot and in a car, linked or not. The car Los Setto gave you changes into the lookalike where it stands. A
car you took yourself stays, and the lookalike comes next to it (F8 links your own car, as before). Already in the
lookalike? Then Shift+F8 links or unlinks that car.

## Triple screens
A player runs Los Setto on three 1440p screens with Nvidia Surround. Other triple setups haven't been
tested yet: let us know how it goes!

## No car sound, or the car isn't smooth
Assetto Corsa is always behind GTA, and Custom Shaders Patch can silence it or slow it down there. The setup warns about
it. In Content Manager, Settings, Custom Shaders Patch:
- **General Patch settings, Audio, "Silence audio":** "Never" is safest. "When minimized" (the default of 0.2.11) is fine
  as long as you don't minimise AC; "When in background" always silences it.
- **DXGI, "Idle in background":** "Disabled". Otherwise AC drops to 2 or 30 pictures a second behind GTA.
- **Windows 11 efficiency mode** for AC in the background: new in 0.3.0 and on by default. Not tested with Los Setto; if
  the driving isn't smooth, try switching it off. Los Setto is tested with 0.2.11.

## F6 settings menu
The first line chooses your GTA car (the one F8 links, from the next link): Left/Right step through about 75 GTA
cars, Enter types any model name with GTA's keyboard (the model name, like `elegy2`, not the name GTA shows).
It's saved in settings.ini and wins over `model` in gta_link.ini. A name GTA doesn't know links a Sultan and says so.
The second line is the first-person speed view: off, normal or strong (the default). It's our own first-person
camera at GTA's spot, looking straight ahead, without your head or body in view, getting wider as you speed up;
strong widens more.
Sections start closed (Quick starts open): Up/Down move between them, Enter (or Left/Right) opens or closes one. The
sections you leave open stay open next time. They're sorted by how often you'd change them:
- **Quick:** traffic, pedestrians, GTA damage on your car, telemetry panel, drift score, drift angle bar, fuel, the
  lookalike GTA car, warm tyres, auto reset.
- **Look and feel:** speed effects, the speed boost effect, mph, the telemetry panel's size and place.
- **Races**, **Police chase**, **Drift scoring**: how hard they are and how they behave.
- **Car and steering:** the AC car's weight and top speed like the GTA vehicle, height trim, wheel turn, the steering
  lock options, steering centre.
- **Hits from GTA traffic:** how hard hits push and spin you, traffic weight and the rest of the crash tuning.
- **GTA dashboard:** the rev needle and speedometer, per car.
- **Keys:** every key of Los Setto, for when another mod uses the same one.
- **Info and extras:** the race director's and the police's info lines, the fuel price, pedals to GTA.
A few old settings left the menu on 2 December (they only did anything on old fallback paths): `steer_match`,
`wheel_turn`, `steer_scale`, `steer_input`, `steer_lead`, `steer_invert`, `dash_rpm_real`, `dash_rpm_scale`,
`hit_gta_weight`, the steering test and the rev needle test. The keys still work in gta_link.ini; a value saved
for them in F6 before is ignored.

## Speed effects
GTA's motion blur and a light road shake grow with your speed (from 50 km/h, all of it at 200 km/h), so a speed that
feels fast in AC looks it in GTA too. The first line in F6, "Speed effects": 0 = off, 1 = the default (made for
people new to sims), up to 2. The blur only shows with GTA's own Motion Blur setting (Graphics) above 0. Off while
F6 or the race menu is open.

## Off-road surfaces
GTA's dirt roads and trails ("sand track" in GTA's files) drive like loose gravel: a rally car can be held in a
slide, road cars are slippery but manageable. Grass is a little slipperier with light drag (still climbable),
beach sand a bit draggier, never enough to get stuck. Switch the feel without rebuilding (restart AC after):
`python -m surfacegen.profile --track "<AC>\content\tracks\gta_ls" --layout lite2 --profile rally_loose`
(`rally` = default, `rally_loose` / `rally_firm` = a little less / more grip off-road, `circuit` = grass and sand
stop you like run-off). F7 in GTA shows the ground under each wheel and its grip.

## Credits
- [CodeWalker](https://github.com/dexyfex/CodeWalker) by dexyfex: its library reads GTA V's files so the track can
  be built on your PC. The mod doesn't include it: the setup downloads it from dexyfex's own GitHub page. Without
  CodeWalker this mod wouldn't exist - support dexyfex on [Patreon](https://www.patreon.com/dexyfex).
- The byte patterns that find GTA's rpm, dashboard speed, steering and steering lock in the game's memory come from
  [Script Hook V .NET Enhanced](https://github.com/Chiheb-Bacha/ScriptHookVDotNetEnhanced)
  (zlib licence; (C) 2015 crosire, kagikn; (C) 2025 Chiheb-Bacha).
