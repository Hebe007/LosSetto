-- Memory layouts shared with the GTA .asi. Must match common/link_protocol.h field for field
-- (checked by tools/tests/test_layout_match.py). Loaded by GtaLink.lua.
local M = {}

M.STATE_NAME = 'AcTools.CSP.GtaAcLink.State.v1'
M.HITS_NAME = 'AcTools.CSP.GtaAcLink.Hits.v1'
M.CMD_NAME = 'AcTools.CSP.GtaAcLink.Cmd.v1'
M.MAGIC = 0x47544143
M.VERSION = 14

-- Writers: round seq down to even before writing (seq = seq - seq % 2), then seq+1 (odd, writing),
-- data, seq+2 (even, done). A writer that died mid-write leaves seq odd; the next one must not inherit it.

M.LINK_STATE = [[
  uint32_t magic;
  uint32_t version;
  uint32_t seq;
  uint32_t resetCounter;
  float pos[3];
  float fwd[3];
  float up[3];
  float vel[3];
  float angVel[3];
  float wheelSpin[4];
  float steerDeg;
  float rpm;
  float speedKmh;
  float massKg;
  int32_t gear;
  float rideHeight;
  float steerLockDeg;
  float gas;
  float brake;
  uint32_t teleportAck;
  int32_t teleportStatus;
  uint32_t tyresBlown;
  float fuel;
  float maxFuel;
  float rpmLimiter;
  float turboBoost;
  float tyreTempC[4];
  float tyrePsi[4];
  float tyreWear[4];
  uint32_t flags;
  float wheelAngleDeg;
  uint32_t carName[8];
  float surfaceGrip[4];
  uint32_t surfaceTypes;
  uint32_t carTitle[12];
  uint32_t carBrand[6];
  uint32_t carTags[16];
  float carBhp;
  float carKg;
  uint32_t carYear;
]]

M.LINK_CMD = [[
  uint32_t magic;
  uint32_t version;
  uint32_t seq;
  uint32_t teleportId;
  float pos[3];
  float fwd[3];
  uint32_t blowId;
  uint32_t blowMask;
  uint32_t fuelId;
  float fuelAdd;
  uint32_t massId;
  float massFactor;
  uint32_t options;
  float speedCapKmh;
]]

M.HIT_BLOCK = [[
  uint32_t seq;
  uint32_t count;
  float point[48];
  float impulse[48];
]]
M.HIT_RING = 16

-- Builds CSP StructItems from a layout string. Returns (items, keys): `items` goes to ac.writeMemoryMappedFile,
-- `keys[field]` is the struct key to write that field through (mem[keys.pos][0] = ...).
-- CSP 2.11 lays fields out in alphabetical key order, so every key is prefixed with its position
-- (_00_magic, _01_version, ...): alphabetical order and creation order are then both the C order.
function M.items(layout)
  local items, keys, i = {}, {}, 0
  for typ, name, n in layout:gmatch('([%w_]+)%s+([%w_]+)%[?(%d*)%]?;') do
    local item
    if typ == 'float' then item = ac.StructItem.float()
    elseif typ == 'int32_t' then item = ac.StructItem.int32()
    elseif typ == 'uint32_t' then item = ac.StructItem.uint32()
    else error('link_layout: unsupported type ' .. typ) end
    if n ~= '' then item = ac.StructItem.array(item, tonumber(n)) end
    local key = string.format('_%02d_%s', i, name)
    items[key] = item
    keys[name] = key
    i = i + 1
  end
  return items, keys
end

return M
