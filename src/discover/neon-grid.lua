font = {name = "Consolas", size = 14}
background = 0x0a0a0e

local floor, max, min = math.floor, math.max, math.min
local random = math.random
local directions = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}}
local hues = {
  0xff7b8d, 0xff995d, 0xffbe66, 0xffe35c, 0xd1ed58, 0x91e875,
  0x52d998, 0x58e6c6, 0x60deed, 0x60baff, 0x7d99ff, 0xa78cff,
  0xc18df4, 0xec82ea, 0xfa72bc, 0xe7c7f1, 0xf3e9d8,
}
local charcoal = {0x17171c, 0x1b1b20, 0x1e1e23, 0x212126}
local tail_size, levels = 30, 14
local fade_time, drag_spacing = 3.2, 2.5
local batch_size, recycled_limit = 256, 96
local hue_stride = #hues * 2
local field

local function blend(from, to, amount)
  local color = 0
  for shift = 0, 16, 8 do
    local low, high = (from >> shift) & 255, (to >> shift) & 255
    color = color | (floor(low + (high - low) * amount + 0.5) << shift)
  end
  return color
end

local function ground_shade(index)
  local x, y = index % field.width, index // field.width
  return ((x * 37 + y * 61 + x * y * 7) ~ (x >> 2) ~ (y >> 1)) % #charcoal + 1
end

local function flush_tiles()
  local paint = field.paint
  if not paint then return end
  if not tile_colors(paint, field.paint_count) then
    field.paint = nil
    field.repaint = true
  end
  field.paint_count = 0
end

local function draw_tile(index, color)
  if field.paint then
    field.paint_count = field.paint_count + 1
    field.paint[field.paint_count] = (index << 24) | color
    if field.paint_count == batch_size then flush_tiles() end
  else
    local left, row = (index % field.width) * field.span, index // field.width
    fill(left, row, field.span - 1, 1, 0x2581, background, color)
    put(left + field.span - 1, row, 0x2595, background, color)
  end
end

local function finish_paint()
  flush_tiles()
  if field.repaint then
    field.repaint = false
    for index = 0, field.width * field.rows - 1 do
      local shade = ground_shade(index)
      local light = field.lights[index]
      draw_tile(index, light and field.palette[shade][light] or charcoal[shade])
    end
  end
end

local function inside(x, y)
  return x >= 0 and x < field.width and y >= 0 and y < field.rows
end

local function straight_distance()
  return random(10, max(12, floor(min(field.width, field.rows) * 0.75)))
end

local function next_hue()
  local order = field.hue_order
  if field.hue_index == 0 then
    for i = 1, #hues do order[i] = i end
    for i = #order, 2, -1 do
      local swap = random(1, i)
      order[i], order[swap] = order[swap], order[i]
    end
    field.hue_index = #order
  end
  local hue = order[field.hue_index]
  field.hue_index = field.hue_index - 1
  return hue
end

local function new_pulse(x, y, direction, life)
  local scale = max(0.65, min(1.7, min(field.width, field.rows) / 40))
  local recycled = field.recycled
  local pulse = recycled[#recycled]
  if pulse then
    recycled[#recycled] = nil
  else
    pulse = {path = {}}
  end
  pulse.x, pulse.y, pulse.direction = x, y, direction
  pulse.length, pulse.color, pulse.speed = random(16, tail_size), next_hue(), random(12, 21) * scale
  pulse.life, pulse.age, pulse.fraction, pulse.steps = life, 0, 0, 0
  pulse.straight = straight_distance()
  pulse.path[1] = y * field.width + x
  return pulse
end

local function advance(pulse)
  local direction = pulse.direction
  local dx, dy = table.unpack(directions[direction])
  local x, y = pulse.x, pulse.y
  local at_edge = not inside(x + dx, y + dy)
  if at_edge or pulse.straight <= 0 then
    local turn = random(0, 1) == 0 and -1 or 1
    for i = 1, 3 do
      local offset = i == 1 and turn or i == 2 and -turn or 2
      local candidate = (direction + offset - 1) % #directions + 1
      local nx, ny = table.unpack(directions[candidate])
      if inside(x + nx, y + ny) then
        pulse.direction, dx, dy = candidate, nx, ny
        break
      end
    end
    pulse.straight = straight_distance()
  end
  if inside(x + dx, y + dy) then pulse.x, pulse.y = x + dx, y + dy end
  pulse.straight = pulse.straight - 1
  pulse.path[pulse.steps % (tail_size + 1) + 1] = pulse.y * field.width + pulse.x
end

local function animate(pulse, dt)
  pulse.age = pulse.age + dt
  pulse.fraction = pulse.fraction + dt * pulse.speed
  while pulse.fraction >= 1 do
    pulse.fraction = pulse.fraction - 1
    pulse.steps = pulse.steps + 1
    advance(pulse)
  end
end

local function prepare_colors()
  local palette = {}
  for shade, ground in ipairs(charcoal) do
    local colors = {}
    for hue_index, hue in ipairs(hues) do
      local head = blend(hue, 0xffffff, 0.60)
      for level = 1, levels do
        local code = level * hue_stride + hue_index
        -- Saturated sections can share the same render color across neighboring tiles.
        local base = level <= 2 and ground or charcoal[2]
        colors[code] = blend(base, hue, level / levels)
        colors[code + #hues] = blend(base, head, level / levels)
      end
    end
    palette[shade] = colors
  end
  return palette
end

function init()
  local span = max(2, floor(CELL_HEIGHT / CELL_WIDTH + 0.5))
  field = {cols = COLS, rows = ROWS, cell_width = CELL_WIDTH, cell_height = CELL_HEIGHT,
    span = span, width = (COLS + span - 1) // span,
    pulses = {}, sparks = {}, spark_peak = 0, recycled = {}, lights = {}, next_lights = {}, paint_count = 0,
    hue_order = {}, hue_index = 0}
  clear(background)
  if field.width == 0 or field.rows == 0 then return end
  if begin_tile_grid and begin_tile_grid(span, background) then field.paint = {} end
  for index = 0, field.width * field.rows - 1 do draw_tile(index, charcoal[ground_shade(index)]) end
  finish_paint()
  field.ambient = min(16, max(5, 4 + floor(math.sqrt(field.width * field.rows) / 14)))
  field.palette = prepare_colors()
  field.tail_levels = {}
  for length = 16, tail_size do
    local tail = {}
    for age = 1, length do tail[age] = levels * 0.84 * (1 - age / (length + 1))^1.5 end
    field.tail_levels[length] = tail
  end
  for _ = 1, field.ambient do
    local pulse = new_pulse(random(0, field.width - 1), random(0, field.rows - 1),
      random(1, #directions), random(6, 12))
    animate(pulse, random() * 1.5)
    field.pulses[#field.pulses + 1] = pulse
  end
end

local function spawn_at_edge()
  local direction = random(1, #directions)
  local x = direction == 1 and 0 or direction == 3 and field.width - 1 or random(0, field.width - 1)
  local y = direction == 2 and 0 or direction == 4 and field.rows - 1 or random(0, field.rows - 1)
  field.pulses[#field.pulses + 1] = new_pulse(x, y, direction, random(6, 12))
end

local function launch_spark(x, y, direction)
  x, y = floor(x), floor(y)
  if not inside(x, y) then return end
  local sparks = field.sparks
  sparks[#sparks + 1] = new_pulse(x, y, direction, random(52, 72) / 10)
end

local function mouse_pulses(input)
  if input.pressed then
    field.drag_x, field.drag_y = input.press_x / field.span, input.press_y
    local direction = random(1, 2)
    launch_spark(field.drag_x, field.drag_y, direction)
    launch_spark(field.drag_x, field.drag_y, direction + 2)
  end
  if field.drag_x and (input.down or input.released) then
    local dx = input.drag_x / field.span - field.drag_x
    local dy = input.drag_y - field.drag_y
    local distance = math.sqrt(dx * dx + dy * dy)
    if distance >= drag_spacing then
      local count = floor(distance / drag_spacing)
      local direction = math.abs(dx) >= math.abs(dy) and 2 or 1
      for i = 1, count do
        local fraction = i * drag_spacing / distance
        launch_spark(field.drag_x + dx * fraction, field.drag_y + dy * fraction,
          field.drag_reverse and direction + 2 or direction)
        field.drag_reverse = not field.drag_reverse
      end
      local covered = count * drag_spacing / distance
      field.drag_x = field.drag_x + dx * covered
      field.drag_y = field.drag_y + dy * covered
    end
  end
  if not input.down then field.drag_x = nil end
end

local function light(lights, index, code)
  -- Brightness sorts before hue, so overlapping trails need only one integer per tile.
  if code > (lights[index] or 0) then lights[index] = code end
end

local function collect_lights(pulses, lights)
  local width = field.width
  for _, pulse in ipairs(pulses) do
    local visibility = max(0, min(1, (pulse.life - pulse.age) / fade_time))
    local hue = pulse.color
    local index = pulse.y * width + pulse.x
    local head = floor(visibility * levels + 0.5)
    if head > 0 then light(lights, index, head * hue_stride + hue + #hues) end
    local halo = floor(visibility * levels * 0.24 + 0.5)
    if halo > 0 then
      local code = halo * hue_stride + hue
      if pulse.x > 0 then light(lights, index - 1, code) end
      if pulse.x < width - 1 then light(lights, index + 1, code) end
      if pulse.y > 0 then light(lights, index - width, code) end
      if pulse.y < field.rows - 1 then light(lights, index + width, code) end
    end
    local tail = field.tail_levels[pulse.length]
    for age = 1, min(pulse.steps, pulse.length) do
      local level = floor(visibility * tail[age] + 0.5)
      if level == 0 then break end
      local tile = pulse.path[(pulse.steps - age) % (tail_size + 1) + 1]
      light(lights, tile, level * hue_stride + hue)
    end
  end
end

local function render_pulses()
  local lights, old_lights = field.next_lights, field.lights
  collect_lights(field.pulses, lights)
  collect_lights(field.sparks, lights)
  for index, value in pairs(lights) do
    if old_lights[index] ~= value then
      draw_tile(index, field.palette[ground_shade(index)][value])
    end
  end
  for index in pairs(old_lights) do
    if not lights[index] then
      draw_tile(index, charcoal[ground_shade(index)])
    end
    old_lights[index] = nil
  end
  field.lights, field.next_lights = lights, old_lights
  finish_paint()
end

local function step_pulses(pulses, dt)
  local recycled = field.recycled
  local kept = 0
  for _, pulse in ipairs(pulses) do
    if pulse.age + dt < pulse.life then
      animate(pulse, dt)
      kept = kept + 1
      pulses[kept] = pulse
    elseif #recycled < recycled_limit then
      recycled[#recycled + 1] = pulse
    end
  end
  for i = #pulses, kept + 1, -1 do pulses[i] = nil end
end

local function release_drag_storage()
  -- The empty spark array and light maps may still have capacity from a long drag.
  field.sparks = {}
  for i = #field.recycled, field.ambient + 1, -1 do field.recycled[i] = nil end
  local lights = {}
  for index, value in pairs(field.lights) do lights[index] = value end
  field.lights, field.next_lights = lights, {}
  collectgarbage("collect")
end

function update(_, dt, input)
  if COLS ~= field.cols or ROWS ~= field.rows or CELL_WIDTH ~= field.cell_width or CELL_HEIGHT ~= field.cell_height then
    init()
  end
  if field.width == 0 or field.rows == 0 then return end
  step_pulses(field.pulses, dt)
  step_pulses(field.sparks, dt)
  while #field.pulses < field.ambient do spawn_at_edge() end
  mouse_pulses(input)
  render_pulses()
  local count = #field.sparks
  if count == 0 then
    if field.spark_peak > recycled_limit then release_drag_storage() end
    field.spark_peak = 0
  else
    field.spark_peak = max(field.spark_peak, count)
  end
end
