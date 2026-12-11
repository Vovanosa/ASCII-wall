font = { name = "Consolas", size = 14 }
background = 0x060b1b

local abs, sin, cos, sqrt, exp, floor = math.abs, math.sin, math.cos, math.sqrt, math.exp, math.floor
local min, max = math.min, math.max
local tau = 2 * math.pi
local moon, lantern, ribbon = 1, 2, 3
local species = {
  [moon] = {width = 0.78, tint = 0x57dfff, accent = 0x9caaff},
  [lantern] = {width = 0.76, tint = 0x858dff, accent = 0xe9a4ff},
  [ribbon] = {width = 0.65, tint = 0xf18a64, accent = 0xf189db},
}
local strand_profiles = {
  -- Root across the rim, length in bell heights.
  [moon] = {{-0.87, 1.12}, {-0.62, 1.48}, {-0.33, 1.75}, {-0.04, 1.59},
    {0.27, 1.87}, {0.55, 1.35}, {0.83, 1.21}},
  [lantern] = {{-0.76, 0.91}, {-0.36, 1.32}, {0.03, 1.12}, {0.40, 1.22}, {0.79, 0.84}},
  [ribbon] = {{-0.85, 1.65}, {-0.52, 1.99}, {-0.17, 1.76}, {0.21, 2.10}, {0.55, 1.94}, {0.85, 1.51}},
}
local bell_bands = "--=+--==*-=."
local lantern_bands = "~-=--+--=-:"
local rim_glyphs = "=+==*===+~"
local marine_snow = {0x1e3049, 0x2a435e, 0x38536d, 0x456880}
local spark_colors = {0x213953, 0x345975, 0x4e829d, 0x6ab7ce, 0xaaf2ef, 0xe9fffa}
local bloom_color = 0x60ffe1
local bloom_duration = 2.8
local bloom = {time = -math.huge}
local next_bloom
local wakes, wake_count, wake_next, specks, swimmers
local drag_x, drag_y, drag_time, started
local cols, rows, aspect, scale, wake_radius
local horizontal_time, vertical_time, previous_time = 0, 0, 0
local horizontal_speed, vertical_speed = 1, -1
local density, bloom_radius, bloom_particles
local flow_bands, flow_band_size
local wake_capacity = 40

local function round(value)
  return floor(value + 0.5)
end

local function blend(from, to, p)
  local r = (((from >> 16) & 255) * (100 - p) + ((to >> 16) & 255) * p) // 100
  local g = (((from >> 8) & 255) * (100 - p) + ((to >> 8) & 255) * p) // 100
  local b = ((from & 255) * (100 - p) + (to & 255) * p) // 100
  return (r << 16) | (g << 8) | b
end

local function swimmer(kind, phase, speed, size, lane, tint)
  local style = species[kind]
  tint = tint or style.tint
  local ink, lights, strands = {}, {}, {}
  for i = 1, 8 do
    ink[i] = blend(background, tint, 22 + i * 9)
    lights[i] = blend(tint, 0xffffff, i * 11)
    strands[i] = blend(background, blend(tint, style.accent, 27), 10 + i * 10)
  end
  return {
    kind = kind, phase = phase, speed = speed, size = size, lane = lane,
    width_ratio = style.width, ink = ink, lights = lights, strands = strands,
    pearl = blend(tint, style.accent, 72), tint = tint, bend_x = 0, bend_y = 0,
  }
end

local function set_density(value)
  if density == value then return end
  density = value
  bloom_radius = wake_radius * (0.30 + 0.70 * density)
  local sparks = round(25 * density)
  for i = #bloom_particles + 1, sparks do
    local angle = i * 2.39996323
    local distance = 0.37 + 0.67 * ((i * 13) % 25) / 24
    bloom_particles[i] = { x = cos(angle) * distance, y = sin(angle) * distance,
      glint_sin = sin(i * 5.13), glint_cos = cos(i * 5.13) }
  end
  for i = #bloom_particles, sparks + 1, -1 do bloom_particles[i] = nil end
  local count = floor(min(155, cols * rows / 135) * density)
  for i = #specks + 1, count do
    local depth = (i - 1) % #marine_snow + 1
    specks[i] = {
      x = cols * ((i * 0.61803398875) % 1), y = rows * ((i * 0.41421356237) % 1),
      speed = scale * (0.0015 + depth * 0.0009), phase = i * 0.77,
      depth = depth, glyph = depth < 3 and 46 or (i % 7 == 0 and 43 or 58),
    }
  end
  for i = #specks, count + 1, -1 do specks[i] = nil end
end

function init()
  cols, rows = COLS, VIS_ROWS
  aspect = CELL_HEIGHT / CELL_WIDTH
  scale = min(rows, cols / aspect * 1.42)
  wake_radius = max(3, scale * 0.16)
  drag_x, drag_y, drag_time = nil, nil, nil
  wakes, wake_count, wake_next, specks, bloom_particles = {}, 0, 1, {}, {}
  density = nil
  for i = 1, wake_capacity do wakes[i] = {} end
  flow_band_size = max(3, wake_radius * 0.6)
  flow_bands = {}
  for i = 1, floor(rows / flow_band_size) + 1 do flow_bands[i] = {count = 0} end

  -- Back to front. Stagger the lanterns vertically as they pass the moon jelly.
  swimmers = {
    swimmer(lantern, 0.24, 54, 0.106, 0.53, 0xb291ff),
    swimmer(lantern, 0.33, 54, 0.117, 0.67),
    swimmer(lantern, 0.42, 54, 0.103, 0.49, 0xa394ff),
    swimmer(lantern, 0.81, 54, 0.106, 0.42, 0x829aff),
    swimmer(ribbon, 0.70, 62, 0.127, 0.62),
    swimmer(moon, 0.51, 72, 0.164, 0.45),
  }
end

local function add_wake(x, y, dx, dy, t, pulse)
  local wake = wakes[wake_next]
  wake.x, wake.y, wake.dx, wake.dy, wake.time, wake.pulse = x, y, dx, dy, t, pulse
  wake.horizontal_time, wake.vertical_time = horizontal_time, vertical_time
  wake_next = wake_next % wake_capacity + 1
  wake_count = min(wake_count + 1, wake_capacity)
end

local function pointer(t, input)
  if input.inside and input.pressed then
    drag_x, drag_y, drag_time = input.press_x, input.press_y, t
    add_wake(drag_x, drag_y, 0, 0, t, true)
  end
  if not input.inside or not (input.down or input.released) then
    drag_x, drag_y, drag_time = nil, nil, nil
    return
  end
  local x, y = input.drag_x, input.drag_y
  if not drag_x then drag_x, drag_y, drag_time = x, y, t end
  local dx, dy = (x - drag_x) / aspect, y - drag_y
  local distance = sqrt(dx * dx + dy * dy)
  local spacing = max(0.7, wake_radius * 0.18)
  if distance >= spacing then
    local strength = min(wake_radius * 0.42, distance * 0.82)
    local count = min(16, floor(distance / spacing))
    for i = 1, count do
      local f = i / count
      add_wake(drag_x + (x - drag_x) * f, drag_y + dy * f,
        dx / distance * strength, dy / distance * strength, drag_time + (t - drag_time) * f, false)
    end
    drag_x, drag_y, drag_time = x, y, t
  end
  if input.released then drag_x, drag_y, drag_time = nil, nil, nil end
end

local function age_wakes(t)
  while wake_count > 0 do
    local oldest = wakes[(wake_next - wake_count - 1) % wake_capacity + 1]
    if t - oldest.time < 3.2 then break end
    wake_count = wake_count - 1
  end
  if wake_count == 0 then return end
  for _, band in ipairs(flow_bands) do band.count = 0 end
  for n = 1, wake_count do
    local w = wakes[(wake_next - n - 1) % wake_capacity + 1]
    w.age = max(0, t - w.time)
    w.energy = (1 - w.age / 3.2) ^ 2
    if w.pulse then
      w.radius = wake_radius * (0.55 + w.age * 0.42)
      w.center_x = w.x + scale * aspect * 0.005 * (horizontal_time - w.horizontal_time)
      w.center_y = w.y + scale * 0.005 * (vertical_time - w.vertical_time)
    else
      w.radius = wake_radius * (0.70 + w.age * 0.15)
      w.center_x, w.center_y = w.x, w.y
    end
    w.radius2 = w.radius * w.radius
    w.inverse_radius2 = 1 / w.radius2
    local first = max(1, floor((w.center_y - w.radius) / flow_band_size) + 1)
    local last = min(#flow_bands, floor((w.center_y + w.radius) / flow_band_size) + 1)
    for i = first, last do
      local band = flow_bands[i]
      band.count = band.count + 1
      band[band.count] = w
    end
  end
end

local function flow_at(x, y)
  if wake_count == 0 then return 0, 0, 0 end
  local band = flow_bands[max(1, min(#flow_bands, floor(y / flow_band_size) + 1))]
  local fx, fy, light = 0, 0, 0
  for n = 1, band.count do
    local w = band[n]
    local dx, dy = (x - w.center_x) / aspect, y - w.center_y
    local d2 = dx * dx + dy * dy
    if d2 < w.radius2 then
      local distance2 = d2 * w.inverse_radius2
      local f = w.energy * (1 - distance2)
      if w.pulse then
        local ring = max(0, 1 - abs(sqrt(distance2) - 0.72) * 4)
        fx, fy = fx + dx * f * 0.65, fy + dy * f * 0.65
        light = max(light, f * (0.35 + ring))
      else
        local curl = f * (0.16 + w.age * 0.08)
        fx, fy = fx + w.dx * f - dy * curl, fy + w.dy * f + dx * curl
        light = max(light, f * 0.88)
      end
    end
  end
  local limit = wake_radius * 0.62
  return max(-limit, min(limit, fx)) * aspect, max(-limit, min(limit, fy)), light
end

local function paint(x, y, dx, dy, glyph, color)
  if y + dy >= 0 and y + dy < rows then
    put(x + dx, y + dy, glyph, color)
  end
end

local function draw_snow(t)
  for _, p in ipairs(specks) do
    local x = (p.x + horizontal_time * p.speed * aspect * 1.4 + aspect * 1.7 * sin(t * 0.42 + p.phase)) % cols
    local y = (p.y + vertical_time * p.speed + 0.72 * sin(t * 0.19 + p.phase)) % rows
    local fx, fy, light = flow_at(x, y)
    local color = light > 0 and spark_colors[min(6, p.depth + round(light * 5))] or marine_snow[p.depth]
    local xx, yy = round(x + fx), round(y + fy)
    if yy >= 0 and yy < rows then
      put(xx, yy, light > 0.24 and 42 or p.glyph, color)
    end
  end
end

local function draw_bloom(x, y, elapsed, angle_offset, glowing)
  local age = elapsed / bloom_duration
  if age < 0 or age >= 1 then return end

  local energy = min(1, 0.18 + age * 9) * (1 - age) ^ 2
  local radius = bloom_radius * (0.18 + 0.85 * age * (2 - age))
  if glowing then
    local outer = radius * 1.55
    glow_light(x, y, outer * aspect, outer, bloom_color, 0.13 * energy,
      min(outer, max(1, radius * 0.74)) / outer, 0.40 * energy)
  end
  local angle = angle_offset + age * 0.64
  local rx, ry = radius * cos(angle), radius * sin(angle)
  local glint_sin, glint_cos = sin(age * 3.8), cos(age * 3.8)
  for _, particle in ipairs(bloom_particles) do
    local glint = particle.glint_sin * glint_cos + particle.glint_cos * glint_sin
    local light = energy * (0.62 + 0.38 * glint * glint)
    if light > 0.055 then
      local color = spark_colors[1 + min(5, floor(light * 8))]
      local glyph = light > 0.57 and 42 or (light > 0.28 and 43 or 46)
      local px = round(x + (rx * particle.x - ry * particle.y) * aspect)
      local py = round(y + ry * particle.x + rx * particle.y)
      if py >= 0 and py < rows then put(px, py, glyph, color) end
    end
  end
end

local function draw_wakes(glowing)
  for n = wake_count, 1, -1 do
    local w = wakes[(wake_next - n - 1) % wake_capacity + 1]
    if w.pulse then
      draw_bloom(w.center_x, w.center_y, w.age, w.time * 2.4, glowing)
    else
      for i = 1, 5 do
        local angle = i * tau / 5 + w.time * 2.4 + w.age * 0.29
        local radius = w.radius * (0.16 + 0.055 * i)
        local strength = w.energy * min(1, w.age * 8 + 0.46)
        local x = round(w.x + (cos(angle) * radius + w.dx * w.age * 0.49) * aspect)
        local y = round(w.y + sin(angle) * radius + w.dy * w.age * 0.49)
        if y >= 0 and y < rows and (strength > 0.18 or i % 3 == 0) then
          local color = spark_colors[1 + min(5, floor(strength * (i % 4 + 2)))]
          put(x, y, strength > 0.58 and i % 3 == 0 and 43 or 46, color)
        end
      end
    end
  end
end

local function draw_plankton_bloom(t, glowing)
  next_bloom = next_bloom or t + math.random(23, 39)
  if t >= next_bloom then
    bloom.time = t
    bloom.horizontal_time, bloom.vertical_time = horizontal_time, vertical_time
    bloom.x, bloom.y = 0.16 + math.random() * 0.68, 0.21 + math.random() * 0.56
    bloom.angle = math.random() * tau
    next_bloom = t + math.random(42, 76)
  end
  local elapsed = t - bloom.time
  if elapsed < bloom_duration then
    local x = bloom.x * cols + scale * aspect * 0.005 * (horizontal_time - bloom.horizontal_time)
    local y = bloom.y * rows + scale * 0.005 * (vertical_time - bloom.vertical_time)
    draw_bloom(x, y, elapsed, bloom.angle, glowing)
  end
end

local function stroke_glyph(slope, dim)
  if slope < -0.65 then return 47 end
  if slope > 0.65 then return 92 end
  if dim then return 58 end
  return 124
end

local function draw_strands(jelly, x, y, t, width, height, squeeze, tilt)
  local kind = jelly.kind
  local bend_x, bend_y = jelly.bend_x, jelly.bend_y
  local drift = t * (kind == lantern and 1.08 or 0.81) + jelly.phase * 9
  local spread = kind == lantern and 0.24 or 0.34
  for i, profile in ipairs(strand_profiles[kind]) do
    local root, reach = profile[1], profile[2]
    local length = max(2, round(height * reach * (1 - 0.10 * squeeze)
        + max(-height * 0.25, min(height * 0.25, bend_y * 0.42))))
    local anchor = root * width
    local root_y = round(height * 0.11 * (1 - root * root))
    local previous = anchor
    local phase = drift + i * 0.81
    for row = 1, min(length, rows - 1 - y - root_y) do
      local u = row / length
      local wave = 0.16 * sin(drift - 4.2 * u) + 0.09 * sin(phase - 6.5 * u)
      local pos = anchor + u * (width * (wave + tilt * 0.5)
          + u * (root * width * spread + bend_x))
      if row == 1 or (row + i * 2) % 5 < (u < 0.48 and 4 or (u < 0.76 and 3 or 2)) then
        local shade = max(1, 8 - floor(u * 7))
        local glyph = u > 0.70 and 46 or stroke_glyph(pos - previous, u > 0.42 or i % 3 == 0)
        paint(x, y, round(pos), row + root_y, glyph, jelly.strands[shade])
      end
      previous = pos
    end
  end
end

local function draw_bell(jelly, x, y, t, width, height, squeeze, tilt)
  local kind = jelly.kind
  local pattern = kind == lantern and lantern_bands or bell_bands
  local rise = max(2, round(height * (0.96 + 0.12 * squeeze)))
  local beam = sin(t * 0.89 + jelly.phase) * 0.68
  for row = 1, min(rise, y) do
    local v = row / rise
    local dome = sqrt(max(0, 1 - v * v * 0.93))
    if kind == ribbon then dome = dome * (1 - v * 0.34) end
    if kind == lantern then dome = dome * (1 + 0.15 * sin(math.pi * v)) end
    local half = max(1, round(width * dome))
    local shift = round(width * tilt * v * v)
    local band = row % (kind == moon and 3 or 2) ~= 0
    for col = max(-half, -x - shift), min(half, cols - 1 - x - shift) do
      local u = col / half
      local edge = abs(col) == half
      local seam = (u + 1) * 3
      local rib = kind == moon and abs(seam - round(seam)) < 0.10
      local shine = abs(u - beam - v * 0.16) < 0.19
      local glyph, color
      if kind == lantern and rise >= 4 and row == round(rise * 0.42) and abs(u) < 0.28 then
        glyph = col == 0 and 42 or 43
        color = shine and jelly.lights[5] or jelly.pearl
      elseif edge then
        glyph = v > 0.88 and 46 or (col < 0 and 47 or 92)
        color = shine and jelly.lights[5] or jelly.ink[8]
      elseif rib and not band and v < 0.70 then
        glyph = stroke_glyph(-u * v * 1.9)
        color = jelly.ink[6]
      elseif band or (col + row * 3) % 7 == 0 then
        glyph = pattern:byte((col + row * 7) % #pattern + 1)
        color = shine and jelly.lights[3] or jelly.ink[band and 7 or 4]
      end
      if glyph then paint(x, y, shift + col, -row, glyph, color) end
    end
  end
  local half = max(1, round(width))
  for col = max(-half, -x), min(half, cols - 1 - x) do
    local u = col / half
    local curve = round(height * 0.11 * (1 - u * u))
    local glyph = rim_glyphs:byte(col % #rim_glyphs + 1)
    local color = abs(u - beam) < 0.24 and jelly.lights[7] or jelly.lights[3]
    paint(x, y, col, curve, glyph, color)
  end
end

local function swim(jelly, t, dt, glowing)
  local kind = jelly.kind
  local travel = horizontal_time / jelly.speed + jelly.phase
  local pass = floor(travel)
  local leg = travel - pass
  if jelly.pass ~= pass then
    jelly.pass, jelly.vertical_origin = pass, vertical_time
  end
  local proximity = sin(math.pi * leg) ^ 2
  local cycle = t * (kind == moon and 0.23 or (kind == ribbon and 0.30 or 0.46)) + jelly.phase * 7
  local stroke = (cycle % 1) * tau
  local squeeze = ((1 + cos(stroke)) * 0.5) ^ 3
  -- The second harmonic makes the upward stroke quicker than the coast.
  local lift = 0.78 * sin(stroke) + 0.17 * sin(2 * stroke)
  local size = max(2, scale * jelly.size * (0.64 + 0.36 * proximity))
  local height = round(size)
  local width = height * aspect * jelly.width_ratio * (1.0 - 0.14 * squeeze)
  local margin = max(cols * 0.15, aspect * scale * jelly.size * jelly.width_ratio * 1.55)
  local px = cols * 0.5 + (leg - 0.5) * (cols + 2 * margin)
      + aspect * scale * 0.044 * sin(t * 0.26 + jelly.phase * 12)
  local clearance = max(6, scale * jelly.size * 3)
  local py = (rows * (jelly.lane + 0.23 * (vertical_time - jelly.vertical_origin) / jelly.speed) + clearance)
      % (rows + 2 * clearance) - clearance + size * 0.12 * sin(t * 0.22 + jelly.phase * 19)
      - size * (kind == moon and 0.12 or 0.09) * lift
  local x, y = round(px), round(py)
  local fx, fy = flow_at(x, y + height * 0.65)
  local lag = 1 - exp(-dt * 3.4)
  jelly.bend_x = jelly.bend_x + (fx - jelly.bend_x) * lag
  jelly.bend_y = jelly.bend_y + (fy - jelly.bend_y) * lag
  jelly.visible = x + 2 * width >= 0 and x - 2 * width < cols
  if not jelly.visible then return end
  jelly.x, jelly.y, jelly.width, jelly.height, jelly.squeeze = x, y, width, height, squeeze
  jelly.tilt = -0.08 + 0.06 * sin(t * 0.43 + jelly.phase * 24)
  if glowing then
    local halo_width = size * aspect * jelly.width_ratio
    local brightness = 0.18 + 0.055 * squeeze
    if kind == moon then brightness = brightness + 0.035 end
    glow_light(px + halo_width * jelly.tilt * 0.35, py - size * 0.43,
      halo_width * 1.83, size * 1.57, jelly.tint, brightness)
    local sheen = sin(t * 0.89 + jelly.phase)
    glow_light(px + halo_width * (0.40 * sheen + jelly.tilt * 0.18), py - size * 0.20,
      halo_width * 0.91, size * 0.75, jelly.pearl, 0.080 + 0.03 * squeeze)
  end
end

function update(t, dt, input)
  if cols ~= COLS or rows ~= VIS_ROWS or aspect ~= CELL_HEIGHT / CELL_WIDTH then init() end
  -- The host clock is shared with the wallpaper session. Every assignment
  -- starts at the same opening, including when switching from another scene.
  started = started or t
  t = t - started
  local elapsed = max(0, t - previous_time)
  horizontal_time = horizontal_time + horizontal_speed * elapsed
  vertical_time = vertical_time + vertical_speed * elapsed
  previous_time = t
  horizontal_speed = max(-100, min(100, scene_value("horizontal_drift", 50))) * 0.02
  vertical_speed = max(-100, min(100, scene_value("vertical_drift", -25))) * 0.04
  set_density(max(25, min(300, scene_value("plankton_density", 100))) * 0.01)
  pointer(t, input)
  age_wakes(t)
  clear(background)
  local glowing = begin_glow()
  for _, jelly in ipairs(swimmers) do swim(jelly, t, dt, glowing) end
  draw_snow(t)
  for _, jelly in ipairs(swimmers) do
    if jelly.visible then
      draw_strands(jelly, jelly.x, jelly.y, t, jelly.width, jelly.height, jelly.squeeze, jelly.tilt)
      draw_bell(jelly, jelly.x, jelly.y, t, jelly.width, jelly.height, jelly.squeeze, jelly.tilt)
    end
  end
  draw_wakes(glowing)
  draw_plankton_bloom(t, glowing)
end
