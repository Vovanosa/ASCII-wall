local frame, lights, blooms, widest_bloom, moon_x, moon_y, snow
local options = {}
local idle = {}
COLS, VIS_ROWS, CELL_WIDTH, CELL_HEIGHT = 240, 65, 8, 16

function clear()
  frame, lights, blooms, widest_bloom, snow = {}, 0, 0, 0, 0
end

function begin_glow() return true end

function scene_value(key, fallback)
  return options[key] or fallback
end

function glow_light(x, y, width, height, color, strength)
  assert(width > 0 and height > 0 and strength > 0)
  lights = lights + 1
  if color == 0x60ffe1 then
    blooms = blooms + 1
    widest_bloom = math.max(widest_bloom, width)
  elseif color == 0x57dfff then
    moon_x, moon_y = x, y
  end
end

function put(x, y, glyph, color)
  if x < 0 or y < 0 or x >= COLS or y >= VIS_ROWS then return end
  if color == 0x1e3049 or color == 0x2a435e or color == 0x38536d or color == 0x456880 then
    snow = snow + 1
  end
  frame[y * COLS + x] = {glyph, color}
end

local function start()
  dofile("src/discover/deep-sea.lua")
  init()
  update(120, 0, idle)
  assert(next(frame) and lights >= 8)
end

local function changed(a, b)
  local count = 0
  for index, cell in pairs(a) do
    local other = b[index]
    if not other or other[1] ~= cell[1] or other[2] ~= cell[2] then count = count + 1 end
  end
  return count
end

start()
local opening = frame
local left, right, top, bottom = COLS, 0, VIS_ROWS, 0
for index, cell in pairs(opening) do
  local color = cell[2]
  local red, green, blue = color >> 16, (color >> 8) & 255, color & 255
  local glyph = cell[1]
  if (glyph == 47 or glyph == 92 or glyph == 124) and green > 1.65 * red and blue > 40 then
    local x, y = index % COLS, index // COLS
    left, right = math.min(left, x), math.max(right, x)
    top, bottom = math.min(top, y), math.max(bottom, y)
  end
end
assert(right - left > COLS * 0.1 and right - left < COLS * 0.26)
assert(bottom - top > VIS_ROWS * 0.22 and bottom - top < VIS_ROWS * 0.42 and top > VIS_ROWS * 0.18)
update(122, 1 / 15, idle)
local at_two_seconds = frame
assert(changed(opening, at_two_seconds) > 100)
start()
for i = 1, 16 do update(120 + i / 8, 1 / 8, idle) end
assert(changed(frame, at_two_seconds) == 0 and changed(at_two_seconds, frame) == 0)

start()
update(120.4, 0.1, idle)
local before_click = frame
start()
update(120.1, 0.1, {inside = true, pressed = true, press_x = 30, press_y = 25})
update(120.4, 0.1, idle)
assert(blooms == 1 and changed(frame, before_click) > 15)

local function trace(inside)
  start()
  update(120.1, 0.1, {inside = true, pressed = true, down = true,
    press_x = 30, press_y = 25, drag_x = 30, drag_y = 25})
  update(120.2, 0.1, {inside = inside, down = true, drag_x = 120, drag_y = 25})
  return frame
end

local dragged = trace(true)
assert(changed(dragged, trace(false)) > 40)
update(125, 0.1, idle)
local after_wake = frame
start()
update(125, 0.1, idle)
assert(changed(after_wake, frame) == 0 and changed(frame, after_wake) == 0)

start()
update(142, 0.1, idle)
assert(blooms == 0)
update(159, 0.1, idle)
local before_bloom = frame
update(159.35, 0.1, idle)
assert(blooms == 1 and changed(frame, before_bloom) > 10)
update(162, 0.1, idle)
assert(blooms == 0)
update(200, 0.1, idle)
assert(blooms == 0)
update(235, 0.1, idle)
update(235.35, 0.1, idle)
assert(blooms == 1)

start()
local normal_snow = snow
update(133, 0.1, idle)
local rising_y, rightward_x = moon_y, moon_x
options.vertical_drift, options.horizontal_drift = 25, -50
start()
update(133, 0.1, idle)
assert(moon_y > rising_y + 3 and moon_x < rightward_x - 20)
local descending_y, leftward_x = moon_y, moon_x
options.vertical_drift, options.horizontal_drift = 0, 0
update(133, 0, idle)
assert(moon_y == descending_y and moon_x == leftward_x)

options.vertical_drift, options.horizontal_drift = nil, nil
local function bloom_sizes(density)
  options.plankton_density = density
  start()
  local snow_count = snow
  update(120.1, 0.1, {inside = true, pressed = true, press_x = 30, press_y = 25})
  update(120.45, 0.1, idle)
  local click = widest_bloom
  update(159, 0.1, idle)
  update(159.35, 0.1, idle)
  return snow_count, click, widest_bloom
end
local low_snow, low_click, low_auto = bloom_sizes(25)
local high_snow, high_click, high_auto = bloom_sizes(300)
assert(low_snow < normal_snow and high_snow > normal_snow * 2)
assert(low_click > 0 and low_auto > 0 and high_click > low_click * 4 and high_auto > low_auto * 4)
options.plankton_density = 100

COLS, VIS_ROWS, CELL_WIDTH, CELL_HEIGHT = 134, 116, 9, 17
frame, lights, moon_x, moon_y = nil, 0, nil, nil
update(160, 0.1, idle)
assert(frame and next(frame) and lights >= 8 and moon_x and moon_y, "missing fresh portrait draw")
local portrait = frame
local function extent(cells)
  local bottom = 0
  for index in pairs(cells) do bottom = math.max(bottom, index // COLS) end
  return bottom
end
start()
assert(extent(portrait) > 90 and extent(portrait) == extent(frame), "portrait must reach the lower rows")
-- Resize preserves the session clock, so individual swimmers can be at different phases.
local function lower_width(cells)
  local left, right = COLS, 0
  for index in pairs(cells) do
    if index // COLS >= 80 then
      left, right = math.min(left, index % COLS), math.max(right, index % COLS)
    end
  end
  return right - left
end
assert(lower_width(portrait) > COLS * 0.8 and math.abs(lower_width(frame) - lower_width(portrait)) < 12)
print("Deep Sea checks passed for drift direction, plankton density, both blooms, wakes, and portrait resize")

