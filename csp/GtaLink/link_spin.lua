-- A hit's turn: how hard to push for it, and taking back what came out too much. CSP has no "set angular velocity", so
-- it's two opposite pushes at the car's sides, and how long CSP keeps a push up isn't documented. The app used to learn
-- the strength from every hit; in small scrapes the tyres hold the car, so it learned to push 2.7 x, and a real corner
-- hit came out twice as hard as asked (26 Dec: 172 deg/s asked, 336 turned).
local M = {}

M.START = 2.0        -- strength on a new PC
M.LEAST, M.MOST = 1.0, 2.5
M.LEARN_FROM = 1.0   -- rad/s: only from turns this big (the tyres can't hold those)
M.OVER = 1.1         -- more than this x what was asked: the rest is taken back
M.WAIT = 3           -- frames until a push has done its work
M.TRIES = 2

-- the strength to begin with: the one saved last time, within reason
function M.strength(saved)
  if type(saved) ~= 'number' or saved ~= saved then return M.START end
  return math.max(M.LEAST, math.min(M.MOST, saved))
end

-- A push for `want` rad/s has just been given with `strength`, the car turning at `before`.
function M.start(want, before, frame, strength)
  return { want = want, before = before, frame = frame, strength = strength, tries = 0 }
end

-- Every frame after it, yaw = how fast it turns now. Returns the turn to push for now (0 = nothing), with what
-- strength, and the strength learned so far.
function M.step(s, yaw, frame, learned)
  if s.done or frame - s.frame < M.WAIT then return 0, 0, learned end
  local want, got = s.want, yaw - s.before
  if got * want <= 0 or math.abs(got) < 0.05 then s.done = true; return 0, 0, learned end
  if s.tries == 0 then
    if math.abs(want) >= M.LEARN_FROM then
      learned = math.max(M.LEAST, math.min(M.MOST, learned * math.sqrt(want / got)))
    end
    s.with = s.strength * want / got  -- what would have been right for this one
  end
  if math.abs(got) <= M.OVER * math.abs(want) or s.tries >= M.TRIES then s.done = true; return 0, 0, learned end
  s.tries, s.frame = s.tries + 1, frame
  return want - got, s.with, learned
end

return M
