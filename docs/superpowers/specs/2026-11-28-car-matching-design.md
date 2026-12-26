# Car matching and a tidier F6 menu (design)

Talked through with the user on 2026-11-28: "car matching looks good", but not always on ("you then cannot drive
'different' cars"); F6 is getting cluttered: sections closed by default (open the ones you use) and the most used
ones on top.

## Intent
Players got confused why different AC cars "feel the same": the GTA car you see is always the configured one
(e.g. the ZR350), whatever you drive in AC. Car matching links a GTA lookalike of the AC car (a BMW M3 E30 in AC
shows as the Sentinel Classic in GTA), as an option. With more settings, F6 needs to stay quick to use.

## Goals / non-goals / anti-goals
- Goal: an option to link the GTA car that looks most like your AC car; the usual choice stays (configured model,
  or the GTA car you're sitting in).
- Goal: popular AC cars get a hand-picked lookalike; any other car gets a GTA car of the same kind (drift, rally,
  muscle, super, sports, classic, truck) and size.
- Goal: F6 sections start closed and remember which you opened; the most used sections first.
- Non-goal: matching GTA cars' performance or handling (AC does the driving), skins or colours (maybe later).
- Anti-goal: the option on by default (the user wants to keep driving "different" cars); a wrong match that's
  absurd (a truck for a Miata): when unsure, a sensible car of the same kind.

## Approaches
1. **Lookalike list + fallback by kind (proposed):** a text list `car_match.txt` (AC name/brand keywords -> GTA
   model), shipped with ~100 popular AC and mod cars and editable by players; anything not on it is matched by its
   AC tags, class and power/weight to a GTA car of that kind. The AC app sends the car's name, brand, class, tags,
   power and weight to GTA (protocol v14); the matching runs in the GTA script (tested like the rest).
2. Fallback by kind only: no list, every car matched by tags and numbers. Less work, but no real lookalikes
   (every BMW looks like some random sports car).
3. Matching in the AC app (Lua): the list lives in AC's app folder. Works, but harder to test and to edit.

## Design (approach 1)
- How you use it (the user's choice: both): **Shift+F8** links with the lookalike this once (F8 as usual), and an F6
  switch "GTA car like the AC car" (key `match_car`, off by default) makes F8 always link with the lookalike. The
  Shift+F8 key can be changed in gta_link.ini like the other keys.
- When it applies: on linking on foot (a new GTA car is made); linking from inside a GTA car keeps that car, as now.
- F7 shows what it matched and why ("BMW M3 E30 -> sentinel3 (list)" / "-> elegy (kind: drift)").
- F6: each section heading opens or closes its section (Enter on the heading); closed by default; which are open is
  saved in settings.ini; order by how often each is used (the user's ranking; proposal: World/speed effects, Car,
  Steering, Races, Police, Drift, GUI, Fuel, the rest).

## Left to the builder
The list's first ~100 entries (GTA's lookalikes of real cars), the kind rules and thresholds, the exact protocol
fields, the F6 section order beyond the top few.
