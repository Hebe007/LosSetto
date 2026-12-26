# Drift tracks - plan (spec: specs/2026-12-01-drift-tracks-design.md)

Test-first, one task at a time (tests in tests/test_race.cpp and tests/test_drift.cpp).
1. Route.drift + Route.zones; routesToText/routesFromText round trip; old lines still routes.
2. Recording: menu entry "record a new drift track" (route_ = routes + 2); Up toggles a zone (a point is added
   where you are), Enter saves (closing an open zone); name "Drift track N (x km)"; too short as routes.
3. Drift::setBonus(m): combo points this frame x m; combo() getter.
4. Running a drift track: no opponents and one lap whatever the menu says; driftRunning(), driftBonus() (2 inside a
   zone while racing), driftFeed(totalPlusCombo); score at finish; best per track + AC car via
   RaceWorld::loadDriftBest/saveDriftBest; menu info line with zones and best; HUD and results lines.
5. Rename/delete: the drift bests go along.
6. main.cpp: drift.update also while race.driftRunning(); setBonus(race.driftBonus()); race.driftFeed(...);
   ShvRaceWorld drift_best.txt in Documents\GtaAcLink. Syntax check, docs (changelog, status, roadmap).
