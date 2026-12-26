"""csp/GtaLink/link_surfaces.lua under LuaJIT with a fake CSP surfaces.ini: the ground under a wheel (its section
index) becomes the code and grip GTA's F7 line shows."""
import shutil
import subprocess
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]

SCRIPT = r"""
package.path = ARGV_DIR .. '/?.lua;' .. package.path
local S = require('link_surfaces')
local sections = {
  SURFACE_0 = {KEY = 'ROAD', FRICTION = 0.99},
  SURFACE_1 = {KEY = 'GRAVEL', FRICTION = 0.72},
  SURFACE_2 = {KEY = 'GRASS', FRICTION = 0.7},
  SURFACE_3 = {KEY = 'SOMETHING', FRICTION = 0.5},
}
local ini = {get = function(self, section, key, default)
  local s = sections[section]
  if s == nil or s[key] == nil then return default end
  return s[key]
end}
local at = S.reader(ini)
for _, i in ipairs({0, 1, 2, 3, 7, -1}) do
  local code, grip = at(i)
  print(i, code, string.format('%.2f', grip))
end
local none = S.reader(nil)
print('noini', none(1))
print('nil', at(nil))
"""


@pytest.mark.skipif(shutil.which("luajit") is None, reason="needs luajit")
def test_wheel_surface_from_the_tracks_own_surfaces_ini():
    out = subprocess.run(["luajit", "-e", f"ARGV_DIR = [[{ROOT / 'csp' / 'GtaLink'}]]", "-e", SCRIPT],
                         capture_output=True, text=True, check=True).stdout.split("\n")
    rows = [r.split("\t") for r in out if r]
    assert rows[0] == ["0", "1", "0.99"]   # ROAD
    assert rows[1] == ["1", "4", "0.72"]   # GRAVEL
    assert rows[2] == ["2", "3", "0.70"]   # GRASS
    assert rows[3] == ["3", "8", "0.50"]   # a key we don't know: other
    assert rows[4] == ["7", "0", "0.00"]   # no such section
    assert rows[5] == ["-1", "0", "0.00"]  # not on the track
    assert rows[6] == ["noini", "0", "0"]
    assert rows[7] == ["nil", "0", "0"]
