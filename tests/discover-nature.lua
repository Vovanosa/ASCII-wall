local frame, population, fish_hidden, pellets_drawn
local aquarium_food, ant_food = 0xe7bd79, 0xc3eb88
local ant_body, rival_body, ant_cargo, ant_leaf = 0xf0dac0, 0xa2d9e8, 0xe2ffa8, 0x83c77b
local idle = {}
COLS, VIS_ROWS = 120, 55

function scene_value(_, fallback)
  return population or fallback
end

function clear()
  frame = {}
  pellets_drawn = 0
end

function put(x, y, glyph, color, background)
  if x < 0 or y < 0 or x >= COLS or y >= VIS_ROWS then return end
  local index = y * COLS + x
  local existing = frame[index]
  if color == aquarium_food then pellets_drawn = pellets_drawn + 1 end
  if background == 0x192a34 and existing and existing[2] == 0xbc9273 then
    fish_hidden = true
  end
  frame[index] = {glyph, color, background = background}
end

function text(x, y, value, color, background)
  for i = 1, #value do
    local glyph = value:byte(i)
    if glyph ~= 32 then put(x + i - 1, y, glyph, color, background) end
  end
end

function overlay_text(x, y, value, color)
  for _, glyph in utf8.codes(value) do
    if glyph ~= 32 and x >= 0 and x < COLS and y >= 0 and y < VIS_ROWS then
      local index = y * COLS + x
      local below = frame[index]
      put(x, y, glyph, color)
      frame[index][3] = below and (below[3] or below)
    end
    x = x + 1
  end
end

function fill() end

local function count(color, row)
  local matches = 0
  for index, cell in pairs(frame) do
    if cell[2] == color and (not row or index // COLS == row) then matches = matches + 1 end
  end
  return matches
end

local function start(scene, size)
  math.randomseed(614, 203)
  population = size
  dofile("src/discover/" .. scene .. ".lua")
  init()
  update(0, 0, idle)
end

local click = {inside = true, pressed = true, released = true, press_x = 18, press_y = 5, drag_x = 18, drag_y = 5}
local down = {inside = true, pressed = true, down = true, press_x = 18, press_y = 5, drag_x = 18, drag_y = 5}
local drag = {inside = true, down = true, drag_x = 66, drag_y = 5}

start("aquarium", 24)
assert(count(0xe8945c) > 0 and count(0x97c6bc) > 0)
local kelp_blade = 0x688954
assert(count(kelp_blade) > 50)
local beginning_kelp = frame
local upper_frond = false
for index, cell in pairs(frame) do
  if cell[2] == kelp_blade and index // COLS < VIS_ROWS // 2 then upper_frond = true end
end
assert(upper_frond)
update(0, 0, click)
assert(count(aquarium_food, 5) == 1)
update(1, 1, idle)
assert(count(aquarium_food, 5) == 0 and count(aquarium_food) == 1)
local swayed_cells = 0
for index, cell in pairs(frame) do
  if cell[2] == kelp_blade and (not beginning_kelp[index] or beginning_kelp[index][2] ~= kelp_blade) then
    swayed_cells = swayed_cells + 1
  end
end
assert(swayed_cells > 10)
update(1, 0, down)
update(1, 0, drag)
assert(count(aquarium_food, 5) == 13)
update(1, 0, drag)
assert(count(aquarium_food, 5) == 13)
update(1, 0, idle)
update(1, 0, {inside = true, drag_x = 88, drag_y = 5})
assert(count(aquarium_food, 5) == 13)

local pump_bubble = 0x9dbfaf
assert(count(pump_bubble) >= 20)
local function covers_leaf(color)
  for _, cell in pairs(frame) do
    local below = cell[3]
    if cell[2] == color and below and (below[1] == 9617 or below[1] == 9618) then return true end
  end
  return false
end
assert(covers_leaf(pump_bubble))
local previous_stream = frame
update(1.125, 0.125, idle)
local moved = false
for index, cell in pairs(frame) do
  if cell[2] == pump_bubble then
    assert(index % COLS >= 95)
    if not previous_stream[index] or previous_stream[index][2] ~= pump_bubble then moved = true end
  end
end
assert(moved)

start("aquarium", 24)
local burst, shell, walking_crab = 0xc3e6dc, 0x745a4b, 0x6a3824
assert(count(0xd4a652, 47) == 1 and count(0xd4a652, 48) == 5)
assert(count(0x5d3529, 49) == 15 and count(walking_crab, 50) == 21)
assert(count(burst) == 0)
local pump_click = {inside = true, pressed = true, released = true,
  press_x = 100, press_y = 47, drag_x = 100, drag_y = 47}
update(1, 1, pump_click)
assert(count(burst) >= 30 and count(aquarium_food) == 0)
assert(covers_leaf(burst))
update(1.25, 0.25, idle)
assert(count(burst) > 0 and count(burst, 46) == 0)
update(4, 2.75, idle)
assert(count(burst) == 0 and count(pump_bubble) >= 20)

start("aquarium", 8)
update(0.125, 0.125, {inside = true, pressed = true, press_x = 34, press_y = 24})
assert(pellets_drawn == 1)
-- The pellet starts below the school and must be caught while it is still sinking.
update(1.5, 1.375, idle)
assert(pellets_drawn == 0)

start("ants", 72)
local auto_crumbs = count(ant_food)
assert(auto_crumbs == 2)
local nest = (VIS_ROWS * 0.53 // 1) * COLS + (COLS // 3 // 4) * 3 + 1
local second_nest = (VIS_ROWS * 0.64 // 1) * COLS + (COLS // 3 - 1 - COLS // 3 // 4) * 3 + 1
assert(frame[nest][1] == 9679)
assert(frame[second_nest][1] == 9679 and frame[second_nest + 7][2] == 0xacd4db)
assert(frame[nest - 7][1] == 47 and frame[nest + 7][1] == 92)
assert(frame[nest - 3 * COLS][1] == 95)
update(0, 0, click)
local first_crumb = 5 * COLS + 19
local function stacked_crumb()
  local left, right = frame[first_crumb - 1], frame[first_crumb + 1]
  return left and right and left[2] == 0x8db35b and right[2] == 0x8db35b
end
assert(count(ant_food, 5) == 1 and frame[first_crumb][1] == 9670)
assert(not stacked_crumb())
update(0, 0, click)
assert(not stacked_crumb())
update(0, 0, click)
assert(stacked_crumb())
update(0, 0, down)
update(0, 0, drag)
local painted = count(ant_food, 5)
assert(painted >= 9 and painted <= 13)
update(0, 0, drag)
assert(count(ant_food, 5) == painted)

-- A large number of new drops and elapsed time must leave earlier drops in place.
for row = 10, 20, 2 do
  for col = 4, COLS - 4, 6 do
    update(0, 0, {inside = true, pressed = true, press_x = col, press_y = row})
  end
end
assert(count(ant_food) > 36 and frame[first_crumb][2] == ant_food)
update(100, 100, idle)
assert(frame[first_crumb] and frame[first_crumb][2] == ant_food)
assert(stacked_crumb())

start("ants", 72)
local rock_faces = {[0x5a5c56] = true, [0x777a72] = true, [0x969990] = true}
local grass_faces = {[0x587044] = true, [0x728a50] = true, [0x90a665] = true}
local obstacles, grass_cell, rock_cells = {}, nil, 0
local rock_top, rock_base, partial_rock_tile = false, false, false
for index, cell in pairs(frame) do
  if rock_faces[cell[2]] then
    obstacles[index], rock_cells = cell[2], rock_cells + 1
    rock_top = rock_top or cell[1] == 9604
    rock_base = rock_base or cell[1] == 9600
    local tile_start = index - (index % COLS) % 3
    for offset = 0, 2 do
      local neighbor = frame[tile_start + offset]
      if not neighbor or not rock_faces[neighbor[2]] then partial_rock_tile = true end
    end
  elseif grass_faces[cell[2]] then
    obstacles[index] = cell[2]
    grass_cell = math.min(grass_cell or index, index)
  end
end
assert(rock_cells >= 9 and grass_cell)
assert(rock_top and rock_base and partial_rock_tile, "rock edges are independent of the movement grid")
local col, row = grass_cell % COLS, grass_cell // COLS
update(0, 0, {inside = true, pressed = true, press_x = col, press_y = row})
assert(count(ant_food) == auto_crumbs + 1, "food dropped on grass moves to open ground")
for step = 1, 150 do
  update(step / 8, 1 / 8, idle)
  for index, color in pairs(obstacles) do
    assert(frame[index] and frame[index][2] == color, "ants and trails stay off obstacles")
  end
end

local function state(name)
  for i = 1, math.huge do
    local key, value = debug.getupvalue(update, i)
    assert(key, name)
    if key == name then return value end
  end
end

-- Follow an autonomous drop at simulation cadence. A bite zeroes life one tick
-- before removal, while expiry counts down and clipping only affects drawing.
start("aquarium", 24)
local tank, spawn_y, eaten = state("tank"), {}
for tick = 1, 30 * 24 do
  update(tick / 30, 1 / 30, idle)
  for _, pellet in ipairs(tank.food) do
    if not spawn_y[pellet] and pellet.life > 1 then
      spawn_y[pellet] = pellet.y
    elseif spawn_y[pellet] and pellet.life == 0 and pellet.y > spawn_y[pellet] and pellet.y < tank.floor - 1 then
      for _, fish in ipairs(tank.fish) do
        if math.abs(fish.x - pellet.x) < 2.5 and math.abs(fish.y - pellet.y) < 1.5 then eaten = pellet end
      end
    end
  end
  if eaten then
    update((tick + 1) / 30, 1 / 30, idle)
    for _, pellet in ipairs(tank.food) do assert(pellet ~= eaten) end
    break
  end
end
assert(eaten, "autonomous sinking pellet must be consumed beside a fish")

-- Observe the same carrier before and after a theft, including the cargo kind.
start("ants")
local field, transferred, delivered = state("field")
local stolen_cargo = {}
for tick = 1, 20 * 32 do
  local cargo = {}
  for _, ant in ipairs(field.ants) do cargo[ant] = ant.carrying end
  update(tick / 20, 1 / 20, idle)
  for carrier, kind in pairs(cargo) do
    if kind and not carrier.carrying and (carrier.stunned_until or 0) > field.time then
      for _, rival in ipairs(field.ants) do
        if rival.colony ~= carrier.colony and not cargo[rival] and rival.carrying == kind
          and rival.escape_until == carrier.stunned_until and math.abs(rival.x - carrier.x) <= 1
          and math.abs(rival.y - carrier.y) <= 1 then
          transferred, stolen_cargo[rival] = true, kind
        end
      end
    end
  end
  for rival, kind in pairs(stolen_cargo) do
    if rival.carrying ~= kind then
      stolen_cargo[rival] = nil -- another theft before reaching home
    elseif rival.x == rival.colony.x and rival.y == rival.colony.y then
      delivered = true
    end
  end
  if delivered then break end
end
assert(transferred, "stolen cargo must transfer to the rival")
assert(delivered, "a rival must bring stolen cargo to its own nest")

local function run_idle(scene, fps, seconds)
  fish_hidden = false
  start(scene)
  local fed, built_trail = false, false
  local sheltered_col, resumed, kelp_behind_fish
  local saw_amber, saw_blue, carried_leaf, delivered_leaf, stolen
  local colony_field = scene == "ants" and state("field")
  local leaf, destination
  local full_berry, small_berry, amber_berry, blue_berry, bug_left, bug_right, bug_spots
  for frame_number = 1, fps * seconds do
    update(frame_number / fps, 1 / fps, idle)
    if scene == "aquarium" then
      fed = fed or count(aquarium_food) > 0
      for index, cell in pairs(frame) do
        local col = index % COLS
        local below = cell[3]
        if below and (below[1] == 9617 or below[1] == 9618) then kelp_behind_fish = true end
        if cell[2] == shell and not sheltered_col then sheltered_col = col end
        if cell[2] == walking_crab and sheltered_col and math.abs(col - sheltered_col) <= 3 then
          resumed = true
        end
      end
    else
      if leaf and colony_field.leaf ~= leaf then
        assert(leaf.x == destination.x and leaf.y == destination.y, "leaf lost before its own nest")
        delivered_leaf, leaf = true, nil
      end
      for index, cell in pairs(frame) do
        if cell[2] == ant_cargo then
          local left, right = frame[index - 1], frame[index + 1]
          fed = fed or (left and (left[2] == ant_body or left[2] == rival_body))
            or (right and (right[2] == ant_body or right[2] == rival_body))
        end
        if cell[1] == 120 and (cell[2] == ant_body or cell[2] == rival_body) then stolen = true end
        if cell[2] == 0xf17b9d then
          full_berry = full_berry or cell[1] == 40
          small_berry = small_berry or cell[1] == 8226
        elseif cell[2] == 0xffafbb then
          local left, right = frame[index - 1], frame[index + 1]
          amber_berry = amber_berry or (left and left[2] == ant_body) or (right and right[2] == ant_body)
          blue_berry = blue_berry or (left and left[2] == rival_body) or (right and right[2] == rival_body)
        elseif cell[2] == 0xdd2739 and cell[1] == 9604 then
          local col = index % COLS
          bug_left = bug_left or col < COLS // 4
          bug_right = bug_right or col >= COLS * 3 // 4
        elseif cell[2] == 0x170e14 and cell[1] == 9679 and cell.background == 0xdd2739 then
          bug_spots = true
        end
        if cell[1] == 10087 and cell[2] == ant_leaf then
          local active = colony_field.leaf
          if active and active.helper then
            assert(active.scout.colony == active.helper.colony)
            leaf, destination = active, active.scout.colony
          end
          local left, right = frame[index - 1], frame[index + 1]
          carried_leaf = carried_leaf or (left and right and left[1] == 111 and right[1] == 111
            and left[2] == right[2] and (left[2] == ant_body or left[2] == rival_body))
        end
        if cell[2] == 0x9b6838 or cell[2] == 0xc08449 or cell[2] == 0xe7a15c then saw_amber = true end
        if cell[2] == 0x4e7386 or cell[2] == 0x6496ad or cell[2] == 0x8dbdd3 then saw_blue = true end
        if cell[1] == 9472 then
          local next_cell = frame[index + 1]
          built_trail = built_trail or (next_cell and next_cell[1] == 9472)
        end
      end
    end
  end
  assert(fed, scene .. " feeding at " .. fps .. " FPS")
  assert(scene ~= "aquarium" or fish_hidden, "foreground cave hides a fish at " .. fps .. " FPS")
  assert(scene ~= "aquarium" or kelp_behind_fish, "kelp remains behind a fish at " .. fps .. " FPS")
  assert(scene ~= "aquarium" or resumed, "crab hides and resumes walking at " .. fps .. " FPS")
  assert(scene ~= "ants" or built_trail, "ant trail at " .. fps .. " FPS")
  assert(scene ~= "ants" or (saw_amber and saw_blue), "both colonies leave trails")
  assert(scene ~= "ants" or (carried_leaf and delivered_leaf), "nestmates carry a leaf home together")
  assert(scene ~= "ants" or stolen, "a rival stuns a carrier while stealing its food")
  assert(scene ~= "ants" or (full_berry and small_berry and amber_berry and blue_berry),
    "both colonies harvest from the shrinking berry")
  assert(scene ~= "ants" or (bug_left and bug_right and bug_spots), "the red and black ladybug crosses the field")
end

for _, fps in ipairs({8, 15}) do
  run_idle("aquarium", fps, 22)
  run_idle("ants", fps, 32)
end

for _, scene in ipairs({"aquarium", "ants"}) do
  COLS, VIS_ROWS = 48, 96
  start(scene, 128)
  update(14, 14, idle)
  assert(next(frame))
  COLS, VIS_ROWS = 4, 3
  update(14, 0, idle)
  assert(not next(frame))
  COLS, VIS_ROWS = 120, 55
  update(15, 1, idle)
  assert(next(frame))
end

print("Aquarium and Ant Trails checks passed for autonomous feeding, click and drag, low FPS, and resizing")
