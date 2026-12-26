"""gta/gta_link.ini goes into every new player's GTA folder: its values must be the script's own defaults (review 26 Dec:
it still started races on hard, with explanations from before there were four levels)."""
import re
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]
MAIN = (ROOT / "gta/src/main.cpp").read_text(encoding="utf-8")
INI = (ROOT / "gta/gta_link.ini").read_text(encoding="utf-8")
SHIPPED = dict(re.findall(r"^(\w+)=(.*?)\s*$", INI, re.M))
DEFAULTS = {k: v for k, v in re.findall(r'(?:iniValue|shippedValue|iniKey)\("(\w+)", "([^"]*)"', MAIN)}
ELSEWHERE = {"race_cars", "shm_name"}  # their defaults are lists and names in the code


def same(a, b):
    try:
        return float(a) == float(b)
    except ValueError:
        return a == b


@pytest.mark.parametrize("key", sorted(set(SHIPPED) - ELSEWHERE))
def test_shipped_value_is_the_scripts_default(key):
    assert key in DEFAULTS, f"{key}: the script doesn't read it"
    assert same(SHIPPED[key], DEFAULTS[key]), f"{key}: {SHIPPED[key]} in the file, {DEFAULTS[key]} in the script"


def test_every_key_can_be_changed_in_the_file():
    keys = {k for k in DEFAULTS if k.startswith("key_")}
    assert keys and keys <= set(SHIPPED)


def test_the_levels_are_explained_as_they_are():
    assert "0 easy, 1 medium, 2 hard, 3 chaotic" in INI
