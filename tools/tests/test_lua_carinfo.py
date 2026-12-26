"""csp/GtaLink/link_carinfo.lua under LuaJIT: the AC car's ui_car.json (decoded) -> what GTA's car matching gets."""
import shutil
import subprocess
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]

SCRIPT = r"""
package.path = ARGV_DIR .. '/?.lua;' .. package.path
local C = require('link_carinfo')
local function show(i) print(i.title, i.brand, i.tags, string.format('%.0f', i.bhp), string.format('%.0f', i.kg), i.year) end
show(C.fromUi({name = 'BMW M3 E30', brand = 'BMW', class = 'street', tags = {'Drift', 'RWD'},
               specs = {bhp = '195bhp', weight = '1,200kg'}, year = 1986}, 'bmw_m3_e30', 'x', {}))
show(C.fromUi(nil, 'my_mod', 'Mod Car From CSP', {'Race', 'GT3'}))
show(C.fromUi({name = string.rep('A', 100), tags = 'not a table', specs = {bhp = 'n/a'}}, 'id', 'x', nil))
show(C.fromUi({name = 'X', specs = {bhp = '300 bhp', weight = '1 200 kg'}}, 'id', 'x', {}))
show(C.fromUi({name = 'Y', specs = {bhp = '300bhp', weight = '1.239kg'}}, 'id', 'x', {}))
local w = C.words('BMW', 2)
print(w[0], w[1])
"""


@pytest.mark.skipif(shutil.which("luajit") is None, reason="needs luajit")
def test_car_info_from_ui_car_json():
    out = subprocess.run(["luajit", "-e", f"ARGV_DIR = [[{ROOT / 'csp' / 'GtaLink'}]]", "-e", SCRIPT],
                         capture_output=True, text=True, check=True).stdout.split("\n")
    rows = [r.split("\t") for r in out if r]
    assert rows[0] == ["BMW M3 E30", "BMW", "street,drift,rwd", "195", "1200", "1986"]
    assert rows[1] == ["Mod Car From CSP", "", "race,gt3", "0", "0", "0"]  # no ui_car.json: CSP's name and tags
    assert rows[2][0] == "A" * 48 and rows[2][2] == "" and rows[2][3] == "0"
    assert rows[3][3:5] == ["300", "1200"]   # "1 200 kg": a thousands space
    assert rows[4][3:5] == ["300", "1239"]   # "1.239kg": a thousands dot
    assert rows[5] == [str(ord("B") | ord("M") << 8 | ord("W") << 16), "0"]
