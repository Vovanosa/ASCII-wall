local model = dofile("src/discover/hanoi.lua")

local function check_stacks(puzzle)
  local seen, count = {}, 0
  for _, peg in ipairs(puzzle.pegs) do
    for level, ring in ipairs(peg) do
      assert(not seen[ring] and (level == 1 or peg[level - 1] > ring))
      seen[ring], count = true, count + 1
    end
  end
  for ring = 1, puzzle.rings do
    assert(seen[ring] or (puzzle.flight and puzzle.flight.ring == ring), "missing ring " .. ring)
  end
  assert(count == puzzle.rings - (puzzle.flight and 1 or 0))
  if puzzle.flight then
    local move = puzzle.flight
    assert(not seen[move.ring] and move.from ~= move.to)
    local source, destination = puzzle.pegs[move.from], puzzle.pegs[move.to]
    assert(not source[#source] or source[#source] > move.ring)
    assert(not destination[#destination] or destination[#destination] > move.ring)
  end
end

for rings = 3, 10 do
  local puzzle = model.new_puzzle(rings)
  local moves = 2 ^ rings - 1
  assert(#puzzle.moves == moves and #puzzle.pegs[1] == rings)
  model.advance(puzzle, model.rest_time)
  local history = {}
  for i = 1, moves do
    assert(puzzle.phase == "move" and puzzle.direction == 1)
    check_stacks(puzzle)
    history[i] = puzzle.flight
    model.advance(puzzle, model.move_time)
  end
  assert(puzzle.phase == "celebrate" and #puzzle.pegs[3] == rings)
  check_stacks(puzzle)
  model.advance(puzzle, model.celebration_time)
  for i = moves, 1, -1 do
    check_stacks(puzzle)
    local forward, reverse = history[i], puzzle.flight
    assert(puzzle.direction == -1 and forward.ring == reverse.ring and
      forward.from == reverse.to and forward.to == reverse.from)
    model.advance(puzzle, model.move_time)
  end
  assert(puzzle.phase == "rest" and #puzzle.pegs[1] == rings)
  check_stacks(puzzle)
  model.advance(puzzle, model.rest_time)
  assert(puzzle.flight.from == history[1].from and puzzle.flight.to == history[1].to)
end

assert(model.celebration_time == 10)
for _, speed in ipairs({0.5, 5}) do
  local other_speed = speed == 0.5 and 5 or 0.5
  local puzzle = model.new_puzzle(3)
  model.advance(puzzle, model.rest_time / 2, speed)
  assert(puzzle.phase == "rest" and puzzle.elapsed == model.rest_time / 2)
  model.advance(puzzle, model.rest_time / 2, speed)
  local flight = puzzle.flight
  model.advance(puzzle, model.move_time / (2 * speed), speed)
  assert(puzzle.flight == flight and math.abs(puzzle.elapsed - model.move_time / 2) < 1e-8)
  model.advance(puzzle, model.move_time / (2 * other_speed), other_speed)
  assert(puzzle.index == 2 and puzzle.elapsed < 1e-8)
  model.advance(puzzle, 6 * model.move_time / speed + 0.001, speed)
  assert(puzzle.phase == "celebrate")
  model.advance(puzzle, 9.99, speed)
  assert(puzzle.phase == "celebrate" and puzzle.elapsed > 9.98)
  model.advance(puzzle, 0.02, other_speed)
  assert(puzzle.direction == -1 and puzzle.phase == "move")
end

local function aim(camera, dt, input)
  model.update_camera(camera, dt, input, 1, 106)
end

local idle = {}
local camera, second = model.new_camera(), model.new_camera()
aim(camera, 0.02, { wheel = 1 })
local yaw, wheel_speed = camera.yaw, camera.wheel_speed
assert(yaw > 18 and yaw < 19)
aim(camera, 0.08, idle)
assert(camera.yaw > yaw and camera.wheel_speed > wheel_speed)
for _ = 1, 5 do
  wheel_speed = camera.wheel_speed
  aim(camera, 0.18, { wheel = 1 })
  assert(camera.wheel_speed > wheel_speed and camera.pitch == second.pitch)
end
aim(second, 0.04, idle)
assert(second.yaw == 18)
wheel_speed = camera.wheel_speed
aim(camera, 0.22, idle)
assert(camera.wheel_speed < wheel_speed and camera.yaw > yaw)
wheel_speed = camera.wheel_speed
aim(camera, 0.42, idle)
assert(camera.wheel_speed > wheel_speed * 0.3 and camera.wheel_speed < wheel_speed * 0.5)
aim(camera, 4, idle)
assert(camera.wheel_speed == 0)
yaw = camera.yaw
aim(camera, 1, idle)
assert(camera.yaw == yaw)

camera, second = model.new_camera(), model.new_camera()
aim(camera, 0.4, { wheel = -1 })
aim(second, 0.02, { wheel = -1 })
for _ = 1, 19 do aim(second, 0.02, idle) end
assert(math.abs(camera.yaw - second.yaw) < 1e-8 and camera.pitch == second.pitch)

local function gesture(dx, dy, down)
  return { inside = true, down = down, released = not down, pressed = true,
    press_x = 1, press_y = 1, drag_x = 1 + dx, drag_y = 1 + dy }
end

camera = model.new_camera()
aim(camera, 0.025, gesture(50, 5, true))
assert(camera.yaw_speed < -260 and camera.pitch_speed > 180)
camera = model.new_camera()
for _ = 1, 8 do aim(camera, 0.18, { wheel = 1 }) end
assert(camera.wheel_target == 8 * 55 and camera.wheel_speed > 240 and camera.pitch == 31)

camera, second = model.new_camera(), model.new_camera()
aim(camera, 0.05, gesture(0.1, 0, true))
assert(camera.yaw == 18 and camera.pitch == 31)
local drag = gesture(2, 1, true)
aim(camera, 0.05, drag)
drag = gesture(7, 3, true)
aim(second, 0.05, drag)
assert(second.yaw_speed < camera.yaw_speed and camera.yaw_speed < 0 and second.pitch_speed > camera.pitch_speed)
drag.pressed, drag.down, drag.released = false, false, true
yaw = second.yaw
aim(second, 0.1, drag)
assert(second.yaw < yaw and second.pitch > 31)
aim(camera, 0.05, idle)
assert(not camera.drag and camera.yaw_speed == 0 and camera.pitch_speed == 0)

-- A steady swipe ramps up instead of starting with its fastest frame.
for _, dt in ipairs({1 / 8, 1 / 15, 1 / 60}) do
  camera = model.new_camera()
  local drag = gesture(40 * dt, 0, true)
  aim(camera, dt, drag)
  local initial_speed = math.abs(camera.yaw_speed)
  assert(initial_speed > 0 and initial_speed < 60)
  drag.pressed = false
  for _ = 2, math.ceil(0.65 / dt) do
    local previous_speed = math.abs(camera.yaw_speed)
    drag.drag_x = drag.drag_x + 40 * dt
    aim(camera, dt, drag)
    assert(math.abs(camera.yaw_speed) > previous_speed)
  end
  assert(math.abs(camera.yaw_speed) > initial_speed and math.abs(camera.yaw_speed) < 92)
  drag.down, drag.released = false, true
  local previous_speed = math.abs(camera.yaw_speed)
  aim(camera, dt, drag)
  assert(math.abs(camera.yaw_speed) < previous_speed)
  local release_speed = math.abs(camera.yaw_speed)
  aim(camera, 0.42, idle)
  local coast_speed = math.abs(camera.yaw_speed)
  assert(coast_speed > release_speed * 0.3 and coast_speed < release_speed * 0.5)
end

camera = model.new_camera()
drag = gesture(6, 8, false)
drag.inside = false
aim(camera, 0.1, drag)
assert(camera.yaw == 18 and camera.pitch == 31)
drag.inside = true
aim(camera, 0.1, drag)
aim(camera, 0.8, idle)
local yaw_delta = (camera.yaw - 18 + 180) % 360 - 180
assert(yaw_delta < 0 and camera.pitch > 31)
drag = gesture(0, -140, false)
aim(camera, 1.5, drag)
assert(camera.pitch == -90 and camera.pitch_speed == 0)
drag = gesture(0, 140, false)
aim(camera, 1.5, drag)
assert(camera.pitch == 90 and camera.pitch_speed == 0)

local options = { rings = 5, speed = 100 }
local board, stars, calls = false, false, 0
local board_spans, pixels, hidden_sparks
function scene_value(key, default) return options[key] or default end
function clear(color)
  assert(color == background)
  board_spans = {}
  pixels = {}
  hidden_sparks = 0
end
local function is_spark(glyph) return glyph == "*" or glyph == "+" end
local function paint(x, y, glyph, fg)
  if x < 0 or x >= COLS or y < 0 or y >= ROWS then return end
  pixels[y] = pixels[y] or {}
  local previous = pixels[y][x]
  if previous and is_spark(glyph) then
    assert(is_spark(previous.glyph), "a spark should never be drawn over the puzzle")
  elseif previous and is_spark(previous.glyph) then
    hidden_sparks = hidden_sparks + 1
  end
  pixels[y][x] = {glyph = glyph, fg = fg}
end
function put(x, y, glyph, fg)
  assert(math.type(x) == "integer" and math.type(y) == "integer")
  stars = stars or glyph == "*"
  calls = calls + 1
  paint(x, y, glyph, fg)
end
function fill(x, y, width, height, glyph, fg)
  assert(width > 0 and height > 0)
  board = board or glyph == "."
  if glyph == "." then board_spans[#board_spans + 1] = ("%d/%d/%d"):format(x, y, width) end
  calls = calls + 1
  for row = y, y + height - 1 do
    for column = x, x + width - 1 do paint(column, row, glyph, fg) end
  end
end
COLS, ROWS = 106, 43
init()
update(0, 0)
assert(board and calls > 30)
local original_board = table.concat(board_spans, " ")
update(0, 0.1, { wheel = 3 })
assert(table.concat(board_spans, " ") ~= original_board)
init()
update(0, 0.1, { pressed = true, released = true, inside = true,
  press_x = 1, press_y = 1, drag_x = 28, drag_y = 8 })
assert(table.concat(board_spans, " ") ~= original_board)
init()
update(0, model.rest_time + (2 ^ options.rings - 1) * model.move_time + 0.4)
assert(stars)

local function check_celebration(columns, rows, visible_rows)
  COLS, ROWS, VIS_ROWS = columns, rows, visible_rows
  init()
  local start = model.rest_time + (2 ^ options.rings - 1) * model.move_time * 100 / options.speed
  update(0, start + 0.125)
  local areas, peak, occluded = {}, 0, 0
  for _ = 1, 40 do
    local visible = 0
    for y, row in pairs(pixels) do
      for x, cell in pairs(row) do
        if is_spark(cell.glyph) then
          assert(y < visible_rows)
          local column, band = x * 4 // columns, y * 3 // visible_rows
          areas[1 + column + band * 4] = true
          visible = visible + 1
        end
      end
    end
    peak = math.max(peak, visible)
    occluded = occluded + hidden_sparks
    update(0, 0.25)
  end
  for area = 1, 12 do assert(areas[area], "bursts should reach every part of the display") end
  assert(peak > 60 and occluded > 0)
  for _, row in pairs(pixels) do
    for _, cell in pairs(row) do assert(not is_spark(cell.glyph)) end
  end
end
check_celebration(320, 112, 108)
options.speed = 500
check_celebration(112, 164, 160)
VIS_ROWS = nil

options.rings = 10
COLS, ROWS = 40, 20
update(0, 0)
update(0, 0.15)

local function cap_count()
  local count, leftmost, cap_row = 0, COLS
  for y, row in pairs(pixels) do
    for x, cell in pairs(row) do
      if cell.glyph == "o" and cell.fg == 0xe9efff then
        count = count + 1
        if x < leftmost then leftmost, cap_row = x, y end
      end
    end
  end
  return count, leftmost, cap_row
end

local function check_shaft_meets_hole()
  local count, x, tip = cap_count()
  assert(count == 3)
  local y = tip + 1
  while pixels[y] and pixels[y][x] and pixels[y][x].glyph == "|" do y = y + 1 end
  local hole = pixels[y - 1]
  assert(hole[x - 1].glyph == "." and hole[x + 1].glyph == ".", "peg should run continuously into the hole")
  assert(pixels[y][x].glyph ~= "|", "a shaft should not cover the stack below the opening")
end

COLS, ROWS = 212, 104
options.rings, options.speed = 5, 100
init()
update(0, 0)
check_shaft_meets_hole()
update(0, model.rest_time + 0.08)
check_shaft_meets_hole() -- A ring still on the peg during the first lift.

init()
local swing = gesture(0, 240, false)
update(1.5, 1.5, swing)
assert(cap_count() == 3)
for _, row in pairs(pixels) do
  for _, cell in pairs(row) do assert(cell.glyph ~= "|") end
end
swing = gesture(0, -240, false)
update(3, 1.5, swing)
assert(cap_count() == 0)
for _, row in pairs(pixels) do
  for _, cell in pairs(row) do
    assert(cell.glyph == ".", "the platform should hide all puzzle pieces directly underneath")
  end
end
print("Tower of Hanoi checks passed for peg visibility, full camera tilt, 3–10 rings, reverse playback, speed changes, and full-screen background fireworks")
