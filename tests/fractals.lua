local selected, speed = 0, 100
local clears, dots, cells, colors
COLS, VIS_ROWS, CELL_WIDTH, CELL_HEIGHT = 160, 76, 8, 16

function scene_value(key, default)
  if key == "fractal" then return selected end
  if key == "speed" then return speed end
  return default
end

function clear()
  clears, dots, cells, colors = clears + 1, 0, {}, {}
end

function put(x, y, glyph, color)
  assert(x >= 0 and x < COLS and y >= 0 and y < VIS_ROWS)
  local index = y * COLS + x
  local before = cells[index] or 0
  local mask = glyph - 0x2800
  assert((mask & before) == before)
  local added = mask ~ before
  assert(added > 0 and added & (added - 1) == 0)
  dots = dots + 1
  cells[index] = mask
  colors[color] = true
end

dofile("src/discover/fractals.lua")

local function restart(pattern)
  math.randomseed(614, 203)
  selected, speed, clears = pattern, 100, 0
  init()
end

local function has_dots(left, top, right, bottom)
  for y = top, bottom do
    for x = left, right do
      if cells[y * COLS + x] then return true end
    end
  end
  return false
end

local pattern_count = 10
-- Distinct high and low bands for each published pattern, independent of mode replay.
local bands = {
  {0x7797f0, 0xa2e7fb}, {0x55a580, 0xb9eca8}, {0x9b8bea, 0xf3c3e8},
  {0xef9a72, 0xfbe0a5}, {0x83aee3, 0xf2f9ff}, {0xbf7951, 0xe0e98f},
  {0x4ea69d, 0xb4f1de}, {0x65a0c9, 0xe2fcfa}, {0x9e79d3, 0xf3bce9}, {0xae806a, 0xfbd5ae},
}
local function check_bands(pattern)
  local pair = bands[pattern]
  assert(colors[pair[1]] and colors[pair[2]], "missing palette bands for pattern " .. pattern)
end
local palettes = {}
for pattern = 1, pattern_count do
  restart(pattern)
  update(1, 1)
  local first_second = dots
  assert(first_second > 100)
  update(60, 59)
  assert(dots > 4 * first_second and clears == 1)
  check_bands(pattern)
  palettes[pattern] = colors
  if pattern == 1 then
    -- The triangle's center hole spans the middle of the canvas.
    assert(not cells[(VIS_ROWS * 2 // 3) * COLS + COLS // 2])
  elseif pattern == 2 then
    assert(has_dots(74, 60, 83, 73) and not has_dots(53, 60, 62, 73))
  elseif pattern == 3 then
    assert(not cells[(VIS_ROWS // 2) * COLS + COLS // 2])
  elseif pattern == 4 then
    assert(has_dots(24, 35, 54, 59) and has_dots(105, 15, 135, 42))
  elseif pattern == 5 then
    -- The snowflake's outline has two vertical tips and an empty center.
    assert(has_dots(74, 2, 85, 10) and has_dots(74, 65, 85, 73))
    assert(not has_dots(72, 32, 87, 43))
  elseif pattern == 6 then
    -- The tree has a narrow trunk below a canopy that branches to both sides.
    assert(has_dots(78, 60, 81, 64) and not has_dots(30, 60, 70, 64))
    assert(has_dots(16, 10, 48, 36) and has_dots(111, 10, 143, 36))
  elseif pattern == 7 then
    -- Vicsek keeps the center and corners, leaving the edge centers empty.
    assert(has_dots(74, 33, 85, 42) and has_dots(14, 6, 32, 15))
    assert(not has_dots(75, 12, 84, 20))
  elseif pattern == 8 then
    -- Hexaflake has a center, tips on both sides, and gaps between copies.
    assert(has_dots(75, 34, 84, 41))
    assert(has_dots(11, 34, 19, 41) and has_dots(140, 34, 148, 41))
    assert(not has_dots(101, 29, 104, 32))
  elseif pattern == 9 then
    assert(has_dots(24, 22, 44, 54) and has_dots(115, 22, 135, 54))
    assert(not has_dots(73, 40, 86, 52))
  elseif pattern == 10 then
    -- Cantor dust leaves both center strips empty.
    assert(has_dots(14, 5, 37, 17) and has_dots(122, 5, 145, 17))
    assert(has_dots(14, 58, 37, 70) and has_dots(122, 58, 145, 70))
    assert(not has_dots(63, 0, 96, 75) and not has_dots(0, 29, 159, 46))
  end
  speed = 200
  update(67.5, 7.5)
  assert(clears == 1)
  -- Allow roundoff when the point budget is not divisible by the draw time.
  update(68, 0.500001)
  assert(clears == 2 and dots == 0)
  update(69, 1)
  assert(dots > 100, "empty fractal restart")
  for color in pairs(colors) do assert(palettes[pattern][color]) end
end

restart(0)
for drawing = 1, pattern_count + 1 do
  speed = 200
  update(0, 30)
  assert(clears == drawing and dots > 100)
  local pattern = (drawing - 1) % pattern_count + 1
  check_bands(pattern)
  for color in pairs(colors) do assert(palettes[pattern][color]) end
  speed = 1
  update(0, 7)
  assert(clears == drawing)
  update(0, 1)
  assert(clears == drawing + 1 and dots == 0)
end

restart(2)
speed = 1
update(1, 1)
assert(clears == 1 and dots == 2)

restart(1)
update(1, 1)
local expected = cells
restart(1)
update(0.5, 0.5)
local earlier = dots
speed = 200
update(0.75, 0.25)
assert(clears == 1 and dots > earlier)
for index, mask in pairs(expected) do assert(cells[index] == mask) end
for index, mask in pairs(cells) do assert(expected[index] == mask) end

selected = 2
update(0.75, 0)
assert(clears == 2 and dots == 0)
COLS, VIS_ROWS, CELL_WIDTH, CELL_HEIGHT = 68, 112, 7, 17
update(1.75, 1)
assert(clears == 3 and dots > 100)

print("Fractal checks passed for individual and All modes, live speed, fixed waits, and portrait fitting")
