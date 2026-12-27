Los Setto - GTA V x Assetto Corsa
=================================
Drive Assetto Corsa's physics (force feedback, AC cars) through GTA V's world: its traffic, police,
pedestrians and map. AC simulates the car on an invisible copy of GTA's roads; GTA shows it and everything around.

You need
- GTA V Enhanced from Steam, the Epic Games Store or the Rockstar Games Launcher, with ScriptHookV installed:
  https://www.dev-c.com/gtav/scripthookv/ (how: see below). GTA V Legacy: untested (the setup asks); the dashboard
  needle and the steering measuring may not work there. The Microsoft Store / PC Game Pass version: ScriptHookV
  doesn't support it as far as we know. GTA V isn't sold on GOG.
- Assetto Corsa with Content Manager and Custom Shaders Patch, CSP for short (how: see below).
- Windows 10/11 (64-bit), about 10 GB of free disk space for the track, and a PC that runs both games at once.
  Building the track takes up to 21 GB of memory: with 16 GB it works through Windows' page file, slower, and with
  about 15 GB more free space on C:. An internet connection for the first setup.
- BattlEye off for GTA V, or no mod loads (story mode only; GTA Online needs it on again):
  Rockstar Games Launcher: Settings, GTA V, BattlEye off. Steam: Properties, launch options: -nobattleye
  Epic: the three dots at GTA V, Manage, additional command line arguments: -nobattleye

ScriptHookV and CSP: how to install them
Do this first. Have both already? Go on to "Install". Both are free; only get them from the pages below.

ScriptHookV (lets GTA V load mods like this one)
1. Close GTA V. Go to https://www.dev-c.com/gtav/scripthookv/ and click Download, near the bottom of the page.
2. Open your GTA V folder, the one with GTA5_Enhanced.exe in it:
   Steam: right-click GTA V, Manage, Browse local files.
   Epic: Library, the three dots at GTA V, Manage, the folder icon at Installation.
   Rockstar Games Launcher: Settings, GTA V, Open at the installation folder.
3. Open the zip and copy these two files from its bin folder into that folder: ScriptHookV.dll and xinput1_4.dll.
   (dinput8.dll does the same job for the older GTA V Legacy and does nothing on Enhanced. NativeTrainer.asi is a
   cheat menu. Los Setto doesn't need either.)
4. Turn BattlEye off, see above.
Good to know: every GTA update needs a new ScriptHookV. If GTA shows a ScriptHookV error after an update, wait until
the page has a new version and copy the two files again. ScriptHookV closes the game when you go into GTA Online:
story mode only. To play online, take xinput1_4.dll out of the folder and turn BattlEye on again.

Content Manager and CSP (a better launcher for Assetto Corsa, and the patch that lets apps like ours move the car)
1. Start Assetto Corsa once from Steam and close it again, so it makes its settings.
2. Go to https://acstuff.club/app/ and click Download directly. Unzip it to a folder of its own and start
   Content Manager.exe. The first time it asks where Assetto Corsa is; it usually finds it by itself. The free version
   is all you need.
3. In Content Manager: Settings (top right), then Custom Shaders Patch, then Install. Take the recommended version;
   Los Setto is tested with 0.2.11.
   No Install button, or it fails? Get the recommended version from https://acstuff.club/patch/ and drag the zip onto
   Content Manager's window.
4. Start any car on any track from Content Manager. If that works, you're ready for Los Setto.

Install (and update)
1. Unzip the whole zip anywhere (right-click it, Extract All). Windows may warn that it doesn't know setup.bat:
   More info, Run anyway.
2. Close GTA and Assetto Corsa, then double-click setup.bat. It finds both games (or asks), installs the GTA
   script and the AC app, and builds the invisible AC track from your own GTA V files (10-20 minutes; the first time
   it also downloads CodeWalker, which reads GTA's files, and Microsoft's .NET SDK to build it with - that one is
   deleted again when it's done, nothing gets installed in Windows). It asks for administrator rights only if your
   game folders are protected.
   To update: unzip the new version and run its setup.bat. It keeps your settings, and says so when the track should
   be built again.
   If it stops, it says why; fix that and run it again: it goes on where it was.

After a GTA update
- If GTA shows a ScriptHookV error when it starts, get the newest ScriptHookV (each GTA update needs one).
- Then run setup.bat -RebuildTrack (the track is built from GTA's own files; it also gets the newest CodeWalker).
- If GTA moved things the mod reads from its memory, the mod says so once in game: GTA's own rev needle and
  speedometer show until a Los Setto update; everything else works.

Play
1. Content Manager: track "gta_ls", layout "lite", any car, Practice. For fuel to matter, set the fuel rate above 0
   (Assists). Run AC windowed or borderless.
2. In AC open the "GTA Link" app (app bar on the right); it should say "publishing".
3. Start GTA V story mode and press F8 (in a car: that car becomes yours; on foot: one is made).

Keys (change them in gta_link.ini in the GTA folder)
  F5  rewind a few seconds
  Shift+F8  link with the GTA car that looks most like your AC car
  F6  settings (hits, steering, races, drift, fuel, telemetry - changes apply at once)
  F7  diagnostics          F8  link on/off          F9  put the car back on its wheels here
  F10 police chase (3, 4, 5 stars, off)           F11 races, drift tracks, record your own
  Arrow keys and Enter in the F6/F11 menus.

Uninstall
  Windows Settings > Apps > "Los Setto", or uninstall.bat in this folder. It removes the GTA script, the AC app,
  the AC track and the work folder, then asks whether to delete your own files too (default: keep them).
  ScriptHookV and Custom Shaders Patch stay (other mods use them).

Free and open source (MIT, see LICENSE.txt), by Hebe007. Share it and build on it, but keep that credit with it.
Like it? ko-fi.com/hebe007
Something that needs fixing, or a newer version? github.com/Hebe007/LosSetto

Your files: Documents\GtaAcLink (settings, race routes, drift tracks, records, results, drift scores)
Setup log: %LOCALAPPDATA%\GtaAcLink\setup_log.txt

The track is built on your PC from your own copy of GTA V; none of Rockstar's data is in this download.
GTA V is (c) Rockstar Games / Take-Two. Assetto Corsa is (c) Kunos Simulazioni. This mod is not affiliated with
either. CodeWalker (c) dexyfex (github.com/dexyfex/CodeWalker) reads GTA's files to build the track; the setup
downloads it from its own GitHub page, it is not shipped here. Support dexyfex: patreon.com/dexyfex
