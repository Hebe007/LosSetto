"""csp/GtaLink/link_spin.lua under LuaJIT: how hard to push for a hit's turn, and taking back what came out too much
(26 Dec: "sometimes also it just spins you a lot, a lot": asked for 172 deg/s, the car turned at 336)."""
import shutil
import subprocess
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]

SCRIPT = r"""
package.path = ARGV_DIR .. '/?.lua;' .. package.path
local Spin = require('link_spin')

-- a car that turns `answer` x what a push of strength 1 asks for (nobody documents how long CSP pushes), with tyres
-- that take up to `grip` rad/s of it; one hit, 20 frames
local function hit(want, answer, grip, strength, before)
  local yaw = before or 0
  local function push(by, s)
    local t = by * s * answer
    yaw = yaw + (t > 0 and 1 or -1) * math.max(0, math.abs(t) - grip)
  end
  local s, learned, pushes = Spin.start(want, yaw, 1, strength), strength, 1
  push(want, strength)
  local most = math.abs(yaw - (before or 0))
  for frame = 2, 20 do
    local by, with
    by, with, learned = Spin.step(s, yaw, frame, learned)
    if by ~= 0 then push(by, with); pushes = pushes + 1 end
    if frame > 4 then most = math.max(most, math.abs(yaw - (before or 0))) end
  end
  return yaw - (before or 0), learned, pushes
end
local function p(name, ...) print(name .. '\t' .. table.concat({ ... }, '\t')) end

p('twice', hit(3.0, 1.0, 0, 2.0))          -- twice as much as asked comes out
p('left', hit(-3.0, 1.0, 0, 2.0))
p('turning', hit(2.0, 1.0, 0, 2.0, -1.5))  -- while already turning
p('right', hit(3.0, 0.5, 0, 2.0))          -- as asked: nothing to take back, nothing to learn
p('little', hit(0.4, 1.0, 0.3, 2.0))       -- a scrape: the tyres hold the car
local g = Spin.strength(nil)
p('new', g)
for _ = 1, 200 do local _, l = hit(0.4, 1.0, 0.75, g); g = l end
p('scrapes', g)                            -- hundreds of scrapes teach it nothing
for _ = 1, 50 do local _, l = hit(3.0, 1.0, 0, g); g = l end
p('crashes', g)                            -- crashes do: this one needs 1
for _ = 1, 50 do local _, l = hit(3.0, 0.1, 0, g); g = l end
p('weak', g)
p('saved', Spin.strength(1.4), Spin.strength(9), Spin.strength(0.1), Spin.strength('x'))
"""


@pytest.mark.skipif(shutil.which("luajit") is None, reason="needs luajit")
def test_a_hit_turns_the_car_as_much_as_asked():
    out = subprocess.run(["luajit", "-e", f"ARGV_DIR = [[{ROOT / 'csp' / 'GtaLink'}]]", "-e", SCRIPT],
                         capture_output=True, text=True, check=True).stdout.split("\n")
    v = {r.split("\t")[0]: [float(x) for x in r.split("\t")[1:]] for r in out if r}
    assert v["twice"][0] == pytest.approx(3.0, rel=0.12)
    assert v["left"][0] == pytest.approx(-3.0, rel=0.12)
    assert v["turning"][0] == pytest.approx(2.0, rel=0.12)
    assert v["right"][0] == pytest.approx(3.0)
    assert v["right"][1:] == [2.0, 1]
    assert 0 < v["little"][0] <= 0.55  # a small turn stays a small turn
    assert v["scrapes"] == v["new"]
    assert v["crashes"][0] == pytest.approx(1.0, abs=0.12)
    assert v["weak"][0] == 2.5  # and there's an end to it
    assert v["saved"] == [1.4, 2.5, 1.0, v["new"][0]]
