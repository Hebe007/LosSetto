"""Write an Assetto Corsa multi-layout track folder around a generated kn5."""
from __future__ import annotations

import json
import math
from pathlib import Path

from .kn5 import start_matrix, write_kn5
from .surfaces import Mesh

# Starting values, tuned in spike B. Walls are NOT a surface: AC treats every surfaces.ini entry as ground the
# wheels drive on, while meshes named 1WALL... without an entry become solid barriers for the car's body.
SURFACES = {
    "ROAD":   dict(FRICTION=0.99, DAMPING=0, WAV="", WAV_PITCH=0, FF_EFFECT="NULL", DIRT_ADDITIVE=0, IS_VALID_TRACK=1,
                   SIN_HEIGHT=0, SIN_LENGTH=0, VIBRATION_GAIN=0, VIBRATION_LENGTH=0),
    "KERB":   dict(FRICTION=0.92, DAMPING=0, WAV="kerb.wav", WAV_PITCH=1.3, FF_EFFECT=1, DIRT_ADDITIVE=0, IS_VALID_TRACK=1,
                   SIN_HEIGHT=0, SIN_LENGTH=0, VIBRATION_GAIN=1.0, VIBRATION_LENGTH=1.5),
    "GRASS":  dict(FRICTION=0.60, DAMPING=0.1, WAV="grass.wav", WAV_PITCH=0, FF_EFFECT="NULL", DIRT_ADDITIVE=1, IS_VALID_TRACK=0,
                   SIN_HEIGHT=0.03, SIN_LENGTH=0.5, VIBRATION_GAIN=0.2, VIBRATION_LENGTH=0.5),
    "SAND":   dict(FRICTION=0.80, DAMPING=0.1, WAV="sand.wav", WAV_PITCH=0, FF_EFFECT="NULL", DIRT_ADDITIVE=1, IS_VALID_TRACK=0,
                   SIN_HEIGHT=0, SIN_LENGTH=0, VIBRATION_GAIN=0.2, VIBRATION_LENGTH=0.5),
    "SNOW":   dict(FRICTION=0.62, DAMPING=0.05, WAV="sand.wav", WAV_PITCH=0, FF_EFFECT="NULL", DIRT_ADDITIVE=0, IS_VALID_TRACK=0,
                   SIN_HEIGHT=0.01, SIN_LENGTH=0.4, VIBRATION_GAIN=0.1, VIBRATION_LENGTH=0.5),
    "ICE":    dict(FRICTION=0.30, DAMPING=0, WAV="", WAV_PITCH=0, FF_EFFECT="NULL", DIRT_ADDITIVE=0, IS_VALID_TRACK=0,
                   SIN_HEIGHT=0, SIN_LENGTH=0, VIBRATION_GAIN=0, VIBRATION_LENGTH=0),
    "GRAVEL": dict(FRICTION=0.70, DAMPING=0.05, WAV="gravel.wav", WAV_PITCH=0, FF_EFFECT="NULL", DIRT_ADDITIVE=1, IS_VALID_TRACK=0,
                   SIN_HEIGHT=0.02, SIN_LENGTH=0.4, VIBRATION_GAIN=0.3, VIBRATION_LENGTH=0.5),
}
# CSP's own surface types (its sounds and surface effects; AC itself ignores keys it doesn't know)
for _key, _type in (("KERB", "KERB"), ("GRASS", "GRASS"), ("SAND", "SAND"), ("GRAVEL", "GRAVEL"), ("SNOW", "SNOW"),
                    ("ICE", "ICE")):
    SURFACES[_key]["_EXT_SURFACE_TYPE"] = _type
CIRCUIT = SURFACES  # Kunos-like: grass and sand are run-off that stops you (heavy damping), like gravel traps

# Rally-like: off-road is loose but drivable. GTA's dirt roads (gravel here) are loose enough to hold a rally car in
# a slide, road cars slippery but manageable; grass looser with a little drag (round 16: still too easy to climb); beach sand
# a bit draggier - never enough to trap you. Small natural bumps (CSP perlin noise) instead of an even wave.
OFFROAD = ("GRASS", "SAND", "GRAVEL", "SNOW")
_NOISE = dict(_EXT_PERLIN_NOISE=1)
RALLY = {
    **SURFACES,
    "GRASS":  dict(SURFACES["GRASS"], FRICTION=0.66, DAMPING=0.04, DIRT_ADDITIVE=0.3, SIN_HEIGHT=0.01, SIN_LENGTH=0.6,
                   VIBRATION_GAIN=0.15, **_NOISE),
    "SAND":   dict(SURFACES["SAND"], FRICTION=0.68, DAMPING=0.04, DIRT_ADDITIVE=0.3, SIN_HEIGHT=0.008, SIN_LENGTH=0.5,
                   **_NOISE),
    "GRAVEL": dict(SURFACES["GRAVEL"], FRICTION=0.72, DAMPING=0, DIRT_ADDITIVE=0.3, SIN_HEIGHT=0.008, SIN_LENGTH=0.4,
                   VIBRATION_GAIN=0.25, **_NOISE),
    "SNOW":   dict(SURFACES["SNOW"], FRICTION=0.65, DAMPING=0.01, **_NOISE),
}


def _offroad_shift(table: dict, by: float) -> dict:
    """The same surfaces with off-road grip moved by `by` (roads and kerbs as they are)."""
    return {k: dict(v, FRICTION=round(v["FRICTION"] + by, 3)) if k in OFFROAD else v for k, v in table.items()}


RALLY_LOOSE = _offroad_shift(RALLY, -0.06)
RALLY_FIRM = _offroad_shift(RALLY, 0.06)
PROFILES = {"rally": RALLY, "rally_loose": RALLY_LOOSE, "rally_firm": RALLY_FIRM, "circuit": CIRCUIT}

GATE_HALF_WIDTH = 8.0


def surfaces_ini(keys, profile: str = "rally") -> str:
    """surfaces.ini for the surface keys a layout uses."""
    table = PROFILES[profile]
    sections = []
    for i, key in enumerate(k for k in table if k in keys):
        lines = [f"[SURFACE_{i}]", f"KEY={key}"] + [f"{k}={v}" for k, v in table[key].items()]
        lines += ["BLACK_FLAG_TIME=0", "IS_PITLANE=0"]
        sections.append("\n".join(lines))
    return "\n\n".join(sections) + "\n"


def set_profile(track: Path, layout: str, profile: str) -> list[str]:
    """Rewrite an existing layout's surfaces.ini with another profile (no rebuild). Returns the keys it has."""
    ini = Path(track) / layout / "data" / "surfaces.ini"
    keys = [ln.split("=", 1)[1].strip() for ln in ini.read_text().splitlines() if ln.startswith("KEY=")]
    ini.write_text(surfaces_ini(set(keys), profile))
    return keys


def write_track(out: Path, layout: str, meshes: dict[str, Mesh], start_gta: tuple[float, float, float, float],
                visible: bool = False, double_sided: bool = False, flip_walls: bool = False, writer=None,
                profile: str = "rally") -> None:
    out = Path(out)
    track = out.name
    kn5_name = f"{track}_{layout}.kn5"
    out.mkdir(parents=True, exist_ok=True)
    x, y, z, heading = start_gta
    start = start_matrix((x, y, z), heading)
    # time gates either side of the start, perpendicular to the heading (GTA space)
    h = math.radians(heading)
    side = (math.cos(h), math.sin(h))
    left = start_matrix((x - side[0] * GATE_HALF_WIDTH, y - side[1] * GATE_HALF_WIDTH, z), heading)
    right = start_matrix((x + side[0] * GATE_HALF_WIDTH, y + side[1] * GATE_HALF_WIDTH, z), heading)
    dummies = {"AC_START_0": start, "AC_PIT_0": start, "AC_HOTLAP_START_0": start,
               "AC_TIME_0_L": left, "AC_TIME_0_R": right}
    (writer or write_kn5)(out / kn5_name, meshes, dummies, visible=visible, double_sided=double_sided, flip_walls=flip_walls)

    (out / f"models_{layout}.ini").write_text(f"[MODEL_0]\nFILE={kn5_name}\nPOSITION=0,0,0\nROTATION=0,0,0\n")

    data = out / layout / "data"
    data.mkdir(parents=True, exist_ok=True)
    used = {('ROAD' if k == 'ROAD_WALL' else k) for k in meshes if k != '__verts__'}
    (data / "surfaces.ini").write_text(surfaces_ini(used, profile))

    ui = out / "ui" / layout
    ui.mkdir(parents=True, exist_ok=True)
    (ui / "ui_track.json").write_text(json.dumps({
        "name": f"GTA V physics ({layout})",
        "description": "Invisible driving surface generated from your own GTA V collision files. For the GTA link only.",
        "tags": ["gta-link"], "country": "", "city": "Los Santos", "length": "", "width": "",
        "pitboxes": "1", "run": "clockwise"}, indent=2))
