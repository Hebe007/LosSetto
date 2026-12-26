# Police chases, reworked: Need for Speed style (design)

Approved by the user on 2026-11-28 (with their 5-star build-up).

## Intent
The user's picture of a good chase (they haven't played police-chase games much; Need for Speed is the reference):
you start and they come close fast; they try to ram you or box you in; they can crash, and even explode from a really
heavy crash - then a new one comes; you get away by making distance: switching to driving against traffic and taking
an exit, quick road changes, a lot of speed for some time, or good speed and dodging a couple of roadblocks, which
slow them down. More choice of difficulty helps because AC cars differ so much (a slow BMW M1 vs an Audi E2).

Why the current chase isn't that: GTA's police cars drive with GTA's physics and can't keep up with an AC car, so the
script mostly keeps them close by putting them back behind you out of sight; escaping means using that up, not
driving cleverly ("harder to lose but not more fun", "once ahead still easy to lose").

## Goals
1. They arrive fast and stay on you while they can see you; they ram, PIT and box you in.
2. Heavy crashes hurt them: damage by how hard the crash was, up to wrecked or exploding; a wrecked car is replaced.
3. Escaping is about breaking their sight and getting away: exits, quick turns, oncoming traffic, speed, roadblocks.
4. Roadblocks ahead of you; dodging them, and the cars behind you have to slow down for them.
5. Choice: F10 picks 3, 4 or 5 stars; the chase can grow by itself up to 5 stars (heat), switchable.
6. Fair for slow and fast AC cars (their speed measured from yours, as in the race director).

## Non-goals
- GTA's own police dispatch (stays off during an F10 chase, as now; GTA's helicopter joins at 4+ stars as now).
- Our own driving AI for police cars.
- Chases GTA starts by itself (a wanted level of GTA's own keeps GTA's normal police).

## Anti-goals
- A chase you can't get out of, or one that ends because the script ran out of tricks.
- Police cars appearing in sight from nowhere.
- Light taps wrecking or blowing up police cars.

## Approaches
- **A. Our pursuit, rebuilt around sight (chosen; the user handed the how).** The existing pursuit cars (`pursuit.cpp`)
  get a sight check, a pursuit and a search phase, crash damage, roadblocks, heat, and the race director's
  attack/defend moves for ramming and boxing in.
- **B. GTA's own wanted system with our catch-up on its cars.** GTA already has losing sight, flashing stars and a
  search; but it dispatches cars ahead of you that can't keep up, ends chases by itself, and leaves little control.
- **C. Our own police driving AI.** A self-driving system; far too big.

## Design (approach A)

### Phases
- **Pursuit:** at least one police car has seen you in the last 2 s. A car sees you when it's within 150 m and has a
  clear line of sight (GTA's line-of-sight check, once a second per car). While in pursuit, cars far behind may still
  be brought up behind you out of your sight (they're radioing your position), and they get the catch-up.
- **Search:** nobody has seen you for 2 s. The stars flash, the map shows a search circle around where you were
  last seen, the cars drive to that spot and spread out; nobody is brought up behind you any more. Stay unseen and
  outside the circle for 10 s (3 stars), 15 s (4) or 20 s (5) and you've escaped. Seen again: back to pursuit.
- **Busted:** as now (stopped and boxed in for 5 s; not in the first seconds of a chase started standing still).

### Pressure
- They spawn close (on your road, out of sight) and come at you fast: speed targets from your measured pace (your top
  speed so far), like race opponents.
- Ram and box in: the race director's fight moves, police flavour - one aims at your rear corner (a PIT), one moves
  across in front of you, one alongside; more often with more stars.

### Crashes
- The script already knows how hard each hit between your car and a police car is. A police car's damage grows with
  that: a hard hit damages its engine (it slows, smokes), a very heavy one wrecks it or sets it on fire to explode
  (GTA's own engine and petrol tank damage). Crashes between police cars and traffic or walls are GTA's own.
- A wrecked car drops out; a replacement comes a few seconds later from out of sight.

### Roadblocks
- From 4 stars, about every 60 s (5 stars: 40 s): two or three police cars across the road some 500 m ahead on the road
  you're on (placed out of sight). At 5 stars with a spike strip in a gap (burst tyres go to AC as now).
- Police cars chasing you have to slow down to pass through a roadblock (their speed is capped near it), so dodging
  one gains you distance.

### Stars and heat
- F10: 3 stars -> 4 -> 5 -> off.
- Heat (F6, on by default): the chase climbs a star after a minute and a half in pursuit, or after you wreck three of
  their cars, up to 5. Off: it stays at the stars you picked.
- 3 stars: 2 cars. 4: 3 cars, roadblocks, helicopter.
- 5 stars builds up by itself (the user's version): it starts with 3 cars; then a 4th, faster one joins (after about
  45 s); after that they all get faster (about 1:30); after a long while (about 3 min) a 5th joins - the only car
  that may come from in front of you or out of a side street (an ambush; every other car comes from behind).
  Roadblocks with spikes and the helicopter throughout. Reaching 5 stars by heat starts this build-up there.

### Showing it
The pursuit line on screen: stars, phase ("PURSUIT" / "SEARCHING - 8 s"), cars, and the nearest car's distance.

## Constraints
Testable against the fake world (tests/test_race.cpp), the GTA side behind `RaceWorld` virtuals with defaults
(line of sight, a search-area blip, damage/explode a car, roadblock cars and props). Only the user can test in the
game: the F6 race/police info line should show each car's phase, sight and damage to tune from.

## Left to the builder
Constants (sight range, search times by stars are given; damage thresholds, roadblock spacing, heat timing are a
start), which GTA props and models, how the search circle is drawn, how the fights are shaped for police.

## Builder check
Done by the author reading it as the builder (to save the user's usage): left open on purpose - the damage thresholds
(start: engine damage above an 8 m/s change of speed, wreck above 18 m/s, fire above 25 m/s) and where exactly a
roadblock goes when the road ahead forks (the road you're on, straight on).
