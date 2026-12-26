# Drift zone editor and zone width (2 December 2026)

## Why
The user (2 Dec): drift zones are "visible, but a bit hard to place ... I don't know if an editor afterwards would
be possible", then "Add the editor, would be nice to make the drift zone less wide or wider".

## What
- **Width per zone:** every zone has a width (default 14 m, a bit wider than most roads). Points count double only
  inside it: along the zone (as before, +-3 m) and within half the width of the track's line. The orange gates at
  its ends are as wide as the zone, the dots along it run along both its edges.
- **Recording a new drift track:** Left/Right while in a zone make it narrower/wider (4..30 m, 2 m a press).
- **Editor:** F11 menu, a drift track chosen: "Edit its zones" (Enter). You drive along the track (its line on the
  minimap, its zones on the road). Up where you are: inside a zone it removes that zone; else a zone starts there
  and Up again ends it. Left/Right: the width of the zone you're in (or the one being marked). Enter saves (the
  track, its best scores and the rest stay), F11 cancels (the zones stay as they were). Presses only count within
  15 m of the track's line.
- **Exact places:** a zone starts and ends exactly where you pressed: a point is put into the track's line there
  (on the line itself, so the track doesn't change shape).

## Files
Routes file: a zone is `a-b` (old, default width) or `a-b@w` (w in metres). Route gets `widths` (one per zone).
`RaceWorld::drawZoneMark(at, gate, size)`: size = the ring's width for a gate.
