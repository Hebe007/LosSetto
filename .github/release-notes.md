**A small update to Los Setto: Assetto Corsa's physics and force feedback in GTA V.** Free, open source and single player
only. It's still work in progress, so you might find some flaws.

**New in v0.1.3**
- **Shift+F8 works in a car too.** It gives you the GTA car that looks most like your Assetto Corsa car, but it only did
  that on foot: in a car nothing seemed to happen. Now the car Los Setto gave you changes on the spot, also while you're
  linked. A car you took yourself stays, and the lookalike comes next to it. Thanks to These_Location4540 for the report.
- **Linking on a slope no longer pushes your car into the road.** Its height is checked again once the car has settled.
- **F8 on foot no longer puts the car around you** or inside the car you just left.

**Updating?** Download `GtaAcLink.zip` below, unzip it, close both games and double-click `setup.bat`. Your settings, routes
and records stay, and the track doesn't have to be built again. Coming from an older version? You also get the changes of
[v0.1.1](https://github.com/Hebe007/LosSetto/releases/tag/v0.1.1) and [v0.1.2](https://github.com/Hebe007/LosSetto/releases/tag/v0.1.2).

**Installed Los Setto, but F6 does nothing in GTA?** Copy `xinput1_4.dll` from the Script Hook V zip next to
`GTA5_Enhanced.exe` and start GTA again.

**You need:** GTA V Enhanced on PC with [Script Hook V](https://www.dev-c.com/gtav/scripthookv/), Assetto Corsa with
[Content Manager](https://acstuff.club/app/) and [Custom Shaders Patch](https://acstuff.club/patch/), about 10 GB of
free disk space, and a PC that runs both games at once. A wheel is recommended.

**Install for the first time**

Never installed Script Hook V or Custom Shaders Patch?
[Step by step](https://github.com/Hebe007/LosSetto/blob/main/docs/install.md#first-what-los-setto-needs), do that first.

1. Download `GtaAcLink.zip` below and unzip it.
2. Close both games and double-click `setup.bat`. It builds the track from your own GTA V files, which takes 10-20
   minutes. Windows may warn that it doesn't know the file: More info, Run anyway.
3. Turn BattlEye off for GTA V, or no mod loads. Story mode only, never GTA Online.
4. In Content Manager: track `gta_ls`, layout `lite`, any car, Practice. Then start GTA V and press F8.

`README.txt` in the zip has the keys and what to do after a GTA update.

**Good to know**
- The setup has had little testing on other PCs. If it stops, please open an issue with what it said.
- Some roads and bridges are bumpier than they look. That's often GTA's own road shape, which you now feel.
- Race opponents sometimes do odd things in traffic.

Something broken? Open an [issue](https://github.com/Hebe007/LosSetto/issues) and say what happened and where. Screenshots help a lot.
