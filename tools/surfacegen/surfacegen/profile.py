"""Switch an existing track layout's off-road feel without rebuilding it (rewrites only its surfaces.ini):
    python -m surfacegen.profile --track "...\\assettocorsa\\content\\tracks\\gta_ls" --layout full --profile rally
Profiles: rally (loose but drivable off-road) or circuit (grass and sand stop you like run-off). Restart AC after."""
from __future__ import annotations

import argparse
from pathlib import Path

from .track import PROFILES, set_profile


def main(argv: list[str] | None = None) -> None:
    ap = argparse.ArgumentParser(prog="surfacegen.profile")
    ap.add_argument("--track", type=Path, required=True, help="the track folder (content\\tracks\\gta_ls)")
    ap.add_argument("--layout", required=True, help="full, lite, ...")
    ap.add_argument("--profile", choices=sorted(PROFILES), required=True)
    a = ap.parse_args(argv)
    keys = set_profile(a.track, a.layout, a.profile)
    print(f"{a.track.name} / {a.layout}: surfaces set to '{a.profile}' ({', '.join(keys)}). Restart AC to use them.")


if __name__ == "__main__":
    main()
