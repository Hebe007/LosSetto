# Drift tracks (design, 1 Dec 2026)

The user's idea: "drift zones" that make "drift tracks" - not races, but the highest drift score you can get on a
track is kept. Decided with the user (questions on 1 Dec):

- **Making one:** in the F11 menu, a new entry after "record a new route": "Record a new drift track". Drive the
  track; **Up arrow** starts a drift zone, Up again ends it (marked by hand); **Enter** at the finish saves it (an
  open zone ends there). Name "Drift track N (x km)"; renamed and deleted like routes (its best scores go along).
- **Scoring:** the whole track scores with the normal drift counter (angle, speed, combo multiplier, banked when the
  drift ends, lost on a crash or spin). Inside a zone the points count **double** (x2).
- **A run:** start to finish, like a sprint: teleported to the start if far (as routes), countdown (car held), GO,
  checkpoints to the finish. No opponents, no laps. F11 cancels.
- **Best:** per track and AC car (like best times), in Documents\GtaAcLink\drift_track_best.txt (`key|score`, key =
  "track name @ AC car"). The results show the score, the best, and NEW BEST.
- **On screen during a run:** a line "DRIFT TRACK  <score>   best <best>" and "DRIFT ZONE x2" inside a zone (the
  normal drift combo panel shows too).

Storage: drift tracks live in gta_race_routes.txt with the routes: `name|pts|drift:a-b;c-d` (a, b = point indices
of a zone's start and end; old two-field lines are routes). The score of a run = (drift total + running combo) at
the finish minus the same at GO, fed by main every frame; zone = your progress along the course (fraction of its
length) inside a zone's [start, end] fraction (+-5 m).
