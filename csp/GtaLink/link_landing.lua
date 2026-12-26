-- After a big jump, AC's suspension can bounce on and on like a slinky (GTA's jumps are far bigger than anything AC's
-- cars are set up for). For a moment after such a landing the app adds a damper at each wheel: a force against that
-- corner's up/down speed. Normal driving, kerbs and small hops never get it, and it's never applied in the air.
local M = {}

M.AIR_SECONDS = 0.25  -- this long with all four wheels off the ground, then down again: a big landing
M.IMPACT_G = 5  -- or a blow this hard along the car's up axis (a drop where the wheels never fully unloaded)
M.FULL_SECONDS = 0.8  -- full damping this long after the landing ...
M.END_SECONDS = 1.2  -- ... then fading out to nothing here
M.K = 6  -- per second: how fast it takes the up/down speed out (about 10% a frame at 60 fps)
M.MAX_SPEED = 5  -- m/s: corner speeds above this are treated as this (no huge forces from a glitch)

function M.new() return { air = 0, since = nil } end

function M.reset(s) s.since, s.air = nil, 0 end

-- One frame: wheelsDown = wheels touching the ground (0..4), upG = the change of the car's velocity along its own up
-- axis this frame, in g. Returns the damping strength for this frame, 0..1.
function M.step(s, dt, wheelsDown, upG)
  if wheelsDown == 0 then
    s.air = s.air + dt
    if s.since then s.since = s.since + dt end
    return 0
  end
  if s.air >= M.AIR_SECONDS or (upG or 0) >= M.IMPACT_G then s.since = 0
  elseif s.since then s.since = s.since + dt end
  s.air = 0
  local t = s.since
  if not t then return 0 end
  if t <= M.FULL_SECONDS then return 1 end
  if t >= M.END_SECONDS then s.since = nil; return 0 end
  return (M.END_SECONDS - t) / (M.END_SECONDS - M.FULL_SECONDS)
end

-- The damper force (newtons, along the car's up axis) for one corner: cornerMass = the car's mass over 4, vUp = that
-- corner's speed along the car's up axis, gain = how strong CSP's pushes turn out.
function M.damperForce(cornerMass, vUp, dt, strength, gain)
  if strength <= 0 or dt <= 0 then return 0 end
  local v = math.max(-M.MAX_SPEED, math.min(M.MAX_SPEED, vUp))
  return -cornerMass * v * (1 - math.exp(-M.K * dt)) / dt * (gain or 1) * strength
end

return M
