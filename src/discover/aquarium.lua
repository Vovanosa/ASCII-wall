font = { name = "Consolas", size = 14 }
background = 0x254652

local abs, exp, floor, max, min = math.abs, math.exp, math.floor, math.max, math.min
local sin, sqrt = math.sin, math.sqrt
local random = math.random
local step = 1 / 30
local food_color = 0xe7bd79
local sand_color = 0xb9a17c
local sand_shadow = 0x9d8665
local cave_dark = 0x192a34
local stone_shades = {
  {0x475b64, 0x7d8b8b},
  {0x596c74, 0xa2aaa6},
  {0x6a8087, 0xb7bfba},
  {0x829497, 0xd0d0bd},
}
local fish_styles = {
  { right = "><>", left = "<><", color = 0x97c6bc, speed = 8, school = true },
  { right = "><>", left = "<><", color = 0xe4b773, speed = 8, school = true },
  { right = "><((o>", left = "<o))><", fin = "  /|", color = 0xe8945c, speed = 6 },
  { right = "><(((o>", left = "<o)))><", fin = "  /|\\", color = 0xcad3aa, speed = 5 },
  { right = "><__o>", left = "<o__><", color = 0xbc9273, speed = 4, bottom = true },
}
local kelp_layout = {
  { x = 0.13, height = 0.77, lean = 6 },
  { x = 0.90, height = 0.71, lean = -6 },
  { x = 0.24, height = 0.57, lean = -4 },
  { x = 0.72, height = 0.59, lean = 4 },
}
local tank

local function clamp(value, lo, hi)
  return max(lo, min(hi, value))
end

local function round(value)
  return floor(value + 0.5)
end

local function add_rock(x, width, height, lean, cave)
  local cells = tank.rockwork
  for level = 0, height - 1 do
    local rise = level / height
    local span = max(1, round(width * sqrt(1 - rise * rise) - rise * width * 0.20))
    local center = x + round(rise * lean)
    local y = tank.floor - 1 - level
    for offset = -span, span do
      local col = center + offset
      local opening = cave and ((col - x) / max(1.4, width * 0.48))^2 + (level / (height * 0.66))^2
      if opening and opening < 1 then
        -- A solid dark recess replaces any fish cells inside the cave mouth.
        local glyph = opening > 0.65 and 46 or 32
        cells[#cells + 1] = {col, y, glyph, 0x42545b, cave_dark}
      else
        local light = 0.9 + rise * 1.8 - offset / span * 0.85
        local shade = stone_shades[clamp(round(light + 1), 1, #stone_shades)]
        local pattern = (col * 5 + level * 3) % 11
        local glyph = 32
        if level == height - 1 then glyph = 95
        elseif offset == -span then glyph = 47
        elseif offset == span then glyph = 92
        elseif pattern < 2 then glyph = 58
        elseif pattern < 5 then glyph = 46 end
        cells[#cells + 1] = {col, y, glyph, shade[2], shade[1]}
      end
    end
  end
  tank.shadows[#tank.shadows + 1] = {x - width, 2 * width + 1}
end

local function add_food(x, y)
  if #tank.food >= 48 then table.remove(tank.food, 1) end
  tank.food[#tank.food + 1] = {
    x = clamp(x, 1, tank.cols - 2), y = clamp(y, 1, tank.floor - 1),
    life = 16, sink = 0.9 + random() * 1.2,
  }
end

local function handle_pointer(input)
  if not input.inside then
    tank.feed_x = nil
    return
  end
  if input.pressed then
    tank.feed_x, tank.feed_y = input.press_x, input.press_y
    if abs(floor(tank.feed_x) - tank.pump_x) <= 2 and
      floor(tank.feed_y) >= tank.pump_y and floor(tank.feed_y) < tank.floor then
      tank.pump_steps = round(1 / step)
    else
      add_food(tank.feed_x, tank.feed_y)
    end
  end
  if tank.feed_x and (input.down or input.released) then
    local dx, dy = input.drag_x - tank.feed_x, input.drag_y - tank.feed_y
    local distance = sqrt(dx * dx + 4 * dy * dy)
    if distance >= 4 then
      local drops = min(12, floor(distance / 4))
      local spacing = max(4, distance / 12)
      for i = 1, drops do
        local fraction = i * spacing / distance
        add_food(tank.feed_x + dx * fraction, tank.feed_y + dy * fraction)
      end
      tank.feed_x = tank.feed_x + dx * drops * spacing / distance
      tank.feed_y = tank.feed_y + dy * drops * spacing / distance
    end
  end
  if not input.down then tank.feed_x = nil end
end

local function seed_fish(count)
  while #tank.fish > count do tank.fish[#tank.fish] = nil end
  while #tank.fish < count do
    local index = #tank.fish + 1
    local slot = (index - 1) % 8
    local style = fish_styles[slot < 5 and slot % 2 + 1 or slot - 2]
    local school = (index - 1) // 8
    local x = style.school and tank.cols * (0.28 + school % 3 * 0.21) or tank.cols * (0.18 + random() * 0.64)
    local y = style.school and tank.floor * (0.33 + school % 2 * 0.22) or tank.floor * (0.23 + random() * 0.52)
    if style.bottom then y = tank.floor - 2 end
    tank.fish[index] = {
      style = style, x = clamp(x + (random() - 0.5) * 11, 3, tank.cols - 4),
      y = clamp(y + (random() - 0.5) * 3, 1, tank.floor - 1),
      vx = style.speed, vy = 0, facing = 1, depth = y, phase = random() * 6.28, school = school,
      direction = random(0, 1) * 2 - 1,
    }
  end
end

function init()
  tank = {
    cols = COLS, rows = VIS_ROWS, floor = max(3, VIS_ROWS - max(2, floor(VIS_ROWS * 0.12))),
    fish = {}, plants = {}, rockwork = {}, shadows = {}, gravel = {}, food = {}, bubbles = {}, crabs = {},
    pump_steps = 0, burst = {}, kelp = {},
    time = 0, pending = 0, next_feed = 18, next_bubble = 0,
  }
  if COLS < 8 or VIS_ROWS < 6 then return end
  tank.pump_x = clamp(round(COLS * 0.83), 3, COLS - 4)
  tank.pump_y = tank.floor - 3
  for i = 1, (COLS >= 32 and #kelp_layout or 2) do
    local plant = kelp_layout[i]
    tank.kelp[i] = { x = round((COLS - 1) * plant.x), phase = i * 1.8,
      height = max(2, round(tank.floor * plant.height)),
      lean = plant.lean * min(1, COLS / 48) }
  end
  local plants = min(18, max(3, COLS // 9))
  for i = 1, plants do
    local x = (i - 0.55 + random() * 0.35) * COLS / plants
    local height = 0.12 + random() * (i % 3 == 0 and 0.39 or 0.22)
    tank.plants[i] = { x = x, height = max(2, floor(height * tank.floor)),
      phase = random() * 6.28, shade = random(1, 3) }
  end
  local width = clamp(round(COLS * 0.09), 2, 18)
  local height = clamp(round(tank.floor * 0.24), 2, 12)
  if COLS >= 18 then
    local left = round(COLS * 0.21)
    add_rock(left - max(2, width // 2), max(2, width // 2), max(2, height // 2), -1)
    add_rock(left + max(2, width // 3), max(2, width // 2), max(2, height * 2 // 3), 2)
    add_rock(round(COLS * 0.74), max(2, width // 3), max(2, height // 3), -1)
  end
  tank.cave_x = round(COLS * 0.55)
  tank.gold = width >= 5 and "oOOOo" or "oOo"
  add_rock(tank.cave_x, width, height, -2, true)
  for i = 1, min(430, COLS * (VIS_ROWS - tank.floor) // 3) do
    tank.gravel[i] = { random(0, COLS - 1), random(tank.floor, VIS_ROWS - 1),
      random(1, 3), random(1, 3) }
  end
  local crab_count = clamp(COLS // 27, 1, 3)
  local territory = COLS / crab_count
  for i = 1, crab_count do
    local left, right = (i - 1) * territory + 3, i * territory - 4
    tank.crabs[i] = { x = left + (right - left) * 0.35, left = left, right = right,
      speed = 2.8 + i * 0.4, facing = i % 2 == 0 and -1 or 1, hide_until = 0 }
  end
end

local function fish_target(fish, index)
  local x, y = fish.x, fish.y
  local best, range = nil, 25 * 25
  for _, pellet in ipairs(tank.food) do
    local dx, dy = pellet.x - x, pellet.y - y
    local distance = dx * dx + 4 * dy * dy
    if pellet.life > 0 and distance < range then
      best, range = pellet, distance
    end
  end
  if best then
    if range < 1.8 then best.life = 0 end
    -- Aim a little below a falling pellet so the fish closes the gap as it sinks.
    local lead = min(0.45, sqrt(range) * 0.04)
    return best.x, best.y + best.sink * lead, true
  end
  if fish.style.school then
    local angle = tank.time * 0.11 + fish.school * 2.4
    return tank.cols * (0.5 + 0.34 * sin(angle)) + (index % 8 - 2) * 3.2,
      tank.floor * (0.43 + 0.20 * sin(angle * 2)) + sin(fish.phase + tank.time * 0.8) * 3
  end
  if x < 5 then fish.direction = 1 end
  if x > tank.cols - 6 then fish.direction = -1 end
  return x + fish.direction * 12, fish.depth + sin(tank.time * 0.43 + fish.phase) * 2
end

local function swim(fish, index)
  local tx, ty, feeding = fish_target(fish, index)
  tx = clamp(tx, 2, tank.cols - 3)
  ty = clamp(ty, 1, tank.floor - 1)
  local speed = fish.style.speed * (feeding and 2.2 or 1)
  local vertical_speed = speed * (feeding and 0.70 or 0.48)
  local vx = clamp((tx - fish.x) * (feeding and 2.4 or 1.6), -speed, speed)
  local vy = clamp((ty - fish.y) * (feeding and 3.2 or 1.7), -vertical_speed, vertical_speed)
  local steer = 1 - exp(-step * (feeding and 7 or 4))
  fish.vx = fish.vx + (vx - fish.vx) * steer
  fish.vy = fish.vy + (vy - fish.vy) * steer
  fish.x = clamp(fish.x + fish.vx * step, 2, tank.cols - 3)
  fish.y = clamp(fish.y + fish.vy * step, 1, tank.floor - 1)
  if abs(fish.vx) > 0.65 then fish.facing = fish.vx > 0 and 1 or -1 end
end

local function move_crabs()
  for _, crab in ipairs(tank.crabs) do
    for _, fish in ipairs(tank.fish) do
      if fish.y >= tank.floor - 4 and abs(fish.x - crab.x) <= 7 then
        crab.hide_until = tank.time + 0.65
        break
      end
    end
    if tank.time >= crab.hide_until then
      crab.x = clamp(crab.x + crab.facing * crab.speed * step, crab.left, crab.right)
      if crab.x == crab.left then crab.facing = 1 end
      if crab.x == crab.right then crab.facing = -1 end
    end
  end
end

local function move_pump_burst()
  local bubbles = tank.burst
  for i = #bubbles, 1, -1 do
    local bubble = bubbles[i]
    bubble.x = bubble.x + bubble.drift * step
    bubble.y = bubble.y - bubble.speed * step
    if bubble.y < 0 then
      bubbles[i] = bubbles[#bubbles]
      bubbles[#bubbles] = nil
    end
  end
  if tank.pump_steps == 0 then return end
  tank.pump_steps = tank.pump_steps - 1
  for i = 1, min(3, 150 - #bubbles) do
    bubbles[#bubbles + 1] = {
      x = tank.pump_x + i - 2, y = tank.pump_y, drift = (random() - 0.5) * 7,
      speed = 17 + random() * 15, phase = random() * 6.28,
    }
  end
end

local function simulate()
  tank.time = tank.time + step
  if tank.time >= tank.next_feed then
    local x = tank.cols * (0.18 + random() * 0.64)
    for i = 1, 5 do add_food(x + i * 1.4 - 4.2, 1 + random() * 2) end
    tank.next_feed = tank.time + 22 + random() * 11
  end
  if tank.time >= tank.next_bubble then
    local plant = tank.plants[random(#tank.plants)]
    tank.bubbles[#tank.bubbles + 1] = { x = plant.x, y = tank.floor - 1, phase = random() * 6.28 }
    tank.next_bubble = tank.time + 0.75 + random() * 0.85
  end
  for i = #tank.bubbles, 1, -1 do
    local bubble = tank.bubbles[i]
    bubble.y = bubble.y - 3.2 * step
    if bubble.y < 0 then table.remove(tank.bubbles, i) end
  end
  for i = #tank.food, 1, -1 do
    local pellet = tank.food[i]
    pellet.y = min(tank.floor - 1, pellet.y + pellet.sink * step)
    pellet.life = pellet.life - step
    if pellet.life <= 0 then table.remove(tank.food, i) end
  end
  for i, fish in ipairs(tank.fish) do swim(fish, i) end
  move_crabs()
  move_pump_burst()
end

local stem_colors = {0x466b5a, 0x587a50, 0x71844e}
local leaf_colors = {0x5e8970, 0x789760, 0x9a9f61}
local kelp_colors = {
  { stem = 0x7d995e, blade = 0x688954, edge = 0x537755 },
  { stem = 0x719c77, blade = 0x578763, edge = 0x477661 },
}
local gravel_colors = {0x96794f, 0x765d44, 0xe3cda7}
local gravel_glyphs = {46, 58, 39}
local pump_bubble_glyphs = {"o", "°", "·", "°"}
local pump_bubble_color = 0x9dbfaf
local crab_right = {"/_/_\\_>", "\\_\\_/^>"}
local crab_left = {"<_/_\\_\\", "<^\\_/_/"}
local crab_claw = 0x6a3824

local function kelp_stem_x(plant, level)
  local rise = level / plant.height
  local bend = sin(tank.time * 0.68 + plant.phase + rise * 2.8)
  return round(plant.x + rise * (plant.lean + bend * rise * 4))
end

local function draw_kelp_blade(x, y, length, height, side, color, phase)
  for row = 1, height do
    local rise = row / height
    local center = length * rise ^ 0.8
    local width = length * 0.37 * sin(math.pi * rise)
    local flutter = sin(tank.time * 1.05 + phase + rise * 2) * 2 * rise
    local first = round(max(0, center - width))
    local last = round(center + width)
    for offset = first, last do
      local edge = offset == first or offset == last
      put(x + side * (offset + round(flutter)), y - row,
        edge and 9617 or 9618, edge and color.edge or color.blade)
    end
  end
end

local function draw_kelp()
  for i, plant in ipairs(tank.kelp) do
    local color = kelp_colors[(i - 1) % #kelp_colors + 1]
    local interval = max(2, plant.height // 5)
    local length = clamp(round(plant.height * 0.60), 3, min(22, max(3, tank.cols // 4)))
    local direction = i % 2 == 0 and -1 or 1
    local previous_x = plant.x
    for level = 1, plant.height do
      local x = kelp_stem_x(plant, level)
      local y = tank.floor - level
      if level % interval == 0 and level < plant.height then
        local height = min(interval + 1, plant.height - level)
        draw_kelp_blade(x, y, round(length * (1 - 0.55 * level / plant.height)),
          height, direction, color, plant.phase + level * 0.7)
        direction = -direction
      end
      local glyph = x == previous_x and 124 or (x > previous_x and 47 or 92)
      put(x, y, glyph, color.stem)
      previous_x = x
    end
  end
end

local function draw_pump()
  local x, outlet = tank.pump_x, tank.pump_y
  put(x, outlet, 124, 0x8e9b86)
  text(x - 2, outlet + 1, "[:::]", 0x78887b)
  put(x + 1, outlet + 1, 42, 0xd7b475)
  text(x - 2, outlet + 2, "=====", 0x64756a)

  local rise_time = clamp(outlet / 8, 1, 10)
  local cycle = rise_time + 0.24
  local count = clamp(outlet, 8, 36)
  -- Stagger the bubbles so the stream is visible as soon as the tank opens.
  for i = 0, count - 1 do
    local age = (tank.time + i * cycle / count) % cycle
    local progress = min(1, age / rise_time)
    local lane = i % 5 - 2
    local sway = sin(age * (3 + i % 4 * 0.28) + i * 1.8)
    local drift = (lane * 0.8 + sway * 1.5) * (0.25 + 0.75 * progress)
    local col = clamp(round(x + drift), 0, tank.cols - 1)
    local row = round(outlet * (1 - progress))
    local glyph = age >= rise_time and "~" or pump_bubble_glyphs[i % #pump_bubble_glyphs + 1]
    overlay_text(col, row, glyph, pump_bubble_color)
  end
  for _, bubble in ipairs(tank.burst) do
    local sway = sin(tank.time * 6 + bubble.phase) * 0.8
    overlay_text(round(bubble.x + sway), round(bubble.y), bubble.phase < 3 and "o" or "°", 0xc3e6dc)
  end
end

local function draw_crabs()
  local y = tank.floor
  for i, crab in ipairs(tank.crabs) do
    local x = round(crab.x)
    if tank.time < crab.hide_until then
      text(x - 2, y + 1, "(@@@)", 0x745a4b, sand_color)
    else
      local frames = crab.facing > 0 and crab_right or crab_left
      text(x - 2, y, "/@@@\\", 0x5d3529, sand_color)
      put(x + 3 * crab.facing, y, 111, crab_claw, sand_color)
      text(x - 3, y + 1, frames[floor(tank.time * 7 + i) % #frames + 1], crab_claw, sand_color)
    end
  end
end

local function draw()
  -- Short reflections suggest the surface without filling the open water behind icons.
  for i = 1, min(14, tank.cols // 9) do
    local x = i * 19 % (tank.cols - 5)
    local wave = sin(tank.time * 0.44 + i * 1.7)
    text(x + floor(wave * 2), 1 + i % 3, wave > 0 and "~--" or "--~", 0x577781)
  end
  fill(0, tank.floor, tank.cols, tank.rows - tank.floor, 32, sand_color, sand_color)
  for _, dot in ipairs(tank.gravel) do
    put(dot[1], dot[2], gravel_glyphs[dot[3]], gravel_colors[dot[4]], sand_color)
  end
  for _, shadow in ipairs(tank.shadows) do
    fill(shadow[1], tank.floor, shadow[2], 1, 32, sand_shadow, sand_shadow)
  end
  draw_kelp()
  for _, plant in ipairs(tank.plants) do
    local bend = sin(tank.time * 0.85 + plant.phase)
    for level = 1, plant.height do
      local y = tank.floor - level
      local x = round(plant.x + bend * (level / plant.height)^2 * 2.6)
      put(x, y, level == plant.height and 39 or 124, stem_colors[plant.shade])
      if level % 2 == 0 then
        local side = level % 4 == 0 and 1 or -1
        put(x + side, y, side > 0 and 47 or 92, leaf_colors[plant.shade])
        put(x + 2 * side, y - 1, 39, leaf_colors[plant.shade])
      end
    end
  end
  for _, bubble in ipairs(tank.bubbles) do
    overlay_text(round(bubble.x + sin(bubble.phase + bubble.y * 0.25) * 1.5), round(bubble.y),
      bubble.phase < 2.5 and "o" or "°", 0x709a95)
  end
  draw_pump()
  for _, pellet in ipairs(tank.food) do
    if pellet.life > 0 then put(round(pellet.x), round(pellet.y), 183, food_color) end
  end
  for _, fish in ipairs(tank.fish) do
    local sprite = fish.facing > 0 and fish.style.right or fish.style.left
    local x, y = round(fish.x) - #sprite // 2, round(fish.y)
    if fish.style.fin then
      local fin = fish.facing > 0 and fish.style.fin or "  |/"
      overlay_text(x, y - 1, fin, fish.style.color)
    end
    overlay_text(x, y, sprite, fish.style.color)
  end
  -- Foreground stones cover fish a cell at a time as they pass behind.
  for _, cell in ipairs(tank.rockwork) do
    put(cell[1], cell[2], cell[3], cell[4], cell[5])
  end
  local glint = sin(tank.time * 2.2) > 0.65
  text(tank.cave_x - #tank.gold // 2, tank.floor - 1, tank.gold, 0xd4a652, cave_dark)
  put(tank.cave_x, tank.floor - 2, glint and 42 or 111, glint and 0xffdc83 or 0xd4a652, cave_dark)
  draw_crabs()
end

function update(_, dt, input)
  if tank.cols ~= COLS or tank.rows ~= VIS_ROWS then init() end
  clear(background)
  if COLS < 8 or VIS_ROWS < 6 then return end
  local density = clamp(floor(scene_value("fish", 24)), 8, 48)
  seed_fish(min(density, max(4, COLS * VIS_ROWS // 35)))
  handle_pointer(input)
  tank.pending = tank.pending + dt
  while tank.pending >= step do
    tank.pending = tank.pending - step
    simulate()
  end
  draw()
end
