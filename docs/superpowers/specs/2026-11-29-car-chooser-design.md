# Default car chooser in F6 (short design, approved 2026-11-29)

- Intent: choose the GTA car F8 links (today the `model` line in gta_link.ini) from the game, quickly.
- The first line of F6, above every section and always shown: "Your GTA car: <model>".
- Left/Right step through the race groups' cars (tuners, sports, muscle, super; ~75, no duplicates); Enter opens
  GTA's keyboard to type any model name (Esc keeps the old one; empty or bad characters ignored).
- Saved as `model` in settings.ini; used from the next F8 link (no swap while driving). Shift+F8 and "GTA car like
  the AC car" unchanged.
- Approaches: a list only (no other cars), typing only (slow), both (chosen).
- Left to the builder: the order of the list (the race groups' order), the label wording.
