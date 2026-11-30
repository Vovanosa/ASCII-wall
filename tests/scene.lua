local path = "dist/scenes/campfire.lua"
local values
local cells
function scene_value(name, default) return values[name] or default end
function clear() cells = {} end
function put(x, y, ch, fg, bg)
  assert(type(fg) == "number")
  x, y = math.floor(x), math.floor(y)
  if 0 <= x and x < COLS and 0 <= y and y < ROWS then
    cells[y * COLS + x] = {ch, fg, bg}
  end
end
function text(x, y, str, fg, bg)
  for _, code in utf8.codes(str) do
    if code ~= 32 then put(x, y, utf8.char(code), fg, bg) end
    x = x + 1
  end
end
function fill(x, y, w, h, ch, fg, bg)
  for j = y, y + h - 1 do
    for i = x, x + w - 1 do put(i, j, ch, fg, bg) end
  end
end
local function count(color)
  local n = 0
  for _, cell in pairs(cells) do if cell[2] == color then n = n + 1 end end
  return n
end
local function begin(settings, w, h)
  values = settings
  COLS, ROWS, VIS_ROWS = w, h + 2, h
  math.randomseed(5)
  dofile(path)
  init()
end
local function sky(moon_phase, coverage, shooting)
  return { moon_phase = moon_phase, cloud_coverage = coverage, shooting_stars = shooting,
           snow_density = 0, stars_density = 0, tree_count = 0, fire_power = 0 }
end
for _, size in ipairs({{24, 16}, {160, 57}, {320, 114}}) do
  local crescent, half, full
  for phase = 0, 3 do
    begin(sky(phase, 0, 0), size[1], size[2])
    update(0, 0.125)
    local pixels = count(0xc6d7f0)
    if phase == 0 then assert(pixels == 0)
    elseif phase == 1 then crescent = pixels
    elseif phase == 2 then half = pixels
    else full = pixels end
  end
  assert(crescent > 0 and half > crescent and full > half)
end
for _, fps in ipairs({8, 15}) do
  begin(sky(3, 0.8, 6), 160, 57)
  local cloudy, meteor = false, false
  for frame = 1, fps * 8 do
    update(frame / fps, 1 / fps)
    cloudy = cloudy or count(0x394961) > 0
    meteor = meteor or count(0xddeaff) > 0
  end
  assert(cloudy and meteor)
end
begin({ fire_speed = 0 }, 160, 57)
for frame = 1, 20 do update(frame / 8, 0.125) end
assert(count(0x70401f) == 0 and count(0x80502d) == 0)

local function upvalue(fn, wanted)
  for i = 1, 80 do
    local name, value = debug.getupvalue(fn, i)
    if name == wanted then return value end
    if not name then break end
  end
  error("Missing scene binding: " .. wanted)
end

begin({}, 160, 57)
update(1, 0.125)
local classic = cells
begin({ moon_phase = 0, cloud_coverage = 0, shooting_stars = 0 }, 160, 57)
update(1, 0.125)
for index, cell in pairs(classic) do
  local current = cells[index]
  assert(current and current[1] == cell[1] and current[2] == cell[2] and current[3] == cell[3])
end
for index in pairs(cells) do assert(classic[index]) end

local mouse_update = upvalue(update, "update_mouse_flakes")
local trees = upvalue(update, "trees")
local ground = upvalue(update, "GY")
local tree = assert(trees[1])
local before = tree.snowRows
assert(before > 0)
local x = tree.x + math.floor(tree.width / 2)
local y = ground - tree.h - 1
update(2, 0.125, { inside = true, down = true, pressed = true, moved = false, x = x, y = y, vx = 0, vy = 0 })
assert(tree.snowRows == before - 1 and upvalue(mouse_update, "mouseGatherSuppressed"))
update(2.125, 0.125)
assert(not upvalue(mouse_update, "mouseGatherSuppressed"))

print("Scene checks passed for sky effects, classic appearance, fire disabled, tree input, and 8/15 FPS")
