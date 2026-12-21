local frame
COLS, ROWS, CELL_WIDTH, CELL_HEIGHT = 120, 55, 8, 17

function clear(color)
  frame = {}
  for index = 0, COLS * ROWS - 1 do frame[index] = color end
end

function put(x, y, _, _, color)
  if x >= 0 and x < COLS and y >= 0 and y < ROWS then frame[y * COLS + x] = color end
end

function fill(x, y, width, height, glyph, groove, color)
  for row = y, y + height - 1 do
    for col = x, x + width - 1 do put(col, row, glyph, groove, color) end
  end
end

local function head(color)
  return ((color >> 16) & 255) >= 170 and ((color >> 8) & 255) >= 170 and (color & 255) >= 170
end

math.randomseed(867, 532)
dofile("src/discover/neon-grid.lua")
local idle = {}
init()
update(0, 0, idle)
local before, ground, trails, target = {}, 0, 0
for index, color in pairs(frame) do
  if head(color) then before[index] = true end
  if color <= 0x212126 then
    ground = ground + 1
    if index // COLS == 25 and index % COLS == 40 then target = index end
  elseif not head(color) then
    trails = trails + 1
  end
end
assert(next(before) and ground > COLS * ROWS * 0.75 and trails > 0)
assert(target)
update(0, 0, {pressed = true, press_x = target % COLS + 0.5, press_y = target // COLS + 0.5})
assert(head(frame[target]), "click lights up the tile under the pointer")
local moved, faded
for i = 1, 96 do
  update(i / 8, 1 / 8, idle)
  for index, color in pairs(frame) do
    if not before[index] and head(color) then moved = true end
  end
  if frame[target] <= 0x212126 then faded = true end
end
assert(moved and faded, "pulses move and the grid is restored as their trails fade")

local function row_heads(row, from, to)
  local count = 0
  for col = from, to, 2 do
    if head(frame[row * COLS + col]) then count = count + 1 end
  end
  return count
end

local drag_row = 9
local baseline = row_heads(drag_row, 0, COLS - 1)
update(12, 0, {pressed = true, down = true, press_x = 10.5, press_y = drag_row + 0.5,
  drag_x = 10.5, drag_y = drag_row + 0.5})
local drag = {down = true, drag_x = 70.5, drag_y = drag_row + 0.5}
update(12, 0, drag)
local dragged = row_heads(drag_row, 0, COLS - 1)
assert(dragged >= baseline + 10, "drag launches pulses at intervals along the path")
update(12, 0, drag)
assert(row_heads(drag_row, 0, COLS - 1) == dragged, "holding still does not launch more pulses")
update(13, 1, {released = true, drag_x = 95.5, drag_y = drag_row + 0.5})
assert(row_heads(drag_row, 76, 96) >= 4, "release includes the last leg of the drag")

COLS, ROWS = 214, 65
local batches, span, seen = 0, nil, {}
function begin_tile_grid(value)
  span, seen = value, {}
  return true
end
function tile_colors(colors, count)
  if count > 0 then batches = (batches or 0) + 1 end
  assert(count <= 256, "tile uploads reuse a fixed-size batch")
  local width = (COLS + span - 1) // span
  for i = 1, count do
    local index, color = colors[i] >> 24, colors[i] & 0x00ffffff
    assert(index >= 0 and index < width * ROWS, "tile index outside grid")
    assert(not seen[index], "duplicate tile upload in one paint pass")
    seen[index] = true
    local x, y = (index % width) * span, index // width
    for col = x, x + span - 1 do put(col, y, nil, nil, color) end
  end
  return true
end

-- Grid creation uploads the entire ground before the first pulse pass.
local function paint(...)
  seen, batches = {}, 0
  update(...)
end
init()
paint(0, 0, {pressed = true, down = true, press_x = 10, press_y = 8, drag_x = 10, drag_y = 8})
local grid
for i = 1, 20 do
  local name, value = debug.getupvalue(init, i)
  if name == "field" then grid = value break end
end
local function full_repaint()
  -- Exercise the unbatched recovery path without advancing the simulation.
  local saved, batch = frame, grid.paint
  frame, grid.paint, grid.repaint = {}, nil, true
  for i = 1, math.huge do
    local name, finish = debug.getupvalue(init, i)
    assert(name)
    if name == "finish_paint" then finish(); break end
  end
  for index = 0, COLS * ROWS - 1 do
    assert(frame[index] and saved[index] == frame[index], "dirty upload differs from full repaint")
  end
  frame, grid.paint = saved, batch
end
local first_spark = grid.sparks[1]
for i = 1, 60 do
  local x = i % 2 == 0 and 10 or 190
  paint(i / 15, 1 / 15, {down = true, drag_x = x, drag_y = 8})
  assert(batches > 0 and batches <= math.ceil(grid.width * grid.rows / 256),
    "heavy dragging paints each visible tile at most once per frame")
  assert(#grid.sparks == 2 + i * 36 and grid.sparks[1] == first_spark,
    "heavy dragging launches every spaced pulse and preserves earlier ones")
  if i == 1 or i == 30 or i == 60 then full_repaint() end
  if i == 1 then
    local hues = {}
    for _, pulse in ipairs(grid.sparks) do hues[pulse.color] = true end
    local distinct = 0
    for _ in pairs(hues) do distinct = distinct + 1 end
    assert(distinct >= 15, "a long stroke shows the range of the expanded palette")
  end
end
paint(4, 0, {released = true, drag_x = 10, drag_y = 8})
paint(12, 8, idle)
full_repaint()
assert(#grid.sparks == 0, "all drag pulses expire normally")
assert(#grid.recycled > 0 and #grid.recycled <= 96, "expired pulses leave only a small reusable pool")

for _, size in ipairs({{49, 97, 7, 18}, {1, 1, 8, 17}, {120, 55, 8, 17}}) do
  COLS, ROWS, CELL_WIDTH, CELL_HEIGHT = table.unpack(size)
  -- Resize initializes the ground and then paints pulses in a separate pass.
  local initialize = init
  function init() initialize(); seen = {} end
  frame = {}
  paint(15, 3, idle)
  init = initialize
  assert(frame[COLS * ROWS - 1], "the grid fills the resized monitor")
  local heads = 0
  for _, color in pairs(frame) do if head(color) then heads = heads + 1 end end
  assert(heads > 0)
end

print("Neon Grid checks passed for ambient pulses, click and drag, fading, and resized displays")
