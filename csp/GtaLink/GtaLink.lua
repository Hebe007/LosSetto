-- GTA Link: publishes the player's car state into shared memory for the GTA V .asi to read.
-- Layout and names: link_layout.lua (must match common/link_protocol.h).
local L = require('link_layout')

local PLACES = require('places')
local ITEMS, K = L.items(L.LINK_STATE)
local CMD_ITEMS, C = L.items(L.LINK_CMD)
local HIT_ITEMS, H = L.items(L.HIT_BLOCK)
local okHits, hits = pcall(ac.writeMemoryMappedFile, L.HITS_NAME, HIT_ITEMS)
if not okHits then hits = nil end
local okCmd, cmd = pcall(ac.writeMemoryMappedFile, L.CMD_NAME, CMD_ITEMS)
if not okCmd then cmd = nil end
local ok, mem = pcall(ac.writeMemoryMappedFile, L.STATE_NAME, ITEMS)
local status = ok and 'publishing' or ('shared memory failed: ' .. tostring(mem))
if not ok then mem = nil end

-- Seqlock writer: round down to even first (a writer that died mid-write leaves seq odd).
local seq = mem and (mem[K.seq] - mem[K.seq] % 2) or 0
local resets, lastPos, updates = 0, nil, 0
-- Teleports: GTA asks through the command block (F8 in a GTA car); the window's place buttons use the same path.
local lastTeleportId = cmd and cmd[C.teleportId] or 0  -- don't act on a request left from before AC started
local teleportStatus, teleportMsg = 0, ''

local simTime, quietUntil = 0, 0  -- quietUntil: ignore jumps in speed we caused ourselves (teleport, repair)
local keepFuel, keepFuelFrames = nil, 0  -- fuel to put back for a few frames after a move
local keepVel = nil  -- velocity to give back after a reset in place (F9): setCarPosition stops the car

local function teleport(pos, fwd)
  local car = ac.getCar(0)
  keepVel = nil
  if car and car.position:distance(pos) < 20 then  -- a reset where the car is, not a move to another car
    local f = fwd:clone():normalize()
    local v = car.velocity
    local along = v.x * car.look.x + v.y * car.look.y + v.z * car.look.z  -- negative when reversing
    keepVel = vec3(f.x * along, f.y * along, f.z * along)
  end
  if car and car.fuel then keepFuel, keepFuelFrames = car.fuel, 3 end  -- moving the car refills the tank: undo that
  -- setCarPosition's direction is the car's BACK (CSP's own debug app passes -cameraLook): send it reversed
  local ok, err = pcall(physics.setCarPosition, 0, pos, -fwd)
  quietUntil = simTime + 0.5
  teleportMsg = ok and 'moved' or ('teleport refused: ' .. tostring(err))
  return ok
end

-- GTA coordinates (x, y, z, heading) -> AC position and forward vector
local function fromGta(x, y, z, heading)
  local h = math.rad(heading or 0)
  return vec3(x, z + 1, -y), vec3(-math.sin(h), 0, -math.cos(h))
end

local lastBlowId = cmd and cmd[C.blowId] or 0  -- likewise for tyre requests
local lastFuelId = cmd and cmd[C.fuelId] or 0  -- and refuelling at GTA gas stations
local lastMassId = cmd and cmd[C.massId] or 0  -- and the weight of the linked GTA vehicle (optional)
local massMsg = ''

-- The AC car as heavy as the GTA vehicle it's shown as (truck, motorbike...): ballast on top of (or off) its own weight.
local function setWeight(factor)
  local car = ac.getCar(0)
  if not car or not car.mass then return end
  local own = car.mass - (car.ballast or 0)
  local ballast = math.max(-0.6 * own, math.min(2.0 * own, own * (factor - 1)))
  local ok, err = pcall(physics.setCarBallast, 0, ballast)
  massMsg = ok and (math.abs(factor - 1) < 0.01 and '' or string.format('weight x%.2f (%+.0f kg ballast) for the GTA vehicle', factor, ballast))
               or ('weight change refused: ' .. tostring(err))
end
local tyreMsg = ''

-- "Warm tyres" from GTA's F6 menu: keep every tyre at its working temperature
local warmOn, lastWarm = false, -10
local tempsBefore = nil  -- each tyre's temperature when warm tyres was switched on, to put back when it's switched off
-- CSP's ac.Wheel: 0..3 is one wheel (front left, front right, rear left, rear right); several wheels are flags 4, 8,
-- 16, 32 (Front = 12, All = 60). Ours (LinkState.tyresBlown, LinkCommand.blowMask) are bits 1, 2, 4, 8 in that order.
local function cspWheels(mask) return mask * 4 end

local holdOn, holdSince = false, 0  -- GTA's race countdown: the car is held still
local HOLD_MAX_SECONDS = 6

local function keepTyresWarm(car, now)
  if not warmOn or now - lastWarm < 0.5 then return end
  lastWarm = now
  for i = 0, 3 do
    local ok, w = pcall(function() return car.wheels[i] end)
    if ok and w and w.tyreOptimumTemperature and w.tyreOptimumTemperature > 20 and
        (w.tyreCoreTemperature or 0) < w.tyreOptimumTemperature - 5 then
      pcall(physics.setTyresTemperature, 0, i, w.tyreOptimumTemperature)
    end
  end
end

local function handleCommand()
  if not cmd or cmd[C.magic] ~= L.MAGIC or cmd[C.seq] % 2 == 1 then return end
  local want = cmd[C.options] % 2 == 1
  if want ~= warmOn then
    local car = ac.getCar(0)
    if want and car then  -- remember how they were
      tempsBefore = {}
      for i = 0, 3 do
        local ok, t = pcall(function() return car.wheels[i].tyreCoreTemperature end)
        tempsBefore[i] = ok and t or nil
      end
    elseif not want and car then  -- switched off: back to how they were at once, not a slow cool-down
      local okA, air = pcall(function() return ac.getSim().ambientTemperature end)
      for i = 0, 3 do
        local t = tempsBefore and tempsBefore[i] or (okA and air) or 25
        pcall(physics.setTyresTemperature, 0, i, t)
      end
      tempsBefore = nil
    end
  end
  warmOn = want
  -- 2: hold the car still (a race's countdown in GTA), at most a few seconds in case GTA stops talking
  local hold = math.floor(cmd[C.options] / 2) % 2 == 1
  if hold and not holdOn then holdSince = simTime end
  holdOn = hold
  local blowId = cmd[C.blowId]
  if blowId ~= lastBlowId then  -- GTA burst some tyres (spike strip, shots): blow the same ones here
    lastBlowId = blowId
    local mask = cmd[C.blowMask]
    if mask ~= 0 then
      local ok, err = pcall(physics.blowTyres, 0, cspWheels(mask))
      tyreMsg = ok and string.format('GTA burst tyres (mask %d) - "Repair now" fixes them', mask)
                   or ('blowing tyres refused: ' .. tostring(err))
    end
  end
  local fuelId = cmd[C.fuelId]
  if fuelId ~= lastFuelId then  -- refuelling at a GTA pump: add the litres GTA sent, up to a full tank
    lastFuelId = fuelId
    local car = ac.getCar(0)
    if car and car.maxFuel and car.maxFuel > 0 then
      pcall(physics.setCarFuel, 0, math.min(car.maxFuel, (car.fuel or 0) + cmd[C.fuelAdd]))
    end
  end
  local massId = cmd[C.massId]
  if massId ~= lastMassId then
    lastMassId = massId
    setWeight(cmd[C.massFactor] > 0 and cmd[C.massFactor] or 1)
  end
  local id = cmd[C.teleportId]
  if id == lastTeleportId then return end
  local p, f = cmd[C.pos], cmd[C.fwd]
  local pos, fwd = vec3(p[0], p[1], p[2]), vec3(f[0], f[1], f[2])
  lastTeleportId = id
  teleportStatus = teleport(pos, fwd) and 1 or -1
end
local TELEPORT_METERS = 20

local function set3(dst, v) dst[0], dst[1], dst[2] = v.x, v.y, v.z end

-- Height of car.position above the tyre contact patches, along the car's up (0 if CSP exposes neither way).
local rideSource = 'none'
local function along(car, v) return v.x * car.up.x + v.y * car.up.y + v.z * car.up.z end
local function rideHeight(car)
  local ok, h = pcall(function()  -- tyre contact points
    local sum, n = 0, 0
    for i = 0, 3 do
      local c = car.wheels[i].contactPoint
      if c then sum, n = sum + along(car, car.position - c), n + 1 end
    end
    if n > 0 then rideSource = 'contact'; return sum / n end
    return 0
  end)
  if ok and h > 0.05 then return h end
  ok, h = pcall(function()  -- wheel centres plus tyre radius
    local sum, n = 0, 0
    for i = 0, 3 do
      local w = car.wheels[i]
      if w.position and w.tyreRadius then sum, n = sum + along(car, car.position - w.position) + w.tyreRadius, n + 1 end
    end
    if n > 0 then rideSource = 'wheels'; return sum / n end
    return 0
  end)
  if ok and h > 0.05 then return h end
  rideSource = 'none'
  return 0
end

-- Crash damage that AC's damage slider doesn't cover makes the car pull to one side after a hard crash or landing.
-- resetCarState repairs it, so repair shortly after every hard hit (fuel and speed kept), and note what had changed
-- (wheel angles, tyres, body) to learn what the damage was.
local autoRepair, repairMsg, repairs, lastRepair = true, '', 0, -10
local prevVel, impactAt, impactG = nil, nil, 0
local base = nil
local WHEEL = { [0] = 'FL', 'FR', 'RL', 'RR' }
local IMPACT_G = 5  -- a change of velocity this hard (in g, within one frame) counts as a crash or hard landing

local function snapshot(car)
  local ok, s = pcall(function()
    local t = { body = 0 }
    for i = 0, 3 do
      local w = car.wheels[i]
      t[i] = { toe = w.toeIn or 0, camber = w.camber or 0, blown = w.isBlown, susp = w.suspensionDamage or 0,
               flat = w.tyreFlatSpot or 0, radius = w.tyreLoadedRadius or 0 }
    end
    if car.damage then for i = 0, 3 do t.body = t.body + (car.damage[i] or 0) end end
    return t
  end)
  return ok and s or nil
end

local function changes(car)
  local now = snapshot(car)
  if not now or not base then return '' end
  local out = {}
  for i = 0, 3 do
    local a, b = base[i], now[i]
    if b.blown and not a.blown then out[#out + 1] = WHEEL[i] .. ' blown' end
    if b.susp - a.susp > 0.001 then out[#out + 1] = string.format('%s susp %.2f', WHEEL[i], b.susp) end
    if i >= 2 and math.abs(b.toe - a.toe) > 0.2 then out[#out + 1] = string.format('%s toe %+.1f', WHEEL[i], b.toe - a.toe) end
    if math.abs(b.camber - a.camber) > 0.5 then out[#out + 1] = string.format('%s camber %+.1f', WHEEL[i], b.camber - a.camber) end
    if b.flat - a.flat > 0.05 then out[#out + 1] = string.format('%s flat spot %.2f', WHEEL[i], b.flat) end
  end
  if now.body - base.body > 1 then out[#out + 1] = string.format('body %.0f', now.body) end
  return #out > 0 and table.concat(out, ', ') or 'nothing measurable changed'
end

-- A twisted wheel (AC's wheel joints after a hard hit) stays twisted through resetCarState; re-placing the car (what F9
-- does) puts the wheels back. Repair = both, right where the car is, keeping its speed and fuel.
local CAMBER_OFF, TOE_OFF = 12, 5  -- degrees away from the straight car that count as twisted
-- Kerbs and drifts lean the wheels too, but only for a moment and never steadily: a twisted wheel stays at the same
-- angle. So it must stay within STEADY degrees of where it was for HOLD seconds.
local STEADY, HOLD = 2, 1.0
local bentAngle = nil
local bentSince = nil

local function blownMask(car)
  local m = 0
  for i = 0, 3 do
    local ok, b = pcall(function() return car.wheels[i].isBlown end)
    if ok and b then m = m + 2 ^ i end
  end
  return m
end

local function repair(car, why)
  local fuel = car.fuel
  local changed = changes(car)
  local blown = why ~= 'by hand' and blownMask(car) or 0  -- automatic repairs leave blown tyres blown
  local ok, err = pcall(physics.resetCarState, 0, 1)
  if ok and fuel then pcall(physics.setCarFuel, 0, fuel) end
  if ok and blown ~= 0 then pcall(physics.blowTyres, 0, cspWheels(blown)) end
  local f = vec3(car.look.x, 0, car.look.z)
  if f:length() < 1e-3 then f = vec3(0, 0, 1) end
  teleport(car.position:clone(), f:normalize())  -- in place: keeps the speed (see keepVel)
  repairs = repairs + 1
  lastRepair = simTime
  base = nil  -- measure the repaired car again
  bentSince = nil
  repairMsg = ok and string.format('repaired (%s): %s', why, changed) or ('repair refused: ' .. tostring(err))
end

local function twisted(car)
  if not base then return nil end
  local ok, why, which, angle = pcall(function()
    for i = 0, 3 do
      local w = car.wheels[i]
      local dc = (w.camber or 0) - base[i].camber
      if math.abs(dc) > CAMBER_OFF then return string.format('%s camber %+.0f', WHEEL[i], dc), i * 2, dc end
      if i >= 2 then
        local dt = (w.toeIn or 0) - base[i].toe
        if math.abs(dt) > TOE_OFF then return string.format('%s toe %+.0f', WHEEL[i], dt), i * 2 + 1, dt end
      end
    end
  end)
  if not ok then return nil end
  return why, which, angle
end

local function onGround(car)
  local ok, n = pcall(function()
    local n = 0
    for i = 0, 3 do if (car.wheels[i].load or 0) > 50 then n = n + 1 end end
    return n
  end)
  return ok and n >= 3
end

local function watchDamage(car, dt)
  simTime = simTime + dt
  if not base and simTime - lastRepair > 0.5 and onGround(car) then base = snapshot(car) end
  local v = car.velocity
  if prevVel and dt > 0 then
    local g = (v - prevVel):length() / dt / 9.81
    if g > IMPACT_G and simTime > quietUntil then impactAt, impactG = simTime, math.max(g, impactAt and impactG or 0) end
  end
  prevVel = v:clone()
  -- a wheel twisted steadily for HOLD s with the car on the ground: repair (in the air it would snap the car down)
  local why, which, angle
  if autoRepair and simTime - lastRepair > 1 then why, which, angle = twisted(car) end
  if not why or not onGround(car) then bentSince = nil; return end
  if not bentSince or bentAngle.which ~= which or math.abs(angle - bentAngle.angle) > STEADY then
    bentSince, bentAngle = simTime, { which = which, angle = angle }  -- (re)start: not steady yet
  end
  if simTime - bentSince > HOLD then
    local hit = impactAt and simTime - impactAt < 10 and string.format(', hit %.0f g', impactG) or ''
    repair(car, why .. hit)
    impactAt = nil
  end
end

-- GTA traffic and pedestrians hitting the GTA car: the GTA .asi measures how much each hit changed the car's
-- velocity and sends it as an impulse (hits block); here it becomes the same change of the AC car's velocity.
local lastDt = 1 / 60
local hitsSeen = hits and hits[H.count] or 0  -- don't replay hits from before AC started
local hitsApplied, hitMsg = 0, ''

-- Spin from off-centre hits. CSP has no "set angular velocity", so a hit's turn is two opposite pushes at the car's
-- sides (physics.addForce, a couple: no net shove). How long CSP applies such a push isn't documented, so the app
-- measures how much the car actually turned a few frames later: too much is taken back, and it learns how hard to push
-- (link_spin.lua; kept between sessions).
local Spin = require('link_spin')
local okStore, spinStore = pcall(ac.storage, { spinStrength = Spin.START })
if not okStore then spinStore = nil end
-- rad/s: the most one hit may change the car's turning (~340 deg/s, what real T-bone crashes measure; 2.5 until 2 Dec
-- made a 50-70 km/h T-bone turn the car only a quarter)
local MAX_SPIN = 6.0
local spinStrength = Spin.strength(spinStore and spinStore.spinStrength)
local spinCheck, frameNo, lastSpin = nil, 0, ''

local function dot(a, b) return a.x * b.x + a.y * b.y + a.z * b.z end
local function cross(a, b) return vec3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x) end

-- The front wheels' real steering angle (degrees, + = right like car.steer), so GTA's wheels can turn exactly as far:
-- from the wheels' own direction, else the steering wheel over car.ini's steering ratio; nil if neither is known.
local wheelSource, steerRatio = 'none', nil
local function readSteerRatio(car)
  if steerRatio ~= nil then return steerRatio end
  steerRatio = false
  pcall(function()
    local ini = ac.INIConfig.carData(car.index or 0, 'car.ini')
    local r = ini and ini:get('CONTROLS', 'STEER_RATIO', 0)
    if type(r) == 'table' then r = r[1] end
    r = tonumber(r)
    if r and r > 1 then steerRatio = r end
  end)
  return steerRatio
end

local function frontWheelAngle(car)
  local steer = car.steer or 0
  local ok, a = pcall(function()
    local sum, n = 0, 0
    for i = 0, 1 do
      local w = car.wheels[i]
      local l = w.look
      if l == nil and w.transform then l = w.transform.look end
      if l then
        local f, sd = dot(l, car.look), dot(l, car.side)
        if f < 0 then f, sd = -f, -sd end  -- a direction that points backwards
        sum, n = sum + math.atan2(sd, f), n + 1
      end
    end
    if n == 0 then return nil end
    return math.deg(sum / n)  -- left and right toe cancel out
  end)
  if ok and a and math.abs(a) < 70 then
    wheelSource = 'wheels'
    return math.abs(a) * (steer >= 0 and 1 or -1)  -- the side the steering wheel is turned to
  end
  local r = readSteerRatio(car)
  if r then wheelSource = 'steer ratio ' .. r; return steer / r end
  wheelSource = 'none'
  return nil
end
local function yawRate(car) return dot(car.angularVelocity, car.up) end
local function yawInertia(car)
  local s = car.aabbSize
  local w, l = (s and s.x > 0.5) and s.x or 1.8, (s and s.z > 1) and s.z or 4.4
  return ((car.mass and car.mass > 100) and car.mass or 1300) * (w * w + l * l) / 12
end

local function pushTurn(car, turn, strength, dt)  -- turn: change of yaw rate, rad/s
  if dt <= 0 then return false end
  local side, look, up = car.side, car.look, car.up
  local s = dot(cross(side, look), up)  -- which way the couple turns the car
  if math.abs(s) < 0.5 then return false end
  local f = yawInertia(car) * turn / dt * strength / (2 * s)  -- newtons at 1 m either side
  local p = car.position
  pcall(physics.addForce, 0, vec3(p.x + side.x, p.y + side.y, p.z + side.z), false,
        vec3(look.x * f, look.y * f, look.z * f), false)
  pcall(physics.addForce, 0, vec3(p.x - side.x, p.y - side.y, p.z - side.z), false,
        vec3(-look.x * f, -look.y * f, -look.z * f), false)
  return true
end

local function spin(car, angularImpulse, dt)  -- angularImpulse about the car's up axis, N*m*s
  local want = angularImpulse / yawInertia(car)  -- change of yaw rate, rad/s
  want = math.max(-MAX_SPIN, math.min(MAX_SPIN, want))
  if math.abs(want) < 0.02 or not pushTurn(car, want, spinStrength, dt) then return end
  spinCheck = Spin.start(want, yawRate(car), frameNo, spinStrength)
  lastSpin = string.format('spin %+.2f rad/s', want)
end

local function calibrateSpin(car)
  frameNo = frameNo + 1
  if not spinCheck then return end
  local turn, strength, learned = Spin.step(spinCheck, yawRate(car), frameNo, spinStrength)
  if turn ~= 0 then
    pushTurn(car, turn, strength, lastDt)
    lastSpin = string.format('spin %+.2f rad/s, %+.2f taken back', spinCheck.want, turn)
  end
  if learned ~= spinStrength then
    spinStrength = learned
    if spinStore then spinStore.spinStrength = learned end
  end
  if spinCheck.done then spinCheck = nil end
end

-- Big jumps: for a moment after the landing, a damper at each wheel (link_landing.lua) so the suspension settles
-- instead of bouncing like a slinky. Pushes as for the hit spin (physics.addForce); LAND_STRENGTH is about what the hit
-- spin had learned when the landings were tuned.
local LAND_STRENGTH = 2.5
local Land = require('link_landing')
local landing, landPrevVel, calmLandings, settles, settleNow = Land.new(), nil, true, 0, 0

local function wheelsDown(car)
  local ok, n = pcall(function()
    local n = 0
    for i = 0, 3 do if (car.wheels[i].load or 0) > 50 then n = n + 1 end end
    return n
  end)
  return ok and n or 4
end

local function wheelPoint(car, i)  -- where wheel i is (world); from the car's size if CSP doesn't say
  local ok, at = pcall(function() return car.wheels[i].position:clone() end)
  if ok and at then return at end
  local s = car.aabbSize
  local w, l = (s and s.x > 0.5) and s.x or 1.8, (s and s.z > 1) and s.z or 4.4
  local a = (i % 2 == 0 and -0.42 or 0.42) * w
  local b = (i < 2 and 0.32 or -0.32) * l
  local p, side, look = car.position, car.side, car.look
  return vec3(p.x + side.x * a + look.x * b, p.y + side.y * a + look.y * b, p.z + side.z * a + look.z * b)
end

local function calmLanding(car, dt)
  local v, up = car.velocity, car.up
  local upG = (landPrevVel and dt > 0) and math.abs(dot(v - landPrevVel, up)) / dt / 9.81 or 0
  landPrevVel = v:clone()
  if simTime < quietUntil then Land.reset(landing); settleNow = 0; return end  -- our own teleport or repair
  settleNow = Land.step(landing, dt, wheelsDown(car), upG)
  if landing.since == 0 then settles = settles + 1 end
  if not calmLandings or settleNow <= 0 then return end
  local w, p = car.angularVelocity, car.position
  local corner = ((car.mass and car.mass > 100) and car.mass or 1300) / 4
  for i = 0, 3 do
    local at = wheelPoint(car, i)
    local pv = v + cross(w, at - p)  -- that corner's velocity
    local f = Land.damperForce(corner, dot(pv, up), dt, settleNow, LAND_STRENGTH)
    if f ~= 0 then pcall(physics.addForce, 0, at, false, vec3(up.x * f, up.y * f, up.z * f), false) end
  end
end

local function applyHits(car)
  if not hits then return end
  local seq = hits[H.seq]
  if seq % 2 == 1 then return end  -- GTA is writing
  local count = hits[H.count]
  if count < hitsSeen then hitsSeen = count end  -- GTA restarted
  if count - hitsSeen > L.HIT_RING then hitsSeen = count - L.HIT_RING end
  if count == hitsSeen then return end
  local mass = (car.mass and car.mass > 100) and car.mass or 1300
  local dx, dy, dz, turn = 0, 0, 0, 0
  for i = hitsSeen, count - 1 do
    local s = (i % L.HIT_RING) * 3
    local j = vec3(hits[H.impulse][s], hits[H.impulse][s + 1], hits[H.impulse][s + 2])
    dx = dx + j.x / mass
    dy = dy + j.y / mass
    dz = dz + j.z / mass
    -- off-centre: it turns the car too (arm from the car's centre to where it hit)
    local p = car.position
    local r = vec3(hits[H.point][s] - p.x, hits[H.point][s + 1] - p.y, hits[H.point][s + 2] - p.z)
    if r.x * r.x + r.y * r.y + r.z * r.z < 25 then turn = turn + dot(cross(r, j), car.up) end
  end
  if hits[H.seq] ~= seq then return end  -- changed while reading: next frame
  hitsApplied = hitsApplied + (count - hitsSeen)
  hitsSeen = count
  -- GTA's pushes are flat: on a slope part of one points into the road, and AC throws the car up out of it (round
  -- 23: hit head-on going down a hill, the car flew up). That part is left out: the push runs along the road.
  local up = car.up
  local into = dx * up.x + dy * up.y + dz * up.z
  if into < 0 then dx, dy, dz = dx - up.x * into, dy - up.y * into, dz - up.z * into end
  local v = car.velocity
  pcall(physics.setCarVelocity, 0, vec3(v.x + dx, v.y + dy, v.z + dz))
  spin(car, turn, lastDt)
  quietUntil = simTime + 0.3  -- our own change of speed is not a crash for the wheel watch
  hitMsg = string.format('last GTA hit: %.1f m/s', math.sqrt(dx * dx + dy * dy + dz * dz))
end

-- A heavy GTA vehicle (van, truck, bus) shouldn't do sports-car speeds: above its top speed the car is held back
-- like by a governor. A force against the motion; how strongly CSP applies a force over a frame isn't documented,
-- so the part that builds up while it's still too fast (the integral) finds the strength by itself.
local capBuild, capMsg = 0, ''
-- The AC car's folder name for GTA (race best times per car): 4 characters per uint32, first in the lowest byte.
local carNameWords = nil
local function writeCarName()
  if not carNameWords then
    local ok, id = pcall(ac.getCarID, 0)
    if not ok or type(id) ~= 'string' or id == '' then ok, id = pcall(ac.getCarName, 0) end
    id = (ok and type(id) == 'string') and id or ''
    carNameWords = {}
    for w = 0, 7 do
      local v = 0
      for b = 3, 0, -1 do
        local c = id:byte(w * 4 + b + 1) or 0
        v = v * 256 + c
      end
      carNameWords[w] = v
    end
  end
  for w = 0, 7 do mem[K.carName][w] = carNameWords[w] end
end

-- The ground under each wheel for GTA's F7 line: from the track's own surfaces.ini section the wheel is on
-- (link_surfaces.lua); each CSP field read in a pcall (an older CSP may not have it: 0 = unknown).
local Surf = require('link_surfaces')
local surfaceAt = nil
local function writeSurfaces(car)
  if not surfaceAt then
    local ok, ini = pcall(function() return ac.INIConfig.trackData('surfaces.ini') end)
    surfaceAt = Surf.reader(ok and ini or nil)
  end
  local types = 0
  for i = 3, 0, -1 do
    local okI, idx = pcall(function() return car.wheels[i].surfaceSectionIndex end)
    local code, grip = surfaceAt(okI and idx or nil)
    if grip == 0 then  -- no section: CSP's own grip value, if it has one
      local okG, g = pcall(function() return car.wheels[i].surfaceGrip end)
      grip = (okG and type(g) == 'number') and g or 0
    end
    mem[K.surfaceGrip][i] = grip
    types = types * 256 + code
  end
  mem[K.surfaceTypes] = types
end

-- The AC car for GTA's car matching (link_carinfo.lua), read once from its ui_car.json
local CarInfo = require('link_carinfo')
local carInfoWords = nil
local function writeCarInfo()
  if not carInfoWords then
    local okI, id = pcall(ac.getCarID, 0)
    id = (okI and type(id) == 'string') and id or ''
    local okN, name = pcall(ac.getCarName, 0)
    local okT, tags = pcall(ac.getCarTags, 0)
    local ui = nil
    pcall(function()
      local text = io.load(ac.getFolder(ac.FolderID.ContentCars) .. '/' .. id .. '/ui/ui_car.json')
      if text then ui = JSON.parse(text) end
    end)
    local info = CarInfo.fromUi(ui, id, okN and name or id, okT and tags or nil)
    carInfoWords = {title = CarInfo.words(info.title, 12), brand = CarInfo.words(info.brand, 6),
                    tags = CarInfo.words(info.tags, 16), bhp = info.bhp, kg = info.kg, year = info.year}
  end
  for w = 0, 11 do mem[K.carTitle][w] = carInfoWords.title[w] end
  for w = 0, 5 do mem[K.carBrand][w] = carInfoWords.brand[w] end
  for w = 0, 15 do mem[K.carTags][w] = carInfoWords.tags[w] end
  mem[K.carBhp] = carInfoWords.bhp
  mem[K.carKg] = carInfoWords.kg
  mem[K.carYear] = carInfoWords.year
end

local function limitSpeed(car, dt, capKmh)
  if not capKmh or capKmh <= 0 or dt <= 0 then capBuild = 0; capMsg = ''; return end
  capMsg = string.format('top speed %.0f km/h (GTA vehicle)', capKmh)
  local v = car.velocity
  local flat = vec3(v.x, 0, v.z)
  local speed = flat:length()
  local over = speed - capKmh / 3.6
  if over <= 0 then capBuild = math.max(0, capBuild - 2 * dt); return end
  capBuild = math.min(20, capBuild + over * dt)
  local decel = 1.5 * over + capBuild  -- m/s^2
  local f = -(car.mass or 1300) * decel / speed
  pcall(physics.addForce, 0, car.position, false, vec3(flat.x * f, 0, flat.z * f), false)
end

function script.update(dt)
  if not mem then return end
  if keepFuelFrames > 0 then
    keepFuelFrames = keepFuelFrames - 1
    local c = ac.getCar(0)
    if c and keepFuel and c.fuel and math.abs(c.fuel - keepFuel) > 0.05 then pcall(physics.setCarFuel, 0, keepFuel) end
  end
  if keepVel then  -- the frame after a reset in place or a repair: give the car its speed back
    pcall(physics.setCarVelocity, 0, keepVel)
    keepVel = nil
    quietUntil = simTime + 0.5  -- that jump in speed is not a crash
  end
  handleCommand()
  do
    local c = ac.getCar(0)
    local cap = cmd and cmd[C.magic] == L.MAGIC and cmd[C.speedCapKmh] or 0
    if c then limitSpeed(c, dt, cap) end
    if c and holdOn and simTime - holdSince < HOLD_MAX_SECONDS then  -- wait for GO: no creeping off the line
      local v = c.velocity
      pcall(physics.setCarVelocity, 0, vec3(0, math.min(v.y, 0), 0))
    end
  end
  local car = ac.getCar(0)
  if not car then return end
  watchDamage(car, dt)
  keepTyresWarm(car, simTime)
  lastDt = dt
  calibrateSpin(car)
  calmLanding(car, dt)
  applyHits(car)

  local p = car.position
  if lastPos and p:distance(lastPos) > TELEPORT_METERS then resets = resets + 1 end  -- reset / restart / teleport
  lastPos = p:clone()

  mem[K.seq] = seq + 1  -- odd: writing
  mem[K.magic] = L.MAGIC
  mem[K.version] = L.VERSION
  mem[K.resetCounter] = resets
  set3(mem[K.pos], p)
  set3(mem[K.fwd], car.look)
  set3(mem[K.up], car.up)
  set3(mem[K.vel], car.velocity)
  mem[K.angVel][0], mem[K.angVel][1], mem[K.angVel][2] = 0, 0, 0  -- GTA side derives it from successive orientations
  for i = 0, 3 do
    local w = car.wheels and car.wheels[i]
    mem[K.wheelSpin][i] = w and w.angularSpeed or 0
  end
  mem[K.steerDeg] = car.steer or 0
  mem[K.rpm] = car.rpm or 0
  mem[K.speedKmh] = car.speedKmh or 0
  mem[K.massKg] = car.mass or 0
  mem[K.gear] = car.gear or 0
  mem[K.rideHeight] = rideHeight(car)
  local okLock, lock = pcall(function() return car.steerLock end)
  mem[K.steerLockDeg] = (okLock and type(lock) == 'number') and lock or 0
  mem[K.gas] = car.gas or 0
  mem[K.brake] = car.brake or 0
  mem[K.teleportAck] = lastTeleportId
  mem[K.teleportStatus] = teleportStatus
  mem[K.tyresBlown] = blownMask(car)
  -- telemetry and fuel, for GTA's overlay and gas stations
  mem[K.fuel] = car.fuel or 0
  mem[K.maxFuel] = car.maxFuel or 0
  local okL, lim = pcall(function() return car.rpmLimiter end)
  mem[K.rpmLimiter] = (okL and type(lim) == 'number') and lim or 0
  mem[K.turboBoost] = car.turboBoost or 0
  for i = 0, 3 do
    local ok, w = pcall(function() return car.wheels[i] end)
    if ok and w then
      mem[K.tyreTempC][i] = w.tyreCoreTemperature or 0
      mem[K.tyrePsi][i] = w.tyrePressure or 0
      mem[K.tyreWear][i] = w.tyreWear or 0
    end
  end
  local okF, abs, tc = pcall(function() return car.absInAction, car.tractionControlInAction end)
  mem[K.flags] = (okF and abs and 1 or 0) + (okF and tc and 2 or 0)
  mem[K.wheelAngleDeg] = frontWheelAngle(car) or -999
  writeCarName()
  writeCarInfo()
  writeSurfaces(car)
  seq = seq + 2
  mem[K.seq] = seq  -- even: done
  updates = updates + 1
end

function script.windowMain(dt)
  ui.text('GTA Link ' .. status)
  ui.text(string.format('updates: %d   resets: %d', updates, resets))
  if lastPos then ui.text(string.format('pos  %.1f  %.1f  %.1f', lastPos.x, lastPos.y, lastPos.z)) end
  ui.text(string.format('ride height %.2f m (%s)', mem and mem[K.rideHeight] or 0, rideSource))
  ui.text(string.format('front wheels %.1f deg (%s)', mem and mem[K.wheelAngleDeg] or 0, wheelSource))
  if teleportMsg ~= '' then ui.text('last teleport: ' .. teleportMsg) end
  if ui.checkbox('Repair the car automatically after hard crashes and landings', autoRepair) then
    autoRepair = not autoRepair
  end
  if ui.checkbox('Calm the suspension after big jumps', calmLandings) then calmLandings = not calmLandings end
  ui.text(string.format('big landings: %d%s', settles, settleNow > 0 and string.format('   settling (%.0f%%)', settleNow * 100) or ''))
  if ui.button('Repair now') then local car = ac.getCar(0); if car then repair(car, 'by hand') end end
  ui.text(string.format('repairs: %d   %s', repairs, repairMsg))
  ui.text(string.format('GTA hits: %d   %s%s', hitsApplied, hitMsg, hits and '' or '   (hits memory failed)'))
  if tyreMsg ~= '' then ui.text(tyreMsg) end
  if massMsg ~= '' then ui.text(massMsg) end
  if capMsg ~= '' then ui.text(capMsg) end
  if holdOn and simTime - holdSince < HOLD_MAX_SECONDS then ui.text('held still: race countdown in GTA') end
  ui.text(string.format('hit spin: strength %.2f (learns by itself)   %s', spinStrength, lastSpin))
  ui.separator()
  ui.text('Teleport to:')
  for _, place in ipairs(PLACES) do
    if ui.button(place.name) then teleport(fromGta(place.x, place.y, place.z, place.heading)) end
  end
end
