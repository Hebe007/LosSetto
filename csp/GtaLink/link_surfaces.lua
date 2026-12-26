-- What the ground under a wheel is, for GTA's F7 line: CSP gives the index of the track's surfaces.ini section the
-- wheel is on; that section's KEY (our track's ROAD, GRAVEL, GRASS, ...) and FRICTION say what and how grippy.
-- Codes as LinkState.surfaceTypes (common/link_protocol.h): 0 unknown, 1 road ... 7 ice, 8 other.
local M = {}
M.CODES = {ROAD = 1, KERB = 2, GRASS = 3, GRAVEL = 4, SAND = 5, SNOW = 6, ICE = 7}

-- ini: CSP's ac.INIConfig of the track's surfaces.ini (anything with :get(section, key, default)), or nil.
-- Returns lookup(sectionIndex) -> code, grip (0, 0 when unknown).
function M.reader(ini)
  local cache = {}
  return function(index)
    if not ini or type(index) ~= 'number' or index < 0 then return 0, 0 end
    local c = cache[index]
    if c then return c[1], c[2] end
    local section = string.format('SURFACE_%d', index)
    local okK, key = pcall(function() return ini:get(section, 'KEY', '') end)
    local okF, grip = pcall(function() return ini:get(section, 'FRICTION', 0) end)
    key = (okK and type(key) == 'string') and key or ''
    local code = M.CODES[key] or (key ~= '' and 8 or 0)
    grip = okF and tonumber(grip) or 0
    cache[index] = {code, grip}
    return code, grip
  end
end

return M
