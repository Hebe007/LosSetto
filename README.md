# Los Setto - Assetto Corsa's physics in GTA V

Drive GTA V's Los Santos with Assetto Corsa's physics, force feedback and cars, among GTA's own traffic, police and
pedestrians. Assetto Corsa (with Custom Shaders Patch) runs hidden and simulates the car on an
invisible copy of GTA's roads, built on your PC from your own GTA V files. GTA shows the car and everything around
it, and a GTA script makes the GTA car follow the AC car.

**Already playing?** See [what's new](https://github.com/Hebe007/LosSetto/releases/latest) and [how to update](#updating).

**Los Setto is free.** If you enjoy it, you can [buy me a coffee](https://ko-fi.com/hebe007) ☕

Free and open source ([MIT](LICENSE)), single player only. **Still work in progress, offered as is:** it works well on
the PC it was made on, but it's young, so you might find some flaws, and updates come when there's time.

Follow the progress and the roadmap: https://hebe007.github.io/AC-X-GTA-PROGRESS/

## What you get
- AC physics and force feedback through GTA's whole map, off-road included (dirt, grass, sand)
- Crashes with GTA traffic, pedestrians and police that push and spin your AC car
- Street races against GTA cars on your own recorded routes, four levels, best times per car
- Drift tracks with drift zones and a best score per car
- Police chases (F10) that keep up with fast cars
- Fuel and petrol stations, GTA's damage and repair shops on your car
- A GTA car that looks like your AC car, a first-person speed view, speed effects
- A settings menu in game (F6); everything changes at once

## You need
- **GTA V Enhanced** (Steam, Epic Games Store or Rockstar Games Launcher) with
  [Script Hook V](https://www.dev-c.com/gtav/scripthookv/). GTA V Legacy is untested; the Microsoft Store / Game Pass
  version isn't supported by Script Hook V.
- **Assetto Corsa** with [Content Manager](https://acstuff.club/app/) and
  [Custom Shaders Patch](https://acstuff.club/patch/)
- Windows 10/11, about 10 GB of free disk space for the track, and a PC that runs both games at once. Building the
  track takes up to 21 GB of memory; with 16 GB, Windows' page file makes up for it, slower
- **BattlEye off** for GTA V, or no mod loads (story mode only). Rockstar Games Launcher: Settings, GTA V; Steam
  (launch options) and Epic (additional command line arguments): `-nobattleye`

**Triple screens:** a player runs Los Setto on three 1440p screens with Nvidia Surround. Other triple setups haven't been
tested yet: let us know how it goes!

## Install
**New to modding these games?** First install Script Hook V and Custom Shaders Patch:
[step by step](docs/install.md#first-what-los-setto-needs).

1. Download **[GtaAcLink.zip](https://github.com/Hebe007/LosSetto/releases/latest/download/GtaAcLink.zip)** (the newest version) and unzip all of it anywhere.
   Don't use the green **Code** button or "Source code (zip)": that's the code, not the finished mod.
2. Close GTA and Assetto Corsa, then double-click `setup.bat`. It finds both games (or asks), installs the GTA
   script and the AC app, and builds the invisible track from your own GTA V files (10-20 minutes; the first time it
   also downloads CodeWalker, which reads GTA's files, and, only for that step, Microsoft's .NET SDK).
3. Content Manager: track **gta_ls**, layout **lite**, any car, Practice. Run AC windowed or borderless.
4. In AC, open the **GTA Link** app from the app sidebar. Start GTA V story mode and press **F8**.

**The first time you use a GTA car**, it asks for the last number on that car's rev dial. That's the highest number
printed on the dial, not the rev limit: 8 on a x1000 dial is 8000. Set it with Left/Right. If the needle isn't exactly
on that number, move it with Up/Down. Enter saves it for that car, F6 skips it for now. Don't want the question? Turn
off "Ask each new car's rev dial" in the F6 menu.

The full guide (keys, settings, every feature, after a GTA update): [docs/install.md](docs/install.md) and
`README.txt` in the zip. Uninstall from Windows Settings > Apps, or with `uninstall.bat`.

## Updating
1. Download the new [GtaAcLink.zip](https://github.com/Hebe007/LosSetto/releases/latest/download/GtaAcLink.zip) and unzip it.
   What's new is under [Releases](../../releases).
2. Close GTA and Assetto Corsa, then double-click its `setup.bat`.

Your settings, routes and records stay. The track is only built again when that's needed; the setup asks first.
To hear about new versions: on GitHub, click **Watch**, **Custom**, **Releases**.

## Keys
| Key | Does |
|---|---|
| F8 | link (or take over the GTA car you're in); again: unlink |
| Shift+F8 | link with the GTA car that looks most like your AC car (on foot or in a car) |
| F6 | settings menu |
| F5 | rewind a few seconds |
| F9 | put the car back on its wheels here |
| F10 | police chase: 3, 4, 5 stars, off |
| F11 | race menu: races, drift tracks, record your own |
| F7 | diagnostics |

Another mod on the same key (Menyoo opens with F8 too)? Change ours in the F6 menu, under **Keys**.

## No car sound, or the car isn't smooth?
Assetto Corsa is always behind GTA, and Custom Shaders Patch can silence it or slow it down there. In Content Manager,
Settings, Custom Shaders Patch:
- **General Patch settings, Audio:** set "Silence audio" to "Never". Until then, don't minimise Assetto Corsa.
- **DXGI:** "Idle in background" should be "Disabled". From version 0.3.0 the patch also has a Windows 11 efficiency
  mode for when AC is in the background, on by default: if the driving isn't smooth, try switching that off.

## Known issues
- The setup is new: it has had little testing on other PCs. If it fails, please open an issue with what it said.
- Crashing hard into a hillside can still push the car into it; it's put back in front of it straight away.
- Some roads and bridges are bumpier than they look: that's often GTA's own road shape, which you feel now.
- Race opponents are GTA's own drivers: in traffic they sometimes do odd things.
- Assetto Corsa can't change cars while it runs: restart AC for another car.
- After a GTA update you need a new Script Hook V. If GTA moved things the mod reads from its memory, GTA's own rev
  needle and speedometer show until a Los Setto update; everything else keeps working.

## Reporting a bug
Open an [issue](../../issues): what happened, where (the F7 diagnostics show your map position) and, if you can,
the text files from `Documents\GtaAcLink` (`gta_link_resets.txt`, `gta_link_bumps.txt`, `gta_link_holes.txt`,
`gta_link_steps.txt`). Screenshots help a lot.

## How it was made
Los Setto was made by Hebe007 with an AI coding assistant (Claude): the idea, the testing in game and every decision
are Hebe007's, the code was written by the AI.

## For developers
Contributions are welcome: fixes, new features, testing on other setups.

- `gta/src` the GTA script (`GtaAcLink.asi`, ScriptHookV): `*_shv.cpp` and `main.cpp` talk to GTA, the rest is
  portable and unit tested
- `common` the shared memory protocol and math between both games
- `csp/GtaLink` the Assetto Corsa app (CSP Lua)
- `tools/surfacegen` the track builder (Python, NumPy): GTA's collision to an AC track
- `tools/gtaextract` reads GTA's collision files (C#, CodeWalker.Core)
- `installer` the player's setup (PowerShell)
- `tests` C++ tests (doctest)

The design of each part (what it does and why) is in `docs/superpowers/specs`, the build plans next to it.

Build and test:

    cmake -S . -B build && cmake --build build -j8 && ctest --test-dir build
    python3 -m pytest -q tools/tests && (cd tools/surfacegen && python3 -m pytest -q)

The GTA script itself builds on Windows only (Visual Studio 2022, see [docs/install.md](docs/install.md)); GitHub
Actions builds everything on Windows and packs the player's zip (a `v*` tag makes a release).

Never commit Rockstar's files or anything built from them (exported collision, generated tracks): the track is
always built on the player's own PC.

## Credits
- [CodeWalker](https://github.com/dexyfex/CodeWalker) by dexyfex: its library reads GTA V's files so the track can
  be built on your PC. It isn't included: the setup downloads it from dexyfex's own GitHub page. Without CodeWalker
  this mod wouldn't exist - support dexyfex on [Patreon](https://www.patreon.com/dexyfex).
- [Script Hook V](https://www.dev-c.com/gtav/scripthookv/) by Alexander Blade (not included).
- [Custom Shaders Patch](https://acstuff.club/patch/) and [Content Manager](https://acstuff.club/app/) by x4fab.
- The byte patterns that find GTA's rpm, dashboard speed and steering in memory come from
  [Script Hook V .NET Enhanced](https://github.com/Chiheb-Bacha/ScriptHookVDotNetEnhanced)
  (zlib licence; (C) 2015 crosire, kagikn; (C) 2025 Chiheb-Bacha).
- [doctest](https://github.com/doctest/doctest) (MIT) for the C++ tests.

## Licence and credit
[MIT](LICENSE), copyright (c) 2026 Hebe007. Use it, change it, share it, build on it.

- **Credit is part of the deal:** every copy, and anything that uses a real part of the code, has to keep the copyright
  line and the licence text. Please also say it where people see it: "based on Los Setto by Hebe007", with a link here.
- **Making money with it?** The licence doesn't forbid that, but I'd appreciate a fair share: get in touch on
  [Reddit](https://www.reddit.com/user/Hebe007/) or use the coffee link below. Keep in mind that Rockstar only leaves
  non-commercial, single-player mods alone.

## Support
Los Setto is free. If you like it and want to give something back:
[buy me a coffee](https://ko-fi.com/hebe007). Never needed, always appreciated.

Not affiliated with or endorsed by Rockstar Games, Take-Two Interactive or Kunos Simulazioni. No
Rockstar files are included.
