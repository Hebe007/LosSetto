# Changelog

What changed for players, newest first, in plain words (usable for video descriptions).
The technical details are in the git history.

## 28 December 2026
- **v0.1.3 is out.** To update: unzip the new download, close both games and run its `setup.bat`. Your settings stay, and
  the track doesn't have to be built again.
- **New in v0.1.3: Shift+F8 works in a car too.** It only gave you the GTA car that looks like your AC car
  when you were on foot. In a car it linked that same car again, so nothing seemed to happen. Now the car Los Setto
  gave you changes into the lookalike on the spot, also while you're linked; one you took yourself stays, and the
  lookalike comes next to it. Already in the right car? It says so. Thanks to These_Location4540 for the report.
- **New in v0.1.3: linking on a slope no longer pushes your car into the road.** Los Setto measured how high your car
  should stand while it was still dropping onto its wheels. Now it checks again once the car stands still.
- **New in v0.1.3: F8 on foot no longer puts the car around you.** Standing right where the car comes, it now
  appears next to you, and linking again next to the car you just left replaces that one.

## 27 December 2026
- **Downloaded the wrong file? The setup says so now.** GitHub's green "Code" button gives you the source code, not the
  finished mod. Its setup now tells you that, with the link to the right download, and the page links straight to the zip.
- **v0.1.2 is out: the install guide named the wrong Script Hook V file.** GTA V Enhanced needs `ScriptHookV.dll` and `xinput1_4.dll`.
  The guide said `dinput8.dll`, which is for the older GTA V Legacy: on Enhanced no mod starts with only that one. The
  setup notices it now too and says which file to copy. Does Los Setto already work for you? Then you can skip this one.
  Thanks to EnvironmentalTop5131 for the clear report.
- **v0.1.1 is out.** To update: unzip the new download, close both games and run its `setup.bat`. Your settings stay, and
  the track doesn't have to be built again.
- **New in v0.1.1: change the keys in the game.** F6, Keys: choose a line, press Enter, then the new key. Handy when
  another mod uses the same one (Menyoo also opens with F8). A key Los Setto already uses is refused.
- **New in v0.1.1: the setup warns when Custom Shaders Patch would silence Assetto Corsa or slow it down** while
  you're in GTA, and the guide says which settings to change. Thanks to c4t4ly5t for the tip about the sound.

## 26 December 2026
- **New in v0.1.1: about 50 GTA cars no longer ask for their rev dial.** Los Setto knows the last number on their
  dials now, checked against the dash pictures in the game. Other cars still ask once, and a number you saved yourself
  always comes first.
- **Los Setto is out (v0.1.0):** free and open source, with an installer: https://github.com/Hebe007/LosSetto
- **A full check of everything before the release.** Ten problems found and fixed; none of them has to do with how the
  car drives or crashes.
- **Races:** new players start on medium, as the guide says (it was hard). After "couldn't get you to the start" the next
  race is a race again, not the drift zone editor. A new route never gets the name of one you already have, so best
  times can't mix.
- **Settings and records** are also kept when your Windows user name has letters your PC's own language doesn't have.
- **The setup** finds games in folders with accents or [ ] in their name, no longer stops because of a drive that isn't
  plugged in, and works when your Documents folder is a whole drive. It also no longer leaves an entry behind in Windows'
  program search list (PATH).
- **Building the track after a GTA update:** if the newest map reader doesn't work, the setup now always tries the tested
  one, and it no longer accepts a map that was only partly read.
- **The last bit of speed boost after scraping past a car going your way.** You still came out up to 8 km/h faster than you
  went in for a moment, because your car hurried to catch up after being held back. Now it does that so slowly that you
  can't come out faster. All other hits are untouched.
- **No more speed boost from scraping past cars.** While you rub along another car it holds you back a little, and the
  moment you came free your car sprinted to make that up. Now it catches up so calmly that you don't notice, and a
  scrape always costs you a little speed.
- **Corner hits no longer spin you like a top.** Three causes, all fixed: a light touch while passing was sometimes
  counted as a crash; the game had learned to turn your car up to twice as hard as it should; and hits could pile up on
  each other. A hit still turns you, but never faster than about half a turn a second.
- **Head-on crashes, T-bones and hits with your tail** push you exactly as before.
- **The install guide** now explains step by step how to install Script Hook V, Content Manager and Custom Shaders Patch,
  with the official links.
- **Scraping past a car's corner** doesn't drag you further into it any more. The light pull while you're alongside
  stays, but once you're past its middle the car lets go of you.
- **Cars hitting you** turn your car the way they should. A hit on your side, tail or front corner used to count too
  close to the middle of your car, so it shoved you and hardly turned you.
- **Your swinging tail bounces back.** Handbrake turn, and your tail hits the nose of a car: the swing itself now
  counts in the hit, so you're thrown back instead of only stopping and shoving the other car along.
- **Driving nose-first into something** is exactly as it was.
- **The hits log** also says where the other car was, and how much the hit turned you.
- **Telemetry panel:** the throttle and brake lines are thin again when you work the pedals quickly. Since yesterday quick
  changes were drawn as solid blocks. The panel stays as light as it was.
- **First person after getting back into your car:** the view could end up at the door instead of behind the wheel, and stay
  there. It took its place while you were still climbing in. Now it waits until you're sitting still.

## 25 December 2026
- **Bridges that dropped and kicked your car:** the cause is found and fixed. On many bridges (and in the harbour) GTA has a
  second road surface hidden just under the one you see, and your tyres kept falling onto it, up to 40 cm down, and
  shooting back up. They now stay on the top one. This needs a new track: run the setup again, it offers to build it.
- **Head-on into a car:** you no longer plow through. When you drove straight into a car, GTA often pushed you
  sideways instead of back, and then only that little push counted: 109 km/h became 103. Now it's counted as the
  crash it is, and most of your speed is gone. Passing, scraping and corner hits stay as they were.
- **Put back in front of a mountain, you now stand still.** Before, your car got its speed back and drove straight in
  again. If it does end up inside the mountain, you're put back further along the road you came from.
- **The hits log** also says which way GTA pushed you, and how heavy the other car was.
- **Menus of other mods losing their background:** the likely cause is the telemetry panel. Its pedal graph was drawn in
  hundreds of little pieces, and GTA seems to draw only so many at once. Now it never takes more than 150. The graph looks a
  little coarser. No missing backgrounds seen since.
- **Los Setto will be free and open source** (MIT licence: use it, change it, share it, with credit to Hebe007).
- **The setup is remade for other PCs:** it no longer needs anything installed first besides the games, ScriptHookV
  and Custom Shaders Patch. What it needs to build the track it downloads itself and tidies up afterwards.
- **It tells you what's missing:** ScriptHookV, Custom Shaders Patch, too little disk space or memory, a zip that
  wasn't unzipped. What's left to do is listed at the end, and an unexpected error is shown instead of a window that
  disappears.
- **BattlEye:** the setup and the guide now say to turn it off for GTA V (no mod loads with it on), and how.
- **Updating:** the setup notices a track made by an older Los Setto, or before a GTA update, and offers to build it
  again. Your settings stay.
- **Administrator rights** are only asked for when your game folders are protected.
- **Drift tracks on the minimap:** the dots you've passed now go within about 60 m. They stayed up to 150 m behind
  you before, which was confusing on a winding track.
- **Full speed into a mountain:** your car no longer drives into it. It's stopped and put back just in front of where
  it went in, at once. Before, it was only noticed 5 m under the ground, and put on top of the mountain.
- **Hitting a car with the very corner of your nose or tail** can't pull you into it any more. GTA sometimes pushes
  the wrong way there, and that gave you speed.
- **Routes on the minimap:** near the end of a recorded route or drift track, GTA's own shortest-way line can't come
  back in place of the dots.
- **Hits log:** every hit with a car is written to `Documents\GtaAcLink\gta_link_hits.txt`: where on your car, and your
  speed before and after.
- **Uninstalling** leaves track layouts you built yourself alone, and stays in Windows' app list if a file was locked.

## 4 December 2026
- **Crashing into a hillside:** when a hard crash pushes your car's body into a slope, it's now put back on top
  right there, stopped, within a moment. Before, it dropped through the hill and was only caught a few metres under,
  then put back further along.
- **Crashes with race cars:** your car doesn't glide past another car so easily any more. When your front hits a
  car, it catches on it the way an oncoming car's corner does, and scraping along a car drags more (F6 "Scrape
  friction" is now 0.5 by default; if you changed it yourself, your value stays).
- **Races with traffic off, for real:** opponents on medium and up now really drive across the whole road on
  straights. GTA kept them in their own lane before, swerving out only now and then. Before bends and junctions,
  GTA's own way of following the road takes over again.
- **Race opponents in traffic:** medium opponents are less timid around traffic (they slowed down whenever cars
  were near).
- **Drift tracks on the minimap:** the yellow dots now keep coming while you drift wide in a zone (they stopped once
  you were off the recorded line), and only the next 600 m show, so a track that winds round itself isn't covered in
  dots.
- **Falling through the map:** the resets log now also says where the car was last on the ground, which way it was
  going and how fast, so the exact spot where it went in can be found and fixed.
- **Bump log:** every jolt your car meets at speed (a sudden drop or kick, or the nose pitching hard) is written to
  `Documents\GtaAcLink\gta_link_bumps.txt`: where it was, how fast and which way you went, how hard, what was under
  the wheels and whether GTA's road is at the same height there. Drive over a bad spot and send the file: no need to
  find the place again for a screenshot.
- **Road scan counts only the road you drive on:** kerbs, barrier tops, the kerbs' ramps and the road's last 2 m are
  counted apart. On the two bridges you sent, the hundreds of "bumps" were all at the sides: the first now reads 0
  bumps, gaps and tilts on the road itself, the second only some along its left gutter (GTA's own gutter shape).
- **Head-on crashes are fairer:** in a crash your GTA car now takes its new speed straight away. Before, it drove on
  at the old speed for a few frames until Assetto Corsa's answer came back, and shoved the other car again every
  frame, so an oncoming car got far more of the crash than you did.
- **Races with traffic off:** with F6 Traffic at 0, opponents on medium, hard and chaotic now use the whole road,
  not only the right-hand lane (easy keeps its lane).
- **Starting grid:** an opponent is never put right in front of (or against) your car any more.
- **Minimap dots stay:** the yellow dots of a recorded route or drift track now stay on the map after GO (only the
  first one stayed). Dots you've passed go, new ones come further ahead.
- **First person looks straight ahead:** the first-person speed view could look a little to the side after linking,
  or after switching to first person while looking around. It's now strong by default, and its switch is the second
  line of F6, right under "Your GTA car".
- **No more reset while tumbling after a crash:** a car rolling over fast could be taken for Assetto Corsa sending
  it back to its start, and was put back on the road behind you. Now that only happens when the AC car really
  jumped further than its speed explains and stands still there.
- **On the roof:** you're put back on your wheels after 3 s stopped (was 2 s), so there's time for F9 yourself.
- **First-person speed view in Quick:** F6's Quick section now has "First-person speed view": off, normal or strong
  (it used to be a number of degrees that didn't say much). Normal is what you drove with; strong widens more. Above
  120 km/h it now widens a bit more than before.
- **Minimap on recorded routes and drift tracks:** the route ahead shows as a line of small yellow dots, exactly
  where it goes (GTA's own route line went along GTA's roads between the route's points, the wrong way in the docks).
- **Race opponents side by side:** they agree who goes first. The one behind waits, and when two are level and
  touching, one of them gives way, instead of both slowing down for each other in turns and still hitting.
- **Linking the Audi's lookalike (the Omnis):** a likely cause of the crash is gone (the car's engine sound was
  switched twice in a moment). If it still crashes, `Documents\GtaAcLink\gta_link_steps.txt` now says much more
  precisely where.

## 3 December 2026
- **Race opponents don't drive into each other:** a slower opponent ahead that isn't being passed is followed, and
  one going back into its lane for an oncoming car slows to what's already in that lane (it used to go back in at
  full speed, into the car it was passing).
- **Taken to the start** from close by and facing the wrong way, your car is now turned along the route too.
- **Hits on a slope:** hitting a car head-on going downhill no longer throws your car up into the air.
- **Hitting an oncoming car on its corner** hooks you into it and spins you, instead of giving you a speed boost.
- **Police holding you** in a box-in or a roadblock are lighter again: hard to push, no longer impossible.
- **First person:** the player model is now really hidden while the wider view is on (the first try didn't work
  in a car).
- **Linking from inside a building** (F8 or Shift+F8): you're put outside by the road first, and the car comes a
  moment later with you in it (spawning it while you were still inside crashed GTA with some cars). What linking
  did is written to Documents\GtaAcLink\gta_link_steps.txt, so if GTA still crashes, its last line says where.

## 2 December 2026
- **F6 settings sorted by use:** a new **Quick** section on top (open by default) with what you switch most:
  traffic, pedestrians, GTA damage, telemetry, drift score and bar, fuel, the lookalike car, warm tyres, auto reset.
  Then Look and feel, Races, Police, Drift scoring, Car and steering, Hits, Dashboard, and Info and extras. Eleven
  old settings that no longer did anything useful (old steering methods, an old rev counter mode, two test tools)
  are gone from the menu.
- **Races: no more stopping for oncoming traffic.** Opponents out overtaking go straight back into their lane when
  a car comes the other way, instead of all stopping.
- **Opponents turned round in the street** turn back onto the route there, instead of GTA finding another way.
- **Always to the start:** races, drift runs and the zone editor take you onto the start, also from close by.
- **Head-on crashes** count the other car's speed (a bus coming at you hits like a bus), and pushing cars along no
  longer builds up until they shoot off.
- **Police** holding you in a box-in or a roadblock are much harder to push away, and in a 5-star chase hard hits
  wreck your engine: a few big ones and your car burns.
- **Minimap:** the recorded route's line, done a different way (the first try didn't show).
- **First person:** the player model is hidden while the wider view's camera is on.
- **Resets:** every automatic reset is written down with the reason and the spot, to find the odd ones.
- **Busted at roadblocks:** stopped at a roadblock with police beside you, you now get busted (they used to be
  moved away after a moment).
- **Police PITs:** a car that overshoots while lining up a PIT turns in or goes back to chasing, instead of braking
  hard and swerving in front of you.
- **Opponents in slow traffic** follow a crawling car at its speed instead of bumping into it.
- **Race results:** the last line of the results panel shows in full again (F11 closes).
- **Installer on a standard Windows account:** if someone else types the admin password, Los Setto still goes into
  your own app list and folders.
- **Drift zone editor:** F11, pick a drift track, "Edit its zones": drive along it, Up starts and ends a zone exactly
  where you are (Up inside a zone removes it), Left/Right make it narrower or wider, Enter saves, F11 cancels.
- **Drift zones have a width:** points count double only inside it (14 m unless you change it). The orange gates
  are as wide as the zone and dots mark both its edges. Left/Right set it while recording a new track too.
- **Race menu:** a drift track turns the menu orange and its line says "Drift track"; race routes stay red.
- **Race opponents don't stop for nothing:** three of them side by side on the grid all took the same car ahead for
  theirs and stopped; behind a parked car or a queue they now creep on slowly instead of waiting.
- **Hits:** GTA cars count a bit over their real weight (was double) and crashes bounce less, so a truck now
  pushes you clearly harder than a car, and driving into a parked car no longer shoves you back.
- **Police cars** no longer blow up from one hard ram: it takes a really big crash, or a few hard ones.
- **T-bones spin you:** a car hitting your side at 50-70 km/h used to turn you only a quarter, and a hit a little
  off the side mostly pushed you. Hits off the car's centre now spin you about twice as much, and one hit can turn
  you much faster than before (restart Assetto Corsa for it). F6 > Hits > "Spin from hits" sets it (0.6 now).
- **The route on the map follows a recorded route:** in races and drift runs on a recorded route, the map and
  minimap show the route's own line instead of GTA's GPS (which went its own way, in the docks for example).
- **Linking from inside a building** puts you in the car on the road outside, and a new car's rev dial question
  waits until you're sitting in the car.
- **Recording a route or drift track:** the keys are on a smaller line of their own, so the header fits.
- **Bridges fixed (needs a track rebuild):** two things in GTA's collision that GTA's own cars don't notice made
  the potholes. Some pieces of road, like the joints across a bridge, are stored upside down: the track builder
  made them "wall", so in Assetto Corsa the tyres dropped through them onto a layer below and the car scraped
  along on its body. And some joints are real gaps, which GTA's round wheels roll over, but Assetto Corsa's tyre
  looks straight down from one point and dropped into them. The builder now turns such pieces the right way up
  and closes cracks up to 60 cm between road pieces at the same height (and of a surface stored both ways round it
  keeps the road side). This should help bridges and flyovers all over the map.
- **Race opponents see traffic:** they now look ahead along their own line for GTA's cars (driving, parked, or
  coming the other way) and for things standing in the road. They go round in a lane that stays clear while they
  get past (never into an oncoming car, you or another racer), or slow down and follow at its speed until there's
  room. The F6 race director info shows what each one is doing about traffic.
- **GTA damage on your car, on by default:** your GTA car gets dents, broken glass and parts knocked off, but it
  can't smoke, catch fire or be wrecked (Assetto Corsa's damage stays off). Switch it off in F6 > Car to keep it
  like new. In a 5-star police chase they can still wreck you.
- **Uninstaller:** Los Setto now shows up in Windows Settings > Apps (and has an uninstall.bat). Uninstalling
  removes everything the mod installed and asks whether to delete your own settings, routes and records too (it
  keeps them unless you say yes). ScriptHookV and CSP are left alone.
- **GTA updates:** the link message shows your GTA version. If a GTA update moves what the mod reads from GTA's
  memory, it tells you once (GTA's own rev needle and speedometer show until a Los Setto update; everything else
  works) instead of just going quiet. The setup notes your GTA and ScriptHookV versions, warns when your GTA is
  newer than the newest one tested, and `setup.bat -RebuildTrack` after an update also gets the newest CodeWalker.
- **Setup finds more GTA V copies:** Steam, Epic and the Rockstar Games Launcher (also in other folders than the
  default). On GTA V Legacy or the Microsoft Store / Game Pass version it tells you what may not work and asks first.
- **Drift totals safe:** drift track best scores were saved in the same file as your overall drift total and best
  combo, so one could overwrite the other. They have their own file now (scores already saved there are moved
  over).

## 1 December 2026 (evening)
- **Text back to how it was:** the boxes behind every line are gone again (they looked bad on the telemetry and
  F7); only the small speed and gear line keeps its box. The results panels stay.
- **First-person speed view:** back in GTA's own spot (you see the dash again), with your head hidden so it no
  longer pops into view over bumps; after looking around it comes back to exactly the right place.
- **Drift zones on the road:** on a drift track run, each zone shows as an orange ring across the road at its
  start and end and orange dots along it.
- **Police PIT you:** a police car behind you now lines up beside your rear corner and turns into it (a real
  PIT manoeuvre) instead of bumping you from behind - GTA's own "drive round other cars" is off for that moment.
- **Police get through roadblocks:** they only slow down on the way into one (not as much, and not once past it),
  and one stuck in a roadblock for a couple of seconds is put back on the road behind you.
- **No "Driving it from Assetto Corsa" line** while you remote-control a car.

## 1 December 2026
- **Everything in the menus' look:** the race results and drift track results are now panels like the F11 menu
  (a title bar and a row per car, yours highlighted), and every other line on screen - the race and drift lines,
  the countdown, messages, police lines, fuel warnings, F7 - sits on a dark box with a coloured strip like a menu
  row (red for races and police, blue for the link).
- **Checked and fixed:** the car F8 brings you never lands on top of a passing car; a car on its side counts like
  the roof for being busted; race opponents no longer give up passes because of the car they're passing.
- **Drift tracks (new):** in the F11 menu, "record a new drift track": drive it and press Up to start and end drift
  zones, Enter at the finish to save it. Run it from start to finish: every drift scores, and inside a zone the
  points count double. Your best score on each track is kept per AC car, like best race times.
- **Races on narrow roads:** on roads with one lane each way (the hills, back streets) opponents now use the whole
  road, driving the middle of it, and move back into their own lane when a car comes the other way. Wider streets
  are as before.
- **No more crash linking indoors:** F8 inside a building (like Trevor's house at the start) spawned the car
  inside it and GTA crashed. Now the car comes on the road outside.
- **F8 on foot: the car comes next to you:** on the nearest road beside you (you stay on foot), and the Assetto
  Corsa car is moved to it.
- **Remote control:** getting out of a linked car keeps the link - drive the empty car from Assetto Corsa while you
  watch. F8 stops it. Getting into another car or dying ends it too.
- **Steering measured once per car:** a GTA car you've linked before uses its saved steering straight away - no
  measuring sweep every time you link it.
- **First-person speed view:** starts as soon as you're in first person (no visible switch at 50 km/h), and sits a
  little further forward so you no longer see the inside of your own head.
- **Races - no more driving into oncoming traffic:** an opponent only moves out to pass where the lane ahead is
  clear, and gives up and pulls back in as soon as a car comes the other way.
- **Races - no shoving:** stuck right behind you with no way past, an opponent slows to your speed instead of
  pushing you along.
- **Races - grid and start:** grid cars face along the road and never end up in a house behind you; the teleport to
  a route's start faces you along the road.
- **Races off-road:** opponents go a bit slower where the course leaves the road, so you can win there too.
- **Police bump you again:** they ram you from behind and cut in front of you like before (the calmer moves were
  meant for race opponents only). You're busted when you stop with police standing round you (within 15 m), or
  when they've put you on your roof.
- **Cars stay:** unlinking no longer makes the car vanish; it stays where it is as an ordinary GTA car.

## 30 November 2026
- **First-person speed view (test):** F6 "First-person view wider at speed" widens the in-car first-person view as
  you go faster (from 50 km/h, the full amount at 200). Looking around, looking back (C) or the cinematic camera
  (R) gives GTA's own view back for a second. 0 = off (the default). The speed boost screen effect stays for third
  person.
- **Races on easy leave you room:** easy opponents no longer move over to block you, and medium ones cover a
  little less of the road than hard and chaotic.
- **F8 on foot gives you a car where you stand:** away from the Assetto Corsa car (where you left your last car),
  F8 and Shift+F8 now spawn the new car right where you are and move the AC car there, instead of putting you back
  at the old car's spot. Right next to the AC car it works as before.
- **Police:** a wrecked or burnt-out police car is replaced a few seconds later, also while they're searching for
  you. Off the road (fields) the ones behind you keep up too. In a 5-star chase your own GTA car can be damaged:
  dents, and they can wreck it.
- **Speed boost effect (test):** F6 "Speed boost effect from" switches on GTA's own race speed-boost screen look
  above the speed you set (e.g. 150 km/h), in every view including first person; it goes off again 15 km/h below.
  0 = off (the default).
- **Speed view removed** (it was jittery: GTA only lets a script follow its camera a frame late). The speed
  blur and road shake stay ("Speed effects" in F6).
- **Off-road (new track build):** the dirt roads GTA paves with "dusty concrete" out in the hills (like the one at
  -232, 4122) now drive like gravel too; dusty paving in towns stays road.
- **Speed view smoother (test):** the wider view now follows GTA's own smooth camera instead of being fixed to the
  car, which made it jittery in corners.
- **F7** shows where you are on the map on its ground line (handy for reporting a spot with the wrong ground).
- **Police don't lose you on one straight:** a police car behind you that you can't see keeps up with your speed
  on the straights (closing in slowly from further back), so a fast car alone doesn't shake them off - you have
  to break their sight and get away. The first 15 seconds of a chase they always know where you are, so starting
  one in town no longer ends it straight away.
- **Races - calm, F1-style defending:** an opponent you're closing on now moves slowly onto your line and stays
  there while you're behind it, instead of jerking across and back. One move only: switch sides and it won't swerve
  back across in front of you. To pass, opponents move out beside the car ahead and drift back onto the racing line
  once they're past. Chaotic moves quicker, but less often; easy moves gently.
- **Race fights make sense:** opponents no longer swerve across in front of you at the last moment - they defend
  earlier, with a gradual move onto your line. They don't attack or defend into traffic or into each other, only
  try to pass when they're at least as quick as you, and fight each other less often.

## 29 November 2026 (evening)
- **Fixes from a full check of the whole mod:**
  - Getting wasted or busted ends an F10 police chase (the stars no longer come back after the hospital) and a race.
  - Spike strips burst your AC tyres even while a police car is pushing against you.
  - Your own car can be damaged again after you unlink it (it stayed bullet- and fireproof), and a raised steering
    lock no longer stays on GTA's traffic cars of that model.
  - After a trainer teleport that was given up (you got out while the ground loaded), the AC car gets its own
    weight and top speed back.
  - Renaming or deleting a race route takes your saved pace on it along, so opponents still know your pace.
  - F8 in your own car works the first time after restarting GTA with AC left open.
  - F6 dial settings changed while not linked are kept on the next link.
  - The installer rebuilds the collision reader when a new version brings changes to it.
- **Put back on the road, not at the start:** falling through the map twice in a row, or Assetto Corsa sending the
  car back to its start after a fall, now puts you back on the road you were driving. Lying on your roof (or side)
  for 2 seconds puts the car back on its wheels right there.
- **Off-road (new track build):** dirt paths over the hills that drove like grass now drive like gravel, and
  desert rock no longer counts as beach sand. Grass is a little looser with a bit more drag, so it's harder to
  drive straight up a hill.
- **Races - no running away at the front:** opponents behind you now keep up on every level (chaotic too), more
  the further back they are, so leading means defending instead of driving off alone.
- **Races - more fights:** opponents try to pass from either side (left one time, right the next), attack from a
  bit further back, and fight each other more often.
- **Police keep up with fast cars:** the police get more power the quicker your AC car is (its power for its
  weight: an Audi Quattro about twice what an M1 gets), and when you pull away from them on a straight while they
  can still see you, they find a bit more again until they've closed up. F6 "Police info" shows both.
- **Steering measuring can't be spoilt:** while the steering is measured on linking (a second or two), the car is
  held still and the screen says so, so driving off straight away no longer cuts the measuring short. Steering
  yourself meanwhile makes it wait ("let go of the wheel for a moment") and start over once you let go; if you keep
  steering for a few seconds it learns from your driving instead.
- **Speed view (test):** in the third-person views the view widens as you go faster, up to 10 degrees wider at
  200 km/h. F6 "Speed view" sets how much (0 switches it off and gives GTA's camera back). Not in first person yet;
  GTA's cinematic camera button still works. Its blur comes from "Speed effects" (at 0: no blur in this view).

## 29 November 2026
- **Big jumps land cleanly:** after a big jump the car's suspension no longer bounces on and on like a slinky; for
  about a second after the landing it settles quickly. Normal driving, kerbs and small hops feel exactly as before.
- **A GTA car like your AC car:** Shift+F8 links the GTA car that looks most like the AC car you're driving (an M3
  E30 shows as the Sentinel Classic, a Supra as the Jester Classic). Cars without a GTA lookalike get one of the
  same kind: drift, rally, muscle, super, classic and so on. F8 still links your usual car, or switch "GTA car like
  the AC car" on in F6 to always get the lookalike. You can add your own lookalikes in car_match.txt. The lookalike
  is only the look: your AC car keeps its own weight and top speed.
- **Choose your GTA car in F6:** the first line of the settings menu picks the GTA car F8 gives you: Left/Right
  through about 75 cars, or Enter to type any model name (a name GTA doesn't know gives you a Sultan and says so).
- **Tidier settings menu:** F6's sections start closed; open the ones you use with Enter and they stay open. The
  most used sections are at the top.

## 28 November 2026 (evening, later)
- **Speed effects:** GTA's motion blur and a light road shake now grow with your speed, so 100 km/h looks more like
  100 (people new to sim racing felt it like 60). The first line in F6, "Speed effects": 0 switches it off, 1 is
  the default, up to 2. The blur needs GTA's own Motion Blur setting turned on.
- **Race opponents don't turn round any more:** after you crash or spin, nobody tries to ram you from behind (it
  could send them back the way they came), and a car put back on the road after getting stuck always faces the
  right way.
- **Police:** they don't turn round after you crash or spin any more (same fix as the races), and when you leave the
  road they come straight at you across country instead of trying to follow you round by the roads.
- **Drift scrapes:** scraping past a wall or a car no longer loses your combo, even if it costs some speed or
  flicks the car round for a moment. Only a real crash (most of your speed gone at once) or a real spin does.

## 28 November 2026 (afternoon)
- **Off-road reworked:** GTA's dirt roads and trails now drive like loose gravel - a rally car can be held in a
  slide, road cars get slippery but stay manageable. Grass is a little slipperier with light drag (you can still
  climb the mountains), beach sand a bit draggier but never enough to get you stuck. Off-road ground is a touch
  smoother: the sharpest little edges of GTA's terrain are rounded off.
- **Bridges and interiors:** the joints that sometimes threw you up or stopped you dead at speed are fixed (new
  track build).
- **F7** shows the ground under each wheel and how much grip it has.

## 28 November 2026 (morning)
- **Police chases reworked (Need for Speed style):** the police come at you fast and stay on you while they can
  see you; they ram you from behind and cut across in front of you to box you in. Break their line of sight (round
  a corner, off the road, up an exit) and they start searching: a red circle on the map where they last saw you -
  get out of it and stay unseen for 10 s (15 at 4 stars, 20 at 5) and you've lost them. Hit a police car hard and
  its engine smokes; a really heavy crash wrecks it or sets it on fire - a new one comes a few seconds later.
  From 4 stars there are roadblocks ahead of you (squeeze through the gap; the police have to slow down for them
  too), at 5 stars with a spike strip. F10 now goes 3, 4, 5 stars, off. The chase gets hotter by itself (a star
  more after a minute and a half, or after wrecking three of them; switchable in F6). 5 stars builds up: three cars,
  then a faster fourth, then they all get faster, and after a few minutes a fifth comes at you from ahead.
- **Race opponents** no longer stop for a moment after a defend or attack move.
- **Races reworked - a race director:** opponents brake for sharp corners like a real car would (no more GTA AI
  taking hairpins impossibly fast), go your own pace on the straights (your best run on each route in each AC car is
  remembered), and the pack stays together around you. If you lose a lot of time out of their sight, easy waits for
  you, medium and hard partly, chaotic never. Opponents defend when you close in and attack from right behind you,
  and fight each other too. The race line shows your gap to the car ahead and behind in seconds.
- **Steering measured on every car:** when you link a car, GTA's steering sweeps left, right and back by itself for
  two seconds (like a wheel calibrating at start-up). The script finds where GTA keeps each front wheel's angle and
  how much of the steering this GTA car really shows, and corrects for it - the ZR350 and a truck turn their wheels
  the same now. Standing still the wheels follow too. Wheel turn starts at 1.0 again (exactly AC's angle).

## 28 November 2026 (night)
- **Mixed opponents are really random now:** "mixed" always gave the same few cars (so one fast elegy among slow
  ones). Now there are groups of similar cars - tuners, sports, muscle, super, or everything - about 20 cars each, a
  new random pick every race and nobody twice.

## 28 November 2026 (evening)
- **Four race levels:** easy, medium, hard and chaotic. Easy and medium opponents don't barge past on the wrong side
  and have less power, so a slower AC car has a chance; chaotic is for the fast ones.
- **Best times per AC car:** each route keeps a best time for every AC car you race it with.
- **Teleport to a race start on a slope:** the car is held still until the countdown, no more rolling away.
- **Steering standing still:** GTA's wheels keep following the steering when the car stands still.
- **Police** keep up better once you're ahead of them.
- **Drift:** scraping past something no longer loses your combo (only a real crash does); F6 has a reset for the
  drift total and best combo.
- **Lawnmowers and golf carts** drive like an ordinary car (they were spinning like a top).

## 28 November 2026 (later)
- **Races start on a grid:** two side by side, and you start at the back (or the middle, or the front: "Your start"
  in the race menu). **No jumping the start:** your car is held until GO.
- **Rewind (F5):** puts you back about 5 seconds along the road you drove, standing still; press again to go further.
  Handy after a crash in a race.
- **Highway races are harder:** opponents behind you get more catch-up (up to 3x in F6) and come back sooner when
  left far behind.
- **Police:** start a chase standing still and you get a few seconds to get going; once you're moving they keep up
  better and are brought back up behind you more often (adjustable in F6).
- **Drift scoring:** a drift starts at 20 degrees (small angles only keep a drift going, through transitions); a
  combo is no longer lost when you reset, teleport or start a race - it's banked. The drift total is saved too.

## 28 November 2026
- **Rev needle for any dial:** where a dial's last number sits on GTA's needle differs per car, so in F6 the needle
  now waits at that spot while you're on "Rev dial ends at" or "Needle onto that number" - nudge it onto the number
  once and it's saved for that car. 8000 dials are right without it now, and dials can end anywhere from 1000 rpm
  (truck dials up to 25 x100 = 2500).
- **Trains** make the AC car as heavy as it gets (and hold it to 130 km/h). **Lawnmowers, golf carts, forklifts** no
  longer count as utility trucks: they get their own (light) weight and their own top speed.

## 27 November 2026 (night)
- **Rev needle worked out from photos of the rev needle test:** GTA's needle sweeps further than most dials (on 7000
  dials its end is past 8000), so the needle now lands on the right number. While driving GTA's own engine tugs the
  needle back down; that's measured every frame and made up for.
- **New-car rev dial question:** while it asks for the last number on the dial, the needle points where that number
  should be - not on it? Up/Down nudges it there, and that's saved for the car.
- **Steering:** GTA's wheels ease off smoothly towards full lock instead of suddenly turning less past 70%, so
  turning far (parking, standing still) shows more angle; can be switched off in F6. No more jitter from the
  steering lead.
- **Police (F10) stay close:** they start just behind you, one that drops more than ~110 m back is brought right up
  again, and they get their full catch-up sooner. Losing them is quicker: 200 m away for 8 s (both adjustable in F6).
- **Races on highways are harder:** opponents get their full catch-up from 150 m behind (was 300 m).
- **Name your races:** after recording a route GTA's keyboard opens to name it. In the race menu a saved route can be
  renamed or deleted (Enter twice); its best times go with it.

## 27 November 2026 (later)
- **Rev needle test** (F6, GTA dashboard): holds GTA's needle at five fixed values in turn so the dial can be read and
  the exact rule worked out; until then the needle is back to the simple version that was closest.
- **Steering soft end:** with a big Wheel turn, GTA's wheels used to hit their end long before AC's. Now the last part
  of GTA's range is spread out, so GTA's full lock comes when AC's wheels are at full lock too; normal driving keeps
  the Wheel turn you chose.
- **Rev needle** corrected again from measurements on four cars: GTA's needles point lower on their dials than
  thought (about a fifth of the dial), now made up for. **Hold the arrow keys** to scroll and change values in all
  menus. **Pushing** cars along slowly got a bit lighter.
- **Steering, simpler:** GTA's wheels get AC's real angle (plus a third, as GTA gives only about 3/4 of what it's asked),
  through GTA's own steering input only. New **Wheel turn** setting in F6 to make GTA's wheels turn more (or less)
  than AC's real angle, to taste. GTA's steering lock is no longer raised by default.
- **Steering:** GTA's wheels are now driven through one way only (GTA's own steering input), without GTA's extra
  steering "bias" adding on top - the cause of the early full lock and the odd steering.
- **Police chases are harder:** faster pursuit cars (more power and top speed, more so the further back they are),
  brought back up behind you more often, GTA can no longer end the chase by itself; lose them by getting 300 m away
  for 15 s.
- **Rev needle** reads right on GTA's dials now (GTA's needle starts at idle, which put it about 1000 rpm low).
- **Races are harder:** opponents get more power and top speed when behind you, and ones left far behind come back
  into the race sooner. **The race menu** has the same look as the settings menu.
- **Pushing:** slowly pushing a car along is easier (no more brick), and knocked-over fences lying in front of you
  can be pushed away. Vans, trucks and buses got a little more top speed. The drift panel lost its pink bar.

## 27 November 2026
- **Rev dial per car, asked once:** link a car the mod doesn't know yet and it asks for the last number on its rev
  dial (the needle moves along while you choose). Saved per car, so over time every car is known. Can be switched
  off in F6 (GTA dashboard).
- **Steering:** GTA's front wheels now follow your wheel evenly. The script checks every frame where GTA's wheels
  really are and corrects them towards the AC car's real angle, so no more full lock too early or barely turning.
- **Rev counter at the real rpm:** the needle shows AC's actual rpm on GTA's dial. Set where each car's dial ends
  (7000, 10000, ...) once in F6, and it's remembered per car.
- **Police chase (F10) reworked:** police cars come from just behind you on the road you drove and keep up with fast
  AC cars. One that falls far behind gets brought back up a few times a minute, so good driving still gets you away.
  Lose them (400 m for 15 s) or get busted. A wanted level GTA gives you itself brings GTA's normal police.
- **Pushing traffic** no longer shoots cars away: a car you push can't go much faster than you.
- **Settings menu reorganised:** World, Car, GUI, Drift and Fuel at the top; the drift score and angle bar got the
  same look as the menu.

## 26 November 2026
- **Working dashboard:** GTA's rev needle and speedometer in first person show the AC car's rpm and speed, with a
  speedometer scale per car (GTA's dials are drawn differently per car).
- **Real steering angle:** GTA's front wheels turn as far as the AC car's really do; on drift cars GTA's steering lock
  is raised to match.
- **Police pursuit:** GTA's own police cars stay away during a chase; the script sends its own pursuit cars that ram
  and box you in. Helicopters and roadblocks at 4 stars. Busted when boxed in and stopped (optional).
- **Heavy vehicles:** in a van, truck or bus the AC car gets heavier and has that vehicle's top speed.
- **Races:** teleport to a recorded route's start; every opponent behind you gets help keeping up, stuck cars recover,
  cars left far behind rejoin out of sight; opponents follow the GPS line in waypoint races.
- **Crashes:** clipping a passing car's wheel no longer causes huge spins; cars scraping along each other drag and
  turn each other; glancing hits are gentler; traffic weight setting (heavier traffic).
- **Brake lights** follow your brake pedal. **Traffic and pedestrian sliders** (0 = an empty city).
- **Warm tyres** option (all four tyres at working temperature); switching it off puts them back.
- **Drift best** saves properly (kerbs and bumps no longer count as crashes).
- **Settings menu (F6)** looks like a trainer menu: coloured sections, values on the right, on/off in green/red.
- Standing against trees and concrete no longer glitches.

## 23-25 November 2026
- **Low-memory track:** AC needs about 0.5 GB instead of ~16 GB for nearly the same terrain.
- **Off-road feels like rally:** dirt, gravel, grass and sand are drivable instead of stopping you dead.
- **Fences and gates** can be knocked over; knocking over objects is felt as a hit. **Drift angle bar.**

## 22 November 2026
- **F6 settings menu:** change everything live while driving, saved automatically.
- **Telemetry panel:** gear, speed, real rpm, throttle/brake graph, tyre temperatures, pressures and wear, fuel,
  ABS/TC, boost; size and position adjustable.
- **Races (F11):** time trials, best times with live splits, circuits with laps, opponents' difficulty.
- **Drift scoring:** points for angle and speed, combo multiplier, best combo saved.
- **Fuel:** the AC car uses real fuel; low-fuel warning with a route to the nearest of GTA's 26 gas stations; stop at
  a pump to refuel, paid with your character's money.
- **Spin from hits:** off-centre hits turn your car. **GTA cars you hit** get shoved and spun too.
- **Vehicle weight:** motorbikes get knocked about, trucks shove cars aside.
- Trainer teleports work while linked. Easy-install groundwork (setup, prebuilt GTA script).

## 21 November 2026
- **Spike strips and shot tyres** blow the same tyre in AC.
- **F10 police chase** key (3 stars, 4 stars, off).
- **F11 street races** against GTA AI drivers: to the map waypoint, or along routes you record by driving them.
- All keys configurable.

## 20 November 2026
- **Traffic and pedestrians hit back:** crashes push your AC car, worked out from both vehicles' weights.
- **F9** puts the AC car back on its wheels where you are; automatic when you fall under the map or get stuck.
- The AC car gets repaired automatically after hard crashes (no more pulling to one side).
- No more shaking against barriers and walls. Big concrete barriers, containers and planters are solid.
- The whole map's collision read straight from your own GTA files (tunnels and interiors included).

## 17 November 2026: first drive
- Assetto Corsa drives the car (physics, wheel, force feedback, any AC car), GTA V shows it in Los Santos with
  traffic, pedestrians and police.
- The AC track is built from GTA's own collision files on your PC; kerbs, walls and ramps work.
- F8 links the GTA car you're in; its wheels, steering, rev counter and brake lights follow AC.
