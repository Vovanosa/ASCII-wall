font = { name = "Consolas", size = 14 }
background = 0x30271f

local floor, max, min, sqrt, abs = math.floor, math.max, math.min, math.sqrt, math.abs
local random = math.random
local step = 1 / 20
local trail_decay = 0.07
local directions = {{1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}}
local ground_colors = {0x46392c, 0x514131}
local rock_faces = {
  {0x5a5c56, 0x3d403b, {9618, 9617, 9618}},
  {0x777a72, 0x4c5049, {9617, 9618, 9617}},
  {0x969990, 0x5e625a, {9618, 9617, 9617}},
  {0x777a72, background, {9604, 9604, 9604}},
  {0x5a5c56, background, {9600, 9600, 9600}},
}
local rock_shapes = {
  {
    "   4444",
    "  4333224",
    " 333222111",
    "  22211115",
    "   555555",
  },
  {
    "       44444",
    "    4433333224",
    "  43333222211114",
    "  333222221111111",
    "   52221111111155",
    "     555555555",
  },
  {
    "     44444444",
    "   443333333244",
    "  433333222222114",
    " 333322222211111114",
    " 332222221111111111",
    "  52222211111111155",
    "    5555555555555",
  },
}
local grass_faces = {
  {0x587044, 0x343b27, {92, 118, 47}},
  {0x728a50, 0x3b472d, {47, 124, 92}},
  {0x90a665, 0x414e30, {92, 124, 47}},
}
local colony_profiles = {
  {scouts = 3, trail_weight = 3.2, ant = 0xf0dac0, nest = {0xbe8454, 0xd9a570, 0xf2bc82},
    trails = {0x775331, 0x9b6838, 0xc08449, 0xe7a15c}},
  {scouts = 1, trail_weight = 6, ant = 0xa2d9e8, nest = {0x5d8494, 0x81adbd, 0xacd4db},
    trails = {0x415965, 0x4e7386, 0x6496ad, 0x8dbdd3}},
}
local food_color, cargo_color, leaf_color = 0xc3eb88, 0xe2ffa8, 0x83c77b
local berry_color, berry_cargo = 0xf17b9d, 0xffafbb
local ladybug_red, ladybug_black = 0xdd2739, 0x170e14
local ladybug_sprite = {" tttt  ", "rslsrha", " bbbb  "}
local compact_ladybug_sprite = {"rsa"}
local ladybug_cells = {
  t = {9604, ladybug_red},
  b = {9600, 0xa51c2b},
  r = {32, ladybug_red, ladybug_red},
  s = {9679, ladybug_black, ladybug_red},
  l = {9474, ladybug_black, ladybug_red},
  h = {9679, ladybug_black, 0x482027},
  a = {58, 0x685257},
}
local field

local function tile(x, y)
  return y * field.width + x + 1
end

local function screen_position(x, y)
  return floor((x + 0.5) * field.cols / field.width),
    floor((y + 0.5) * field.rows / field.height)
end

local function tile_bounds(x, y)
  return x * field.cols // field.width, y * field.rows // field.height,
    (x + 1) * field.cols // field.width - 1, (y + 1) * field.rows // field.height - 1
end

local function tile_at_screen_cell(col, row)
  local x = ((col + 1) * field.width - 1) // field.cols
  local y = ((row + 1) * field.height - 1) // field.rows
  return tile(x, y)
end

local function nest_covers(left, top, right, bottom)
  for _, colony in ipairs(field.colonies) do
    if right >= colony.col - field.nest_half_width and left <= colony.col + field.nest_half_width
      and bottom >= colony.row - field.nest_height + 1 and top <= colony.row then return true end
  end
end

local function open_step(x, y, nx, ny)
  if nx < 0 or ny < 0 or nx >= field.width or ny >= field.height then return end
  local index = tile(nx, ny)
  local obstacles = field.obstacles
  if obstacles[index] then return end
  if nx ~= x and ny ~= y and (obstacles[tile(nx, y)] or obstacles[tile(x, ny)]) then return end
  return index, nx, ny
end

local function move_from(x, y, direction)
  local dx, dy = table.unpack(directions[direction])
  return open_step(x, y, x + dx, y + dy)
end

local function touches(ant, x, y)
  return abs(x - ant.x) <= 1 and abs(y - ant.y) <= 1 and open_step(ant.x, ant.y, x, y)
end

local function map_distances(x, y)
  local origin = tile(x, y)
  local distances, queue, first = {[origin] = 0}, {origin}, 1
  while first <= #queue do
    local index = queue[first]
    local x, y = (index - 1) % field.width, (index - 1) // field.width
    local distance = distances[index] + 1
    first = first + 1
    for direction = 1, #directions do
      local neighbor = move_from(x, y, direction)
      if neighbor and not distances[neighbor] then
        distances[neighbor] = distance
        queue[#queue + 1] = neighbor
      end
    end
  end
  return distances
end

local function step_toward(x, y, distances)
  local current = distances[tile(x, y)]
  local first = random(1, #directions)
  for offset = 0, #directions - 1 do
    local direction = (first + offset - 1) % #directions + 1
    local index, nx, ny = move_from(x, y, direction)
    if index and distances[index] < current then return index, nx, ny, direction end
  end
end

local function distance_to_nest(index)
  return min(field.colonies[1].home[index] or math.huge, field.colonies[2].home[index] or math.huge)
end

local function food_site(x, y)
  local index = tile(x, y)
  local col, row = screen_position(x, y)
  local distance = distance_to_nest(index)
  local leaf = field.leaf
  if field.berry and field.berry.index == index then return end
  if leaf and not leaf.helper and x == leaf.x and y == leaf.y then return end
  if distance >= 3 and distance < math.huge and not nest_covers(col - 1, row, col + 1, row) then
    return index
  end
end

local function add_food(x, y, index, automatic)
  for _, food in ipairs(field.food) do
    if food.index == index then
      if not automatic then
        food.automatic = false
        food.units = min(45, food.units + 6)
      end
      return
    end
  end
  field.food[#field.food + 1] = { x = x, y = y, index = index,
    units = automatic and 36 or 8, automatic = automatic, expires = field.time + 85 }
end

local function food_spacing(x, y, index, range)
  local score = 0
  for _, food in ipairs(field.food) do
    if food.index == index then return math.huge end
    score = score + max(0, range - abs(food.x - x) - abs(food.y - y))
  end
  return score
end

local function grow_food(colony)
  local best_x, best_y, best_index, best_score
  local target_distance = colony and 7 or min(20, max(field.width, field.height) * 0.33)
  for _ = 1, 34 do
    local x, y = random(1, field.width - 2), random(1, field.height - 2)
    local index = food_site(x, y)
    local distance = index and (colony and (colony.home[index] or math.huge) or distance_to_nest(index))
    if distance and distance >= 5 then
      local score = abs(distance - target_distance) + abs(x - field.width * 0.5) * 0.25
        + food_spacing(x, y, index, 12)
      if score < (best_score or math.huge) then best_x, best_y, best_index, best_score = x, y, index, score end
    end
  end
  if best_index then add_food(best_x, best_y, best_index, true) end
end

local function drop_crumb(x, y)
  x, y = floor(x), floor(y)
  -- Move crumbs off obstacles or the nest entrance onto nearby open ground.
  local best_x, best_y, best_index, best_distance = x, y, nil, 26
  for row = max(0, y - 5), min(field.height - 1, y + 5) do
    for col = max(0, x - 5), min(field.width - 1, x + 5) do
      local distance = (x - col)^2 + (y - row)^2
      if distance < best_distance then
        local index = food_site(col, row)
        if index then best_x, best_y, best_index, best_distance = col, row, index, distance end
      end
    end
  end
  if best_index then add_food(best_x, best_y, best_index, false) end
end

local function feed_from_pointer(input)
  if not input.inside then
    field.feed_x = nil
    return
  end
  local sx, sy = field.width / field.cols, field.height / field.rows
  if input.pressed then
    field.feed_x, field.feed_y = input.press_x * sx, input.press_y * sy
    drop_crumb(field.feed_x, field.feed_y)
  end
  if field.feed_x and (input.down or input.released) then
    local dx, dy = input.drag_x * sx - field.feed_x, input.drag_y * sy - field.feed_y
    local distance = sqrt((dx / sx)^2 + (2 * dy / sy)^2)
    if distance >= 4 then
      local drops = min(12, floor(distance / 4))
      local spacing = max(4, distance / 12)
      for i = 1, drops do
        local fraction = i * spacing / distance
        drop_crumb(field.feed_x + dx * fraction, field.feed_y + dy * fraction)
      end
      field.feed_x = field.feed_x + dx * drops * spacing / distance
      field.feed_y = field.feed_y + dy * drops * spacing / distance
    end
  end
  if not input.down then field.feed_x = nil end
end

local function place_rock(cx, cy, size)
  local shape = rock_shapes[size]
  local width = 0
  for _, line in ipairs(shape) do width = max(width, #line) end
  local col, row = screen_position(cx, cy)
  local left = max(0, min(col - width // 2, field.cols - width))
  local top = max(0, min(row - #shape // 2, field.rows - #shape))
  local cells = {}
  for i, line in ipairs(shape) do
    local y = top + i - 1
    if y >= field.rows then break end
    for j = 1, min(#line, field.cols - left) do
      local shade = tonumber(line:sub(j, j))
      if shade then
        local x = left + j - 1
        if nest_covers(x, y, x, y) then return false end
        local index = tile_at_screen_cell(x, y)
        if field.obstacles[index] then return false end
        cells[#cells + 1] = {x, y, shade, index}
      end
    end
  end
  for _, cell in ipairs(cells) do
    field.obstacles[cell[4]] = true
    field.rocks[#field.rocks + 1] = cell
  end
  return true
end

local function place_grass(cx, cy, radius_x, radius_y)
  if field.obstacles[tile(cx, cy)] then return false end
  for y = cy - radius_y, cy + radius_y do
    for x = cx - radius_x, cx + radius_x do
      local dx, dy = (x - cx) / radius_x, (y - cy) / radius_y
      local index = tile(x, y)
      if dx * dx + dy * dy <= 1 and not field.obstacles[index] then
        local left, top, right, bottom = tile_bounds(x, y)
        if not nest_covers(left, top, right, bottom) then
          local light = dy + dx * 0.4
          local shade = light > 0.35 and 1 or light < -0.35 and 3 or 2
          field.obstacles[index] = grass_faces[shade]
        end
      end
    end
  end
  return true
end

local function scatter_patches(count, place_patch, extra_radius)
  for _ = 1, count do
    local radius_x = min((field.width - 1) // 2, random(1, 3) + extra_radius)
    local radius_y = min((field.height - 1) // 2, random(1, 2) + extra_radius)
    for _ = 1, 8 do
      local cx = random(radius_x, field.width - radius_x - 1)
      local cy = random(radius_y, field.height - radius_y - 1)
      local left, top = tile_bounds(max(0, cx - radius_x - 2), max(0, cy - radius_y - 2))
      local _, _, right, bottom = tile_bounds(min(field.width - 1, cx + radius_x + 2),
        min(field.height - 1, cy + radius_y + 2))
      if not nest_covers(left, top, right, bottom) and place_patch(cx, cy, radius_x, radius_y) then break end
    end
  end
end

function init()
  local wide = COLS >= 24
  local width, height = wide and min(64, COLS // 3) or COLS, min(72, VIS_ROWS)
  field = {
    cols = COLS, rows = VIS_ROWS, width = width, height = height, wide = wide,
    ants = {}, food = {}, terrain = {}, obstacles = {}, rocks = {}, colonies = {},
    time = 0, pending = 0, next_food = 10, next_leaf = 2,
    next_berry = 18, next_ladybug = 10, ladybug_direction = 1,
  }
  if width < 8 or height < 6 then return end
  for i, profile in ipairs(colony_profiles) do
    local x = i == 1 and width // 4 or width - 1 - width // 4
    local y = floor(height * (i == 1 and 0.53 or 0.64))
    local col, row = screen_position(x, y)
    field.colonies[i] = {x = x, y = y, col = col, row = row, profile = profile, trails = {}}
  end
  local left, right, center = field.colonies[1].col, field.colonies[2].col, COLS // 2
  local space = min(left, center - left - 1, right - center, COLS - 1 - right)
  field.nest_half_width = space >= 7 and 7 or space >= 5 and 5 or space >= 3 and 3 or 1
  field.nest_height = field.nest_half_width >= 7 and 4 or field.nest_half_width >= 5 and 3 or 2
  local area = width * height
  scatter_patches(min(9, max(1, area // 550)), place_rock, 0)
  scatter_patches(min(7, max(1, area // 700)), place_grass, 1)
  for i = 1, min(220, width * height // 15) do
    local x, y = random(0, width - 1), random(0, height - 1)
    if not field.obstacles[tile(x, y)] then
      field.terrain[#field.terrain + 1] = {x, y, random(1, 2)}
    end
  end
  for _, colony in ipairs(field.colonies) do colony.home = map_distances(colony.x, colony.y) end
  for _, colony in ipairs(field.colonies) do grow_food(colony) end
end

local function scent(colony, index)
  local trail = colony.trails[index]
  return trail and max(0, trail.strength - field.time * trail_decay) or 0
end

local function deposit(colony, index, destination)
  if colony.home[index] > 0 then
    colony.trails[index] = {
      strength = min(1, scent(colony, index) + 0.30) + field.time * trail_decay,
      destination = destination,
    }
  end
end

local function nearby_food(ant)
  local nearest, range = nil, 64
  for _, food in ipairs(field.food) do
    local dx, dy = food.x - ant.x, food.y - ant.y
    local distance = dx * dx + dy * dy
    if distance < range and ant.colony.home[food.index] and (not food.automatic or food.units > 0) then
      nearest, range = food, distance
    end
  end
  return nearest, range
end

local function spawn_berry()
  local best_score, berry = math.huge
  local left, right = field.colonies[1], field.colonies[2]
  for _ = 1, 44 do
    local x = random(field.width * 2 // 5, field.width * 3 // 5)
    local y = random(max(1, left.y - field.height // 6), min(field.height - 2, right.y + field.height // 6))
    local index = food_site(x, y)
    if index and left.home[index] and right.home[index] then
      local score = max(left.home[index], right.home[index])
        + abs(left.home[index] - right.home[index]) * 0.75 + food_spacing(x, y, index, 5)
      if score < best_score then
        berry = {x = x, y = y, index = index, units = 48, automatic = true, expires = field.time + 50}
        best_score = score
      end
    end
  end
  if berry then
    berry.distances = map_distances(berry.x, berry.y)
    field.berry = berry
    field.food[#field.food + 1] = berry
  end
  field.next_berry = field.time + (berry and random(55, 80) or 8)
end

local function edge_row(x, preferred)
  local best_row, best_distance
  for y = 0, field.height - 1 do
    local distance = abs(y - preferred)
    if field.colonies[1].home[tile(x, y)] and (not best_distance or distance < best_distance) then
      best_row, best_distance = y, distance
    end
  end
  return best_row
end

local function move_ladybug()
  local bug = field.ladybug
  if not bug then
    if field.time < field.next_ladybug then return end
    local from_x = field.ladybug_direction > 0 and 0 or field.width - 1
    local to_x = field.width - 1 - from_x
    local start_y = edge_row(from_x, field.height * 0.5)
    local end_y = edge_row(to_x, field.height * 0.5 + random(-3, 3))
    if start_y and end_y then
      field.ladybug = {x = from_x, y = start_y, next_move = field.time + 0.3,
        direction = field.ladybug_direction, route = map_distances(to_x, end_y)}
      field.ladybug_direction = -field.ladybug_direction
    end
    field.next_ladybug = field.time + random(42, 60)
    return
  end
  if field.time < bug.next_move then return end
  local distance = bug.route[tile(bug.x, bug.y)]
  if distance == 0 then
    field.ladybug = nil
    return
  end
  local _, x, y = step_toward(bug.x, bug.y, bug.route)
  if x ~= bug.x then bug.direction = x > bug.x and 1 or -1 end
  bug.x, bug.y, bug.next_move = x, y, field.time + 0.25
end

local function scatter_from_ladybug(ant)
  local bug, leaf = field.ladybug, field.leaf
  if bug and (ant.x - bug.x)^2 + (ant.y - bug.y)^2 <= 10 then
    ant.flee_x, ant.flee_y, ant.flee_until = bug.x, bug.y, field.time + 0.5
    if leaf and leaf.scout == ant then leaf.scout = nil end
  end
  if (ant.flee_until or 0) <= field.time then return false end
  local best_distance = (ant.x - ant.flee_x)^2 + (ant.y - ant.flee_y)^2
  local next_x, next_y, next_heading
  for direction = 1, #directions do
    local index, x, y = move_from(ant.x, ant.y, direction)
    if index then
      local distance = (x - ant.flee_x)^2 + (y - ant.flee_y)^2
      if distance > best_distance then
        next_x, next_y, next_heading, best_distance = x, y, direction, distance
      end
    end
  end
  if next_heading then ant.x, ant.y, ant.heading = next_x, next_y, next_heading end
  return true
end

local function spawn_leaf()
  local best_score, leaf = math.huge
  for _ = 1, 38 do
    local x, y = random(1, field.width - 2), random(1, field.height - 2)
    local index = food_site(x, y)
    if index and field.colonies[1].home[index] and field.colonies[2].home[index] then
      local score = abs(distance_to_nest(index) - 9) + abs(x - field.width * 0.5) * 0.4
        + food_spacing(x, y, index, 5) * 2
      if score < best_score then
        best_score, leaf = score, {x = x, y = y, expires = field.time + 60}
      end
    end
  end
  if leaf then leaf.distances = map_distances(leaf.x, leaf.y) end
  field.leaf = leaf
  field.next_leaf = field.time + 12
end

local function orbit_leaf(ant, leaf)
  local from = 0
  for i, direction in ipairs(directions) do
    if ant.x - leaf.x == direction[1] and ant.y - leaf.y == direction[2] then from = i end
  end
  for offset = 1, #directions - 1 do
    local direction = directions[(from + offset - 1) % #directions + 1]
    local x, y = leaf.x + direction[1], leaf.y + direction[2]
    if touches(ant, x, y) then
      ant.x, ant.y = x, y
      return
    end
  end
end

local function join_leaf(ant, leaf)
  if not leaf.scout then
    leaf.scout, leaf.scouted_at = ant, field.time
  elseif ant ~= leaf.scout and field.time >= leaf.scouted_at + 0.4 then
    leaf.helper, leaf.next_move = ant, field.time + 0.3
    ant.x, ant.y = leaf.x, leaf.y
    leaf.scout.x, leaf.scout.y = leaf.x, leaf.y
  end
end

local function move_leaf(leaf)
  local colony = leaf.scout.colony
  local index = tile(leaf.x, leaf.y)
  local home = colony.home[index]
  if home == 0 then
    field.leaf, field.next_leaf = nil, field.time + 12
    return
  end
  if leaf.next_move > field.time then return end
  local neighbor, x, y, direction = step_toward(leaf.x, leaf.y, colony.home)
  deposit(colony, index, neighbor)
  leaf.x, leaf.y, leaf.next_move = x, y, field.time + 0.3
  leaf.scout.x, leaf.scout.y, leaf.scout.heading = x, y, direction
  leaf.helper.x, leaf.helper.y, leaf.helper.heading = x, y, direction
end

local function move_ant(ant)
  if scatter_from_ladybug(ant) then return end
  local index = tile(ant.x, ant.y)
  local colony = ant.colony
  local home = colony.home[index]
  if ant.carrying and home == 0 then
    ant.carrying = false
    ant.heading = random(1, #directions)
  end
  local food, distance, goal
  if not ant.carrying then
    local leaf = field.leaf
    if leaf and not leaf.helper and (not leaf.scout or leaf.scout.colony == colony) then
      if leaf.scout == ant then
        orbit_leaf(ant, leaf)
        return
      end
      local leaf_distance = leaf.distances[index]
      if leaf_distance and leaf_distance <= (leaf.scout and 15 or 8) then
        if touches(ant, leaf.x, leaf.y) then
          join_leaf(ant, leaf)
          return
        end
        goal = leaf.distances
      end
    end
    if not goal then
      food, distance = nearby_food(ant)
      if food and distance <= 1 and touches(ant, food.x, food.y) then
        if food.automatic then food.units = food.units - 1 end
        ant.carrying = food == field.berry and "berry" or "crumb"
      else
        local berry = field.berry
        local berry_distance = berry and berry.distances[index]
        if berry_distance and berry.units > 0 and berry_distance <= 22 then
          goal = berry.distances
        end
      end
    end
  end
  local best_score, next_x, next_y, next_heading
  for direction = 1, #directions do
    local neighbor, x, y = move_from(ant.x, ant.y, direction)
    if neighbor then
      local next_home = colony.home[neighbor]
      if (not ant.carrying or next_home < home)
        and (not goal or goal[neighbor] < goal[index]) then
        local turn = abs(direction - ant.heading)
        local score = random() - min(turn, 8 - turn) * 0.38
        if ant.carrying then
          score = score + scent(colony, neighbor) * 1.4
        elseif food and not goal then
          local dx, dy = food.x - x, food.y - y
          score = score + (distance - dx * dx - dy * dy) * 0.27
        elseif not goal and next_home > home then
          if ant.scout then
            score = score + 0.27 - scent(colony, neighbor) * 0.45
          else
            score = score + scent(colony, neighbor) * colony.profile.trail_weight
          end
        end
        if not best_score or score > best_score then
          best_score, next_x, next_y, next_heading = score, x, y, direction
        end
      end
    end
  end
  if next_heading then
    if ant.carrying then deposit(colony, index, tile(next_x, next_y)) end
    ant.x, ant.y, ant.heading = next_x, next_y, next_heading
  end
end

local function stealing()
  local leaf = field.leaf
  for _, carrier in ipairs(field.ants) do
    if carrier.carrying and (carrier.escape_until or 0) <= field.time
      and carrier.colony.home[tile(carrier.x, carrier.y)] > 0 then
      for _, thief in ipairs(field.ants) do
        if thief.colony ~= carrier.colony and not thief.carrying
          and (thief.stunned_until or 0) <= field.time and (thief.flee_until or 0) <= field.time
          and touches(thief, carrier.x, carrier.y)
          and not (leaf and leaf.helper and (thief == leaf.helper or thief == leaf.scout))
          and thief.colony.home[tile(thief.x, thief.y)] > 0 then
          if leaf and thief == leaf.scout then leaf.scout = nil end
          thief.carrying, thief.escape_until = carrier.carrying, field.time + 1
          thief.next_move = min(thief.next_move, field.time + 0.1)
          carrier.carrying, carrier.stunned_until = false, field.time + 1
          break
        end
      end
    end
  end
end

local function simulate()
  field.time = field.time + step
  local automatic = 0
  for i = #field.food, 1, -1 do
    local food = field.food[i]
    if food.automatic then
      if food.units <= 0 or food.expires <= field.time then
        if food == field.berry then field.berry = nil end
        table.remove(field.food, i)
      elseif food ~= field.berry then
        automatic = automatic + 1
      end
    end
  end
  if field.time >= field.next_food then
    if automatic < 2 then grow_food() end
    field.next_food = field.time + 12
  end
  if not field.berry and field.time >= field.next_berry then spawn_berry() end
  move_ladybug()
  local leaf = field.leaf
  if leaf and leaf.helper then
    move_leaf(leaf)
  elseif leaf and leaf.expires <= field.time then
    field.leaf, field.next_leaf = nil, field.time + 4
  elseif not leaf and field.time >= field.next_leaf then
    spawn_leaf()
  end
  for _, ant in ipairs(field.ants) do
    local active_leaf = field.leaf
    if ant.next_move <= field.time and (ant.stunned_until or 0) <= field.time
      and not (active_leaf and active_leaf.helper and (ant == active_leaf.scout or ant == active_leaf.helper)) then
      move_ant(ant)
      local running = (ant.escape_until or 0) > field.time or (ant.flee_until or 0) > field.time
      ant.next_move = field.time + (running and 0.1 or ant.interval)
    end
  end
  stealing()
end

local function tile_position(index)
  return screen_position((index - 1) % field.width, (index - 1) // field.width)
end

local function draw_trails(colony)
  for index, trail in pairs(colony.trails) do
    local strength = scent(colony, index)
    if strength <= 0 then
      colony.trails[index] = nil
    else
      local col, row = tile_position(index)
      local dest_col, dest_row = tile_position(trail.destination)
      local dx, dy = dest_col - col, dest_row - row
      local length = max(abs(dx), abs(dy))
      local color = colony.profile.trails[min(4, floor(strength * 4) + 1)]
      local glyph = dy == 0 and strength >= 0.5 and 9472 or 183
      for i = 0, length - 1 do
        put(col + floor(dx * i / length + 0.5), row + floor(dy * i / length + 0.5), glyph, color)
      end
    end
  end
end

local function draw_ant(ant)
  local col, row = screen_position(ant.x, ant.y)
  local color = ant.colony.profile.ant
  local carried_color = ant.carrying == "berry" and berry_cargo or cargo_color
  local stunned = (ant.stunned_until or 0) > field.time
  if field.wide then
    local dx = directions[ant.heading][1]
    local head = dx < 0 and -1 or 1
    text(col - 1, row, stunned and "x-x" or dx < 0 and "o-O" or "O-o", color)
    if ant.carrying then put(col + head, row, 9679, carried_color) end
  else
    put(col, row, ant.carrying and 9679 or stunned and 120 or 111, ant.carrying and carried_color or color)
  end
end

local function draw_obstacles()
  for _, cell in ipairs(field.rocks) do
    local col, row, shade = table.unpack(cell, 1, 3)
    local face = rock_faces[shade]
    put(col, row, face[3][(col + row) % 3 + 1], face[1], face[2])
  end
  for index, face in pairs(field.obstacles) do
    if face ~= true then
      local x, y = (index - 1) % field.width, (index - 1) // field.width
      local left, top, right, bottom = tile_bounds(x, y)
      for row = top, bottom do
        for col = left, right do
          local glyph = face[3][(col - left + row - top) % 3 + 1]
          put(col, row, glyph, face[1], face[2])
        end
      end
    end
  end
end

local function draw_nest(colony)
  local col, row = colony.col, colony.row
  local shade = colony.profile.nest
  if field.nest_half_width == 7 then
    text(col - 3, row - 3, "_______", shade[1])
    text(col - 5, row - 2, "_/.......\\_", shade[2])
    text(col - 6, row - 1, "/....___....\\", shade[2])
    text(col - 7, row, "/____(   )____\\", shade[3])
  elseif field.nest_half_width == 5 then
    text(col - 2, row - 2, "_____", shade[1])
    text(col - 4, row - 1, "_/.....\\_", shade[2])
    text(col - 5, row, "/___( )___\\", shade[3])
  elseif field.nest_half_width == 3 then
    text(col - 2, row - 1, "_____", shade[2])
    text(col - 3, row, "/_( )_\\", shade[3])
  else
    text(col - 1, row, "( )", shade[3])
  end
  put(col, row, 9679, 0x3a281c)
end

local function draw_leaf(leaf)
  local col, row = screen_position(leaf.x, leaf.y)
  if field.wide then
    if leaf.helper then
      text(col - 1, row, "o o", leaf.scout.colony.profile.ant)
    else
      text(col - 1, row, "< >", leaf_color)
    end
  end
  put(col, row, 10087, leaf_color)
end

local function draw_berry(berry, col, row)
  if field.wide and berry.units > 33 then text(col - 1, row, "( )", berry_color) end
  put(col, row, berry.units > 14 and 9679 or 8226, berry_color)
end

local function draw_ladybug(bug)
  local col, row = screen_position(bug.x, bug.y)
  local sprite = field.wide and ladybug_sprite or compact_ladybug_sprite
  for i, line in ipairs(sprite) do
    local y = row + i - 1 - #sprite // 2
    for j = 1, #line do
      local x = col + (j - 1 - #line // 2) * bug.direction
      local cell = ladybug_cells[line:sub(j, j)]
      if cell and x >= 0 and x < field.cols and y >= 0 and y < field.rows
        and not field.obstacles[tile_at_screen_cell(x, y)] then
        put(x, y, table.unpack(cell))
      end
    end
  end
end

local function draw()
  for _, dot in ipairs(field.terrain) do
    local col, row = screen_position(dot[1], dot[2])
    put(col, row, 46, ground_colors[dot[3]])
  end
  draw_obstacles()
  for _, colony in ipairs(field.colonies) do draw_trails(colony) end
  local leaf = field.leaf
  for _, ant in ipairs(field.ants) do
    if not ant.carrying and (ant.x ~= ant.colony.x or ant.y ~= ant.colony.y)
      and not (leaf and leaf.helper and (ant == leaf.scout or ant == leaf.helper)) then draw_ant(ant) end
  end
  for _, ant in ipairs(field.ants) do
    if ant.carrying then draw_ant(ant) end
  end
  for _, food in ipairs(field.food) do
    local col, row = screen_position(food.x, food.y)
    if food == field.berry then
      draw_berry(food, col, row)
    else
      put(col, row, 9670, food_color)
      if field.wide and food.units > 15 then
        put(col - 1, row, 8226, 0x8db35b)
        put(col + 1, row, 8226, 0x8db35b)
      end
    end
  end
  if leaf then draw_leaf(leaf) end
  if field.ladybug then draw_ladybug(field.ladybug) end
  for _, colony in ipairs(field.colonies) do draw_nest(colony) end
end

function update(_, dt, input)
  if field.cols ~= COLS or field.rows ~= VIS_ROWS then init() end
  clear(background)
  if COLS < 8 or VIS_ROWS < 6 then return end
  local requested = min(128, max(24, floor(scene_value("colony", 40))))
  local count = min(requested, max(8, field.width * field.height // 8))
  while #field.ants > count do
    local ant, leaf = field.ants[#field.ants], field.leaf
    if leaf and (ant == leaf.scout or ant == leaf.helper) then
      if leaf.helper then leaf.distances = map_distances(leaf.x, leaf.y) end
      leaf.scout, leaf.helper = nil, nil
    end
    field.ants[#field.ants] = nil
  end
  while #field.ants < count do
    local colony = field.colonies[#field.ants % 2 + 1]
    local scout = #field.ants // 2 % 5 < colony.profile.scouts
    field.ants[#field.ants + 1] = {x = colony.x, y = colony.y, colony = colony, heading = random(1, 8),
      scout = scout,
      next_move = field.time + random() * 2, interval = random(4, 6) * step - 0.001 }
  end
  feed_from_pointer(input)
  field.pending = field.pending + dt
  while field.pending >= step do
    field.pending = field.pending - step
    simulate()
  end
  draw()
end
