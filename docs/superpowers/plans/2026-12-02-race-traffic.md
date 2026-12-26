# Plan: race opponents see traffic

1. Tests (tests/test_race.cpp, FakeWorld gets `things`): a slow car ahead -> round it in a free lane and back; no
   free lane -> follows at its speed, round once clear; oncoming car in the free lane -> waits, then round; a parked
   car and an object -> round; its own race cars in the list aren't traffic; F6 info line says it; 6 s at most.
2. race.hpp: `Obstacle`, `RaceWorld::obstaclesNear`, Racer: kDodge, dodging, trafficHeld, followId/Since, note.
3. race.cpp raceLines: see, in-the-way, free lane, dodge/follow; speed caps combined with holding back behind you;
   the "give it up" check skips a dodge; info line.
4. race_shv: obstaclesNear (worldGetAll* via GetProcAddress, fallback nearby vehicles), natives; winchk.
5. Changelog, roadmap, status; one fresh review.
