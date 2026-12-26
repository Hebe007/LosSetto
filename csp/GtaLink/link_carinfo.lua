-- The AC car for GTA's car matching: its shown name, brand, class and tags, power, weight and year, from its
-- ui/ui_car.json (decoded by the caller; nil when it has none) with CSP's own name and tags as the fallback.
local M = {}

local function num(v)  -- "195bhp", "1,200kg", "1 200 kg", "1.239kg", 1986 -> numbers; anything else 0
  if type(v) == 'number' then return v end
  if type(v) ~= 'string' then return 0 end
  local t = v:match('%d[%d%s,%.]*')
  if not t then return 0 end
  t = t:gsub('[%s,]', ''):gsub('%.$', '')
  if t:match('^%d%.%d%d%d$') then t = t:gsub('%.', '') end  -- "1.239kg": a dot between thousands
  return tonumber(t:match('^%d+%.?%d*') or '') or 0
end

local function ascii(s, n)  -- printable characters only, at most n
  s = tostring(s or ''):gsub('[^\32-\126]', '_')
  return s:sub(1, n)
end

-- ui: the decoded ui_car.json (or nil); id: the folder; name, tags: CSP's ac.getCarName / ac.getCarTags
function M.fromUi(ui, id, name, tags)
  ui = type(ui) == 'table' and ui or {}
  local list = {}
  if type(ui.class) == 'string' and ui.class ~= '' then list[#list + 1] = ui.class:lower() end
  local src = type(ui.tags) == 'table' and ui.tags or (type(tags) == 'table' and tags or {})
  for _, t in ipairs(src) do
    if type(t) == 'string' and t ~= '' then list[#list + 1] = t:lower() end
  end
  local specs = type(ui.specs) == 'table' and ui.specs or {}
  return {
    title = ascii(type(ui.name) == 'string' and ui.name or name, 48),
    brand = ascii(type(ui.brand) == 'string' and ui.brand or '', 24),
    tags = ascii(table.concat(list, ','), 64),
    bhp = num(specs.bhp),
    kg = num(specs.weight),
    year = math.floor(num(ui.year)),
  }
end

-- s as n uint32 words, 4 characters each, the first in the lowest byte (0-based, like the shared memory arrays)
function M.words(s, n)
  local w = {}
  for i = 0, n - 1 do
    local v = 0
    for b = 3, 0, -1 do v = v * 256 + (s:byte(i * 4 + b + 1) or 0) end
    w[i] = v
  end
  return w
end

return M
