-- Tower of Hanoi. Coordinates are projected onto the character grid.
font = { name = "Consolas", size = 10 }
background = 0x101622

local floor, sqrt, min, max = math.floor, math.sqrt, math.min, math.max
local cos, sin, rad, exp = math.cos, math.sin, math.rad, math.exp
local move_time, celebration_time, rest_time = 0.72, 10, 0.65
local spin_coast = 0.42
local peg_x = {-30, 0, 30}
local board_width, board_depth, board_thickness = 48, 15, 3
local stack_step, ring_thickness, aspect, target_height = 3.65, 2.2, 0.48, 19
local palette = {
  0xff7862, 0xffa45c, 0xffd469, 0xbcdf69,
  0x63d4a3, 0x55c4ec, 0x7d93ff, 0xc481f5, 0xed83c6, 0xad6de2,
}

local function solve(moves, rings, from, to, spare)
  if rings == 0 then return end
  solve(moves, rings - 1, from, spare, to)
  moves[#moves + 1] = { from, to }
  solve(moves, rings - 1, spare, to, from)
end

local function new_puzzle(rings)
  local puzzle = {
    rings = rings, pegs = { {}, {}, {} }, moves = {}, index = 1,
    direction = 1, phase = "rest", elapsed = 0,
  }
  for ring = rings, 1, -1 do puzzle.pegs[1][#puzzle.pegs[1] + 1] = ring end
  solve(puzzle.moves, rings, 1, 3, 2)
  return puzzle
end

local function start_move(puzzle)
  local move = puzzle.moves[puzzle.index]
  local from, to = move[1], move[2]
  if puzzle.direction < 0 then from, to = to, from end
  local source, destination = puzzle.pegs[from], puzzle.pegs[to]
  puzzle.flight = {
    from = from, to = to, ring = table.remove(source),
    from_level = #source, to_level = #destination,
  }
  puzzle.phase = "move"
end

local function finish_move(puzzle)
  local flight = puzzle.flight
  local destination = puzzle.pegs[flight.to]
  destination[#destination + 1] = flight.ring
  puzzle.flight = nil
  puzzle.index = puzzle.index + puzzle.direction
  if puzzle.index > #puzzle.moves then
    puzzle.phase = "celebrate"
  elseif puzzle.index < 1 then
    puzzle.index, puzzle.direction, puzzle.phase = 1, 1, "rest"
  else
    start_move(puzzle)
  end
end

local function advance(puzzle, dt, speed)
  while dt > 0 do
    local duration = puzzle.phase == "move" and move_time
      or puzzle.phase == "celebrate" and celebration_time or rest_time
    local rate = puzzle.phase == "move" and (speed or 1) or 1
    local left = (duration - puzzle.elapsed) / rate
    if dt < left then
      puzzle.elapsed = puzzle.elapsed + dt * rate
      return
    end
    dt, puzzle.elapsed = dt - left, 0
    if puzzle.phase == "move" then
      finish_move(puzzle)
    else
      if puzzle.phase == "celebrate" then
        puzzle.index, puzzle.direction = #puzzle.moves, -1
      end
      start_move(puzzle)
    end
  end
end

local function clamp(value, lower, upper) return max(lower, min(upper, value)) end
local function round(value) return floor(value + 0.5) end

local function new_camera()
  return { yaw = 18, pitch = 31, yaw_speed = 0, pitch_speed = 0,
    wheel_speed = 0, wheel_target = 0, wheel_time = 0 }
end

-- Integrate a velocity that approaches its target exponentially. The coast and
-- distance stay consistent when frames arrive at different rates.
local function approach_speed(speed, target, dt, response)
  local blend = 1 - exp(-dt / response)
  return speed + (target - speed) * blend,
    target * dt + (speed - target) * response * blend
end

local function turn_wheel(camera, dt, notches)
  if notches ~= 0 then
    if notches * camera.wheel_target < 0 then camera.wheel_target = 0 end
    camera.wheel_target = camera.wheel_target + notches * 55
    camera.wheel_time = 0.22
  end

  -- Keep driving between successive ticks, then coast once scrolling stops.
  local driven = min(dt, camera.wheel_time)
  local delta
  camera.wheel_speed, delta = approach_speed(camera.wheel_speed, camera.wheel_target, driven, 0.135)
  camera.wheel_time = camera.wheel_time - driven
  if camera.wheel_time == 0 then
    camera.wheel_target = 0
    local coast
    camera.wheel_speed, coast = approach_speed(camera.wheel_speed, 0, dt - driven, spin_coast)
    delta = delta + coast
    if math.abs(camera.wheel_speed) < 0.1 then camera.wheel_speed = 0 end
  end
  return delta
end

local function update_camera(camera, dt, input, scale, columns)
  if dt <= 0 then return end
  if input.pressed then
    camera.drag = input.inside
    camera.past_threshold = false
    if camera.drag then
      camera.drag_x, camera.drag_y = input.press_x, input.press_y
      camera.yaw_speed, camera.pitch_speed = 0, 0
    end
  end

  local yaw_target, pitch_target = 0, 0
  local yaw_response, pitch_response = spin_coast, 0.18
  if camera.drag then
    if input.inside and (input.down or input.released) then
      local dx, dy = input.drag_x - camera.drag_x, input.drag_y - camera.drag_y
      local vertical = dy / aspect
      camera.past_threshold = camera.past_threshold or dx * dx + vertical * vertical >= (0.6 * scale) ^ 2
      if camera.past_threshold then
        yaw_target = -dx * 240 / (columns * dt)
        pitch_target = vertical * 1.3 / (scale * dt)
        camera.drag_x, camera.drag_y = input.drag_x, input.drag_y
      end
      if (yaw_target == 0 and input.down) or yaw_target * camera.yaw_speed < 0 then
        yaw_response = 0.065
      elseif yaw_target ~= 0 then
        yaw_response = 0.135
      end
      if input.down or dx ~= 0 or dy ~= 0 then pitch_response = 0.045 end
      if input.released then camera.drag = false end
    else
      camera.drag = false
      camera.yaw_speed, camera.pitch_speed = 0, 0
    end
  end

  local yaw_delta, pitch_delta
  camera.yaw_speed, yaw_delta = approach_speed(camera.yaw_speed, yaw_target, dt, yaw_response)
  camera.pitch_speed, pitch_delta = approach_speed(camera.pitch_speed, pitch_target, dt, pitch_response)
  local wheel_delta = turn_wheel(camera, dt, input.wheel or 0)
  camera.yaw = (camera.yaw + yaw_delta + wheel_delta) % 360
  local pitch = camera.pitch + pitch_delta
  camera.pitch = clamp(pitch, -90, 90)
  if pitch ~= camera.pitch then camera.pitch_speed = 0 end
  if yaw_target == 0 and math.abs(camera.yaw_speed) < 0.1 then camera.yaw_speed = 0 end
  if pitch_target == 0 and math.abs(camera.pitch_speed) < 0.1 then camera.pitch_speed = 0 end
end

local puzzle, camera
local scale, visible_rows, center_x, center_y, yaw_cos, yaw_sin, pitch_cos, pitch_sin
local function measure()
  visible_rows = VIS_ROWS or ROWS
  scale = min(COLS / 106, visible_rows / 52)
  center_x, center_y = (COLS - 1) / 2, (visible_rows - 1) / 2
end

local function orient()
  local yaw, pitch = rad(camera.yaw), rad(camera.pitch)
  yaw_cos, yaw_sin, pitch_cos, pitch_sin = cos(yaw), sin(yaw), cos(pitch), sin(pitch)
end

-- A small orthographic camera keeps the board centered as it orbits.
local function project(x, height, z)
  local side, depth = x * yaw_cos - z * yaw_sin, x * yaw_sin + z * yaw_cos
  return center_x + side * scale,
    center_y + (depth * pitch_sin - (height - target_height) * pitch_cos) * aspect * scale
end

local function point(x, height, z)
  local col, row = project(x, height, z)
  return {col, row}
end

local function shade(color, factor)
  local r, g, b = color >> 16, (color >> 8) & 255, color & 255
  return (min(255, floor(r * factor)) << 16)
    | (min(255, floor(g * factor)) << 8) | min(255, floor(b * factor))
end

local function span(left, right, y, glyph, fg, bg)
  left, right = max(0, left), min(COLS - 1, right)
  if left <= right and y >= 0 and y < ROWS then
    fill(left, y, right - left + 1, 1, glyph, fg, bg)
  end
end

local function surface(points, fg, bg)
  local top, bottom = ROWS, 0
  for _, point in ipairs(points) do
    top, bottom = min(top, point[2]), max(bottom, point[2])
  end
  for y = max(0, math.ceil(top)), min(ROWS - 1, floor(bottom)) do
    local left, right = COLS, -1
    for i, a in ipairs(points) do
      local b = points[i % #points + 1]
      if a[2] ~= b[2] and y >= min(a[2], b[2]) and y <= max(a[2], b[2]) then
        local x = a[1] + (b[1] - a[1]) * (y - a[2]) / (b[2] - a[2])
        left, right = min(left, x), max(right, x)
      end
    end
    if left <= right then span(round(left), round(right), y, ".", fg, bg) end
  end
end

local function draw_board()
  local left, right, far, near = -board_width, board_width, -board_depth, board_depth
  local x = yaw_sin >= 0 and right or left
  local z = yaw_cos >= 0 and near or far
  surface({ point(x, 0, far), point(x, 0, near),
    point(x, -board_thickness, near), point(x, -board_thickness, far) }, 0x455674, 0x28354e)
  surface({ point(left, 0, z), point(right, 0, z),
    point(right, -board_thickness, z), point(left, -board_thickness, z) }, 0x536887, 0x32435f)
  local underneath = pitch_sin < 0
  local face = underneath and -board_thickness or 0
  surface({ point(left, face, far), point(right, face, far),
    point(right, face, near), point(left, face, near) },
    underneath and 0x455674 or 0x667b9a, underneath and 0x28354e or 0x455975)
end

local function ellipse(x, y, rx, ry, glyph, fg, bg, rim)
  for dy = -ry, ry do
    local width = floor(rx * sqrt(max(0, 1 - (dy / (ry + 0.35)) ^ 2)) + 0.5)
    span(x - width, x + width, y + dy, glyph, fg, bg)
    if rim and width > 1 then
      put(x - width, y + dy, "(", rim, bg)
      put(x + width, y + dy, ")", rim, bg)
    end
  end
end

local function draw_ring(x, height, ring)
  local color = palette[ring]
  local underneath = pitch_sin < 0
  local col, top = project(x, height, 0)
  local _, bottom = project(x, height - ring_thickness, 0)
  local cx, face = round(col), round(underneath and bottom or top)
  local back = round(underneath and top or bottom)
  local radius = 4.3 + min(ring - 1, 7) * 1.18 + max(0, ring - 8) * 0.45
  local width = max(1, round(radius * scale))
  local foreshortening = math.abs(pitch_sin) * aspect
  local depth = round(radius * foreshortening * scale)
  local side = shade(color, 0.44)
  if face ~= back then
    local edge = shade(color, 0.72)
    ellipse(cx, back, width, depth, "=", edge, side)
    for y = min(face, back), max(face, back) do
      span(cx - width, cx + width, y, "=", edge, side)
    end
  end
  ellipse(cx, face, width, depth, "o", color, shade(color, underneath and 0.53 or 0.66),
    shade(color, underneath and 0.88 or 1.28))
  if width >= 3 then
    local hole = max(1, round(1.35 * scale))
    ellipse(cx, face, hole, round(1.35 * foreshortening * scale),
      ".", shade(color, 0.65), shade(color, 0.29))
  end
end

local function level_height(level) return 4 + level * stack_step end

local function draw_shaft(peg, low, high, cap)
  local col, base_row = project(peg_x[peg], low, 0)
  local _, tip_row = project(peg_x[peg], high, 0)
  local x, bottom, top = round(col), round(base_row), round(tip_row)
  fill(x, top, 1, bottom - top + 1, "|", 0xc0cce2, 0x394765)
  if cap then put(x, top, "o", 0xe9efff, 0x394765) end
end

local function draw_peg(peg, flight_height)
  local x, rings = peg_x[peg], puzzle.pegs[peg]
  local height = puzzle.rings > 8 and 44 or 39
  draw_shaft(peg, 0, height, true)
  if #rings == 0 and not flight_height then return end

  -- Draw the shaft behind the rings first, then bring the exposed section
  -- forward from the visible hole to the tip (or to the base from below).
  if pitch_sin < 0 then
    if flight_height then draw_ring(x, flight_height, puzzle.flight.ring) end
    for level = #rings, 1, -1 do draw_ring(x, level_height(level - 1), rings[level]) end
    local face = (#rings > 0 and level_height(0) or flight_height) - ring_thickness
    draw_shaft(peg, 0, min(height, face), face >= height)
  else
    for level, ring in ipairs(rings) do draw_ring(x, level_height(level - 1), ring) end
    local face = #rings > 0 and level_height(#rings - 1) or 0
    if flight_height and flight_height <= height then
      draw_ring(x, flight_height, puzzle.flight.ring)
      face = flight_height
    end
    if face > 0 then draw_shaft(peg, face, height, true) end
    if flight_height and flight_height > height then draw_ring(x, flight_height, puzzle.flight.ring) end
  end
end

local function ease(t) return t * t * (3 - 2 * t) end
local function mix(a, b, t) return a + (b - a) * t end

local function flight_position()
  local f = puzzle.flight
  if not f then return end
  local height = puzzle.rings > 8 and 52 or 47
  local x1, x2 = peg_x[f.from], peg_x[f.to]
  local t = puzzle.elapsed / move_time
  if t < 0.32 then
    return x1, mix(level_height(f.from_level), height, ease(t / 0.32))
  elseif t < 0.68 then
    return mix(x1, x2, ease((t - 0.32) / 0.36)), height
  end
  return x2, mix(height, level_height(f.to_level), ease((t - 0.68) / 0.32))
end

local function draw_stacks()
  -- The pegs form a line, so yaw determines the order in which the stacks overlap.
  local first, last, step = 1, 3, 1
  if yaw_sin < 0 then first, last, step = 3, 1, -1 end
  local flight_x, flight_height = flight_position()
  for peg = first, last, step do
    if flight_x and (flight_x - peg_x[peg]) * yaw_sin < 0 then
      draw_ring(flight_x, flight_height, puzzle.flight.ring)
      flight_x = nil
    end
    if flight_x == peg_x[peg] then
      draw_peg(peg, flight_height)
      flight_x = nil
    else
      draw_peg(peg)
    end
  end
  if flight_x then draw_ring(flight_x, flight_height, puzzle.flight.ring) end
end

local function draw_fireworks()
  if puzzle.phase ~= "celebrate" then return end
  local bursts, lifetime, sparks = 36, 1.6, 24
  local columns, rows = 5, 4
  local interval = (celebration_time - lifetime) / (bursts - 1)
  for burst = 0, bursts - 1 do
    local age = (puzzle.elapsed - burst * interval) / lifetime
    if age >= 0 and age < 1 then
      -- Visit all parts of the desktop and vary the launch point within each area.
      local tile = (burst * 7) % (columns * rows)
      local cx = (tile % columns + 0.3 + 0.4 * ((burst * 11) % 17) / 16) * COLS / columns
      local cy = (tile // columns + 0.3 + 0.4 * ((burst * 7 + 5) % 13) / 12) * visible_rows / rows
      for i = 0, sparks - 1 do
        local angle = i * (2 * math.pi / sparks) + burst * 0.37
        local radius = (8 + ((i * 13 + burst) % 8)) * age * scale
        local x = round(cx + cos(angle) * radius)
        local y = round(cy + sin(angle) * radius * aspect + age * age * 4 * scale)
        if x >= 0 and x < COLS and y >= 0 and y < visible_rows then
          put(x, y, age < 0.53 and "*" or "+",
            shade(palette[(i + 2 * burst) % #palette + 1], 1 - 0.7 * age))
        end
      end
    end
  end
end

local function ring_count() return floor(max(3, min(10, scene_value("rings", 5)))) end

function init()
  camera = new_camera()
  measure()
  orient()
  puzzle = new_puzzle(ring_count())
end

function update(_, dt, input)
  measure()
  if input then
    update_camera(camera, dt, input, scale, COLS)
  end
  orient()
  local rings = ring_count()
  if rings ~= puzzle.rings then puzzle = new_puzzle(rings) end
  advance(puzzle, dt, clamp(scene_value("speed", 100), 50, 500) / 100)
  clear(background)
  draw_fireworks()
  if pitch_sin >= 0 then draw_board() end
  draw_stacks()
  if pitch_sin < 0 then draw_board() end
end

return { new_puzzle = new_puzzle, advance = advance, move_time = move_time,
  celebration_time = celebration_time, rest_time = rest_time,
  new_camera = new_camera, update_camera = update_camera }
