"""csp/GtaLink/link_landing.lua under LuaJIT: extra damping for a moment after a big jump's landing (the suspension
bounced like a slinky), never in normal driving."""
import shutil
import subprocess
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]
DT = 1 / 60

SCRIPT = r"""
package.path = ARGV_DIR .. '/?.lua;' .. package.path
local Land = require('link_landing')
local dt = 1 / 60
local function run(s, seconds, wheels, g)
  local last
  for _ = 1, math.floor(seconds / dt + 0.5) do last = Land.step(s, dt, wheels, g or 0) end
  return last
end
local function p(name, v) print(name, string.format('%.3f', v)) end

-- normal driving: wheels on the ground, bumps and kerbs up to 4 g along the car's up axis
local s = Land.new()
local most = 0
for i = 1, 600 do most = math.max(most, Land.step(s, dt, (i % 50 == 0) and 3 or 4, (i % 7) * 0.6)) end
p('normal', most)

-- a kerb hop: all four wheels off the ground for 0.1 s
s = Land.new()
run(s, 0.1, 0)
p('hop', run(s, 0.5, 4))

-- a big jump: 0.6 s in the air, then down
s = Land.new()
run(s, 0.6, 0)
p('touchdown', Land.step(s, dt, 4, 9))
p('at0.7', run(s, 0.7, 4))
p('at1.0', run(s, 0.3, 4))
p('at1.3', run(s, 0.3, 4))

-- a 5 g blow along the car's up axis counts as a landing too (a drop with the wheels never fully unloaded)
s = Land.new()
run(s, 0.5, 4)
p('drop', Land.step(s, dt, 4, 5.5))

-- bouncing back into the air inside the window: nothing while airborne, the window goes on after
s = Land.new()
run(s, 0.6, 0)
run(s, 0.2, 4)
p('rebound_air', run(s, 0.1, 0))
p('rebound_down', run(s, 0.1, 4))

-- our own moves (teleport, repair) cancel it
s = Land.new()
run(s, 0.6, 0)
run(s, 0.1, 4)
Land.reset(s)
p('reset', run(s, 0.1, 4))

-- the damper: against the corner's up/down speed, about K*dt of it per frame, capped, nothing at strength 0
p('f_up', Land.damperForce(300, 1, dt, 1, 1))
p('f_down', Land.damperForce(300, -1, dt, 1, 1))
p('f_cap', Land.damperForce(300, 40, dt, 1, 1))
p('f_off', Land.damperForce(300, 1, dt, 0, 1))
p('f_gain', Land.damperForce(300, 1, dt, 1, 2))
p('f_half', Land.damperForce(300, 1, dt, 0.5, 1))
"""


@pytest.mark.skipif(shutil.which("luajit") is None, reason="needs luajit")
def test_extra_damping_only_after_a_big_landing():
    out = subprocess.run(["luajit", "-e", f"ARGV_DIR = [[{ROOT / 'csp' / 'GtaLink'}]]", "-e", SCRIPT],
                         capture_output=True, text=True, check=True).stdout.split("\n")
    v = {k: float(x) for k, x in (r.split("\t") for r in out if r)}
    assert v["normal"] == 0  # normal driving never gets it
    assert v["hop"] == 0  # nor does a kerb hop
    assert v["touchdown"] == 1
    assert v["at0.7"] == 1  # full for a moment
    assert 0 < v["at1.0"] < 1  # then fading out
    assert v["at1.3"] == 0  # and gone
    assert v["drop"] == 1
    assert v["rebound_air"] == 0  # never in the air
    assert v["rebound_down"] > 0
    assert v["reset"] == 0
    k = 6
    import math
    full = 300 * 1 * (1 - math.exp(-k * DT)) / DT
    assert v["f_up"] == pytest.approx(-full, rel=1e-3)  # pushes against the motion
    assert v["f_down"] == pytest.approx(full, rel=1e-3)
    assert v["f_cap"] == pytest.approx(-full * 5, rel=1e-3)  # at most as for 5 m/s
    assert v["f_off"] == 0
    assert v["f_gain"] == pytest.approx(-2 * full, rel=1e-3)  # CSP's force strength as learned for the spin
    assert v["f_half"] == pytest.approx(-full / 2, rel=1e-3)
