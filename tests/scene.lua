local path = "dist/scenes/campfire.lua"
local values
local cells, canvas_background
function scene_value(name, default) return values[name] or default end
function clear(bg) cells, canvas_background = {}, bg end
function put(x, y, ch, fg, bg)
  assert(type(fg) == "number")
  x, y = math.floor(x), math.floor(y)
  if 0 <= x and x < COLS and 0 <= y and y < ROWS then
    cells[y * COLS + x] = {ch, fg, bg}
  end
end
function text(x, y, str, fg, bg)
  for _, code in utf8.codes(str) do
    if code ~= 32 then put(x, y, utf8.char(code), fg, bg) end
    x = x + 1
  end
end
function fill(x, y, w, h, ch, fg, bg)
  for j = y, y + h - 1 do
    for i = x, x + w - 1 do put(i, j, ch, fg, bg) end
  end
end
local function count(color)
  local n = 0
  for _, cell in pairs(cells) do if cell[2] == color then n = n + 1 end end
  return n
end
local function begin(settings, w, h)
  values = settings
  COLS, ROWS, VIS_ROWS = w, h + 2, h
  math.randomseed(5)
  dofile(path)
  init()
end
-- Sample only the flame ramp above the logs, excluding coals and sparks.
local function flames(power, speed, gust, frozen)
  begin({fire_power = power, fire_speed = speed, wind = 0, tree_count = 0,
    stars_density = 0, snow_density = 0}, 160, 57)
  local function snapshot()
    local sample, lit = {}, 0
    for y = 33, 47 do
      for x = 68, 92 do
        local cell = cells[y * COLS + x]
        local color = cell and cell[2]
        if color == 0xc23306 or color == 0xe8550c or color == 0xff8420 or color == 0xffad3a then
          lit = lit + 1
          sample[lit] = string.pack("<I2I4", y * COLS + x, color) .. tostring(cell[1])
        end
      end
    end
    return table.concat(sample), lit
  end
  for i = 1, 24 do update(i / 8, 1 / 8) end
  local before = snapshot()
  update(3 + 1/8, frozen and 0 or 1/8, {inside = true, moved = gust, x = 88, y = 44,
    dx = 16, dy = 0, vx = 128, vy = 0})
  local after, lit = snapshot()
  return after, before, lit
end
local moving, previous, lit = flames(1, 1, false)
assert(lit >= 10 and moving ~= previous, "warm flame cells must move above the logs")
assert(flames(0, 1, false) == "" and flames(1, 0, false) == "")
local held, initial = flames(1, 1, false, true)
assert(initial == previous and held == initial, "zero elapsed time freezes flame cells")
local blown, calm = flames(1, 1, true)
assert(calm == previous and blown ~= moving, "crossing the fire must disturb the flames")

local function sky(moon_phase, coverage, shooting)
  return { moon_phase = moon_phase, cloud_coverage = coverage, shooting_stars = shooting,
           snow_density = 0, stars_density = 0, tree_count = 0, fire_power = 0 }
end
for _, size in ipairs({{24, 16}, {160, 57}, {320, 114}}) do
  local crescent, half, full
  for phase = 0, 3 do
    begin(sky(phase, 0, 0), size[1], size[2])
    update(0, 0.125)
    local pixels = count(0xc6d7f0)
    if phase == 0 then assert(pixels == 0)
    elseif phase == 1 then crescent = pixels
    elseif phase == 2 then half = pixels
    else full = pixels end
  end
  assert(crescent > 0 and half > crescent and full > half)
end
for _, fps in ipairs({8, 15}) do
  begin(sky(3, 0.8, 6), 160, 57)
  local cloudy, meteor = false, false
  for frame = 1, fps * 8 do
    update(frame / fps, 1 / fps)
    cloudy = cloudy or count(0x394961) > 0
    meteor = meteor or count(0xddeaff) > 0
  end
  assert(cloudy and meteor)
end
do
  local function render_clouds(size, coverage)
    local settings = sky(0, coverage, 0)
    settings.cloud_size = size
    begin(settings, 240, 57)
    update(0, 0.125)
    return count(0x27334c) + count(0x394961) + count(0x202c42)
  end
  local small = render_clouds(1, 0.6)
  local medium = render_clouds(2, 0.6)
  local large = render_clouds(3, 0.6)
  local mixed = render_clouds(0, 0.6)
  assert(small > 0 and medium > small and large > medium)
  assert(mixed > small and mixed < large and mixed == render_clouds(nil, 0.6))
  assert(render_clouds(3, 0) == 0)
end
begin({ fire_speed = 0 }, 160, 57)
for frame = 1, 20 do update(frame / 8, 0.125) end
assert(count(0x70401f) == 0 and count(0x80502d) == 0)

for season = 0, 3 do
  for _, lights in ipairs({ 0, 1 }) do
    begin({ season = season, weather = 1, fire_power = 0, stars_density = 0,
            tree_count = 6, tree_light_count = 6, tree_lights = lights }, 160, 57)
    update(0, 0.125)
    local bulbs = count(0xffd34e) + count(0xff5148) + count(0x55aaff) + count(0x55ed69)
    assert((bulbs > 0) == (season == 0 and lights == 1))
  end
end

local function upvalue(fn, wanted)
  for i = 1, 80 do
    local name, value = debug.getupvalue(fn, i)
    if name == wanted then return value end
    if not name then break end
  end
  error("Missing scene binding: " .. wanted)
end

do
  local options = { season = 0, weather = 1, time_of_day = 2, tree_lights = 0 }
  begin(options, 160, 57)
  local trees = upvalue(update, "trees")
  local tree = trees[1]
  tree.snowRows = 0
  options.weather, options.snow_density, options.cloud_coverage, options.wind = 0, 0.6, 0.8, -8
  update_conditions()
  update(1, 0.125)
  assert(trees == upvalue(update, "trees") and trees[1] == tree and tree.snowRows == 0)
  assert(upvalue(update_conditions, "weather") == 0)
  options.weather, options.time_of_day = 1, 0
  update_conditions()
  update(2, 0.125)
  assert(tree.snowRows == 0 and upvalue(update_conditions, "weather") == 1)
  assert(upvalue(update_conditions, "timeOfDay") == 0 and canvas_background == 0x070a14)
  options.weather = 0
  update_conditions()
  update(3, 0.125)
  assert(upvalue(update_conditions, "weather") == 0 and canvas_background == 0x070a14)
end

local day_sky = sky(3, 0.8, 6)
day_sky.time_of_day = 1
begin(day_sky, 160, 57)
update(1, 0.125)
assert(count(0xc6d7f0) == 0 and count(0x839ba5) > 0 and count(0xddeaff) == 0)

begin({}, 160, 57)
update(1, 0.125)
local classic = cells
begin({ season = 0, weather = 0, time_of_day = 0, rain_density = 1,
        moon_phase = 0, cloud_coverage = 0, shooting_stars = 0 }, 160, 57)
update(1, 0.125)
for index, cell in pairs(classic) do
  local current = cells[index]
  assert(current and current[1] == cell[1] and current[2] == cell[2] and current[3] == cell[3])
end
for index in pairs(cells) do assert(classic[index]) end

local mouse_update = upvalue(update, "update_mouse_flakes")
local trees = upvalue(update, "trees")
local ground = upvalue(update, "GY")
local tree = assert(trees[1])
local before = tree.snowRows
assert(before > 0)
local x = tree.x + math.floor(tree.width / 2)
local y = ground - tree.h - 1
update(2, 0.125, { inside = true, down = true, pressed = true, moved = false, x = x, y = y, vx = 0, vy = 0 })
assert(tree.snowRows == before - 1 and upvalue(mouse_update, "mouseGatherSuppressed"))
update(2.125, 0.125)
assert(not upvalue(mouse_update, "mouseGatherSuppressed"))

for _, weather in ipairs({0, 1}) do
  local settings = { weather = weather, tree_snow = 0.5, tree_count = 4,
                     snow_density = 1, snow_speed = 2, fire_power = 0 }
  begin(settings, 160, 57)
  local tree = upvalue(update, "trees")[1]
  local flakes = upvalue(upvalue(update, "update_mouse_flakes"), "flakes")
  local original = tree.snowRows
  local gy = upvalue(update, "GY")
  local press = { inside = true, down = true, pressed = true,
                  x = tree.x + tree.halfWidth, y = gy - tree.h }
  local initial_count = #flakes
  if weather == 1 then assert(initial_count == 0) end
  update(0, 0.125, press)
  assert(tree.snowRows == original - 1 and #flakes > initial_count)
  for frame = 1, 320 do update(frame / 8, 0.125) end
  assert(tree.snowRows == original - 1 and #flakes == initial_count)
  local elapsed = 40
  for i = 1, original do
    elapsed = elapsed + 0.125
    update(elapsed, 0.125, press)
    assert(tree.snowRows == math.max(0, original - 1 - i))
    for frame = 1, 128 do
      elapsed = elapsed + 0.125
      update(elapsed, 0.125)
    end
  end
  assert(tree.snowRows == 0)
  settings.tree_shake_power = 0
  begin(settings, 160, 57)
  tree = upvalue(update, "trees")[1]
  assert(tree.snowRows == original)
  update(0, 0.125, press)
  assert(tree.snowRows == original)
end

local function deepest_snow_row()
  local deepest = -1
  for index, cell in pairs(cells) do
    local y = index // COLS
    local snow_color = cell[2] == 0x4b5672 or cell[2] == 0x98a5c2 or cell[2] == 0xf2f6ff
    if snow_color then
      assert(y < VIS_ROWS)
      if y >= upvalue(update, "GY") then
        assert(cell[3] == 0x283146)
        deepest = math.max(deepest, y)
      end
    end
  end
  return deepest
end

for _, fps in ipairs({8, 15}) do
  begin({ fire_power = 0, tree_count = 0, stars_density = 0, snow_speed = 10 }, 160, 57)
  local ambient_depth = -1
  for frame = 1, fps * 3 do
    update(frame / fps, 1 / fps)
    ambient_depth = math.max(ambient_depth, deepest_snow_row())
  end
  assert(ambient_depth == VIS_ROWS - 1)

  begin({ fire_power = 0, stars_density = 0, snow_density = 0, snow_speed = 0.5 }, 160, 57)
  local gy = upvalue(update, "GY")
  local tree = upvalue(update, "trees")[1]
  local shake = { inside = true, down = true, pressed = true,
                  x = tree.x + tree.halfWidth, y = gy - tree.h - 1 }
  update(0, 1 / fps, shake)
  local shaken_depth = -1
  for frame = 1, fps * 22 do
    update(frame / fps, 1 / fps)
    shaken_depth = math.max(shaken_depth, deepest_snow_row())
  end
  assert(shaken_depth > gy)
end

local function shower(weather, season, lighting, density)
  return { season = season, weather = weather, time_of_day = lighting,
           rain_density = density, wind = 4, cloud_coverage = 0.8, tree_lights = 0 }
end

local function check_spring_trunks()
  local root = (upvalue(update, "GY") - 1) * COLS
  local young, mature_left, mature_right, broad = false, false, false, false
  for _, tree in ipairs(upvalue(update, "trees")) do
    local x = tree.x + tree.halfWidth
    local middle, left, right = cells[root + x], cells[root + x - 1], cells[root + x + 1]
    if middle and middle[2] == 0x332a28 then
      young = young or (not left and not right)
    elseif middle and middle[2] == 0x483a35 and left and left[2] == 0x926547
        and right and right[2] == 0x58402f then
      mature_left = mature_left or x < COLS / 2
      mature_right = mature_right or x > COLS / 2
      local bark = cells[root - COLS + x + 2]
      broad = broad or (bark and bark[2] == 0x58402f)
    end
  end
  assert(young and mature_left and mature_right and broad)
end

for _, fps in ipairs({8, 15}) do
  begin(shower(2, 1, 1, 1.4), 160, 57)
  update(1 / fps, 1 / fps)
  assert(canvas_background == 0x576f7b)
  assert(count(0x78b84e) > 0 and count(0xd5e5a0) == 0 and count(0xe6b8cf) > 0 and count(0xa2b4b8) > 0)
  assert(count(0x274d31) > 100)
  assert(count(0x78b84e) + count(0x6da44a) + count(0x6f9d55) + count(0x436e41) + count(0x274d31) > 600)
  assert(count(0x80502d) > 0 and count(0xdce6f5) == 0 and count(0xf2f6ff) == 0)
  assert(count(0xa4c5cf) > 0 and count(0xc3e0df) > 0)
  local wet_ground, first_frame = cells[52 * COLS][3], cells
  update(2 / fps, 1 / fps)
  local moved = false
  for index, cell in pairs(first_frame) do
    if cell[2] == 0xa4c5cf and (not cells[index] or cells[index][2] ~= cell[2]) then moved = true end
  end
  assert(moved)

  begin(shower(1, 1, 1, 1.4), 160, 57)
  update(1 / fps, 1 / fps)
  assert(canvas_background == 0x83b4d2 and count(0x78b84e) > 0 and count(0xf6faf4) > 0)
  assert(count(0x274d31) > 100)
  assert(count(0x78b84e) + count(0x6da44a) + count(0x6f9d55) + count(0x436e41) + count(0x274d31) > 600)
  assert(count(0xa4c5cf) == 0 and count(0xc3e0df) == 0 and count(0xf2f6ff) == 0)
  assert(cells[52 * COLS][3] ~= wet_ground)
  check_spring_trunks()

  begin(shower(0, 1, 1, 1.4), 160, 57)
  update(1 / fps, 1 / fps)
  assert(canvas_background == 0x576f7b and count(0x78b84e) > 0 and count(0xf2f6ff) == 0)
  assert(count(0xa4c5cf) > 0 and count(0xc3e0df) > 0)

  begin(shower(2, 0, 1, 1.4), 160, 57)
  update(1 / fps, 1 / fps)
  assert(canvas_background == 0x576f7b and count(0xdce6f5) > 0 and count(0x78b84e) == 0)
  assert(count(0xf2f6ff) > 0 and count(0xa4c5cf) == 0 and count(0xc3e0df) == 0)

  begin(shower(2, 1, 0, 1.4), 160, 57)
  update(1 / fps, 1 / fps)
  assert(canvas_background == 0x070a14 and count(0x537738) > 0 and count(0xa4c5cf) > 0)
  assert(count(0x6e9d45) == 0 and count(0x825c40) == 0)

  begin(shower(1, 1, 0, 1.4), 160, 57)
  update(1 / fps, 1 / fps)
  assert(canvas_background == 0x070a14 and count(0x4a653a) > 35 and count(0x4a6080) > 0)
  assert(count(0x294632) > 100 and count(0xa4c5cf) == 0)

  local clear_sunset = shower(1, 1, 2, 1.4)
  clear_sunset.moon_phase = 3
  begin(clear_sunset, 160, 57)
  update(1 / fps, 1 / fps)
  local horizon = (upvalue(update, "GY") - 1) * COLS
  local cool = cells[horizon + 2][3]
  local warm = cells[horizon + 135][3]
  assert(canvas_background == 0x263552 and cool < 0x83b4d2 and cool >> 16 < (cool & 255))
  assert(warm >> 16 > 210 and ((warm >> 8) & 255) > 140 and (warm & 255) < 110)
  assert(count(0xc4a2a3) > 0 and count(0xc6d7f0) > 0 and count(0xa4c5cf) == 0)
  local sunset_frame = cells
  clear_sunset.moon_phase, clear_sunset.cloud_coverage = 0, 0
  clear_sunset.tree_count, clear_sunset.fire_power = 0, 0
  begin(clear_sunset, 160, 57)
  update(1 / fps, 1 / fps)
  for index = 0, horizon + COLS - 1 do
    assert(cells[index][3] == sunset_frame[index][3])
  end

  local winter_sunset = shower(1, 0, 2, 1.4)
  winter_sunset.fire_power = 0
  begin(winter_sunset, 160, 57)
  update(1 / fps, 1 / fps)
  local left, right = 2, 135
  local snow = horizon + COLS
  assert(cells[left][3] == cells[right][3])
  local cool_sky, warm_sky = cells[horizon + left][3], cells[horizon + right][3]
  local cool_snow, warm_snow = cells[snow + left][3], cells[snow + right][3]
  assert(canvas_background == 0x111b2c)
  assert(cool_sky >> 16 < (cool_sky & 255) and warm_sky >> 16 > (warm_sky & 255))
  assert(warm_sky >> 16 < 90 and warm_sky >> 16 > cool_sky >> 16)
  assert(cool_snow >> 16 < warm_snow >> 16 and (warm_snow & 255) > 125)
  local trees = upvalue(update, "trees")
  assert(trees[1].snowColor ~= trees[#trees].snowColor)
  assert(count(trees[1].snowColor) > 0 and count(trees[#trees].snowColor) > 0)

  begin(shower(0, 0, 2, 1.4), 160, 57)
  update(1 / fps, 1 / fps)
  assert(canvas_background == 0x111b2c and count(0xdce6f5) > 0)
  assert(count(upvalue(update, "trees")[1].needles) > 0 and count(0xf2f6ff) > 0)

  begin(shower(2, 1, 2, 1.4), 160, 57)
  update(1 / fps, 1 / fps)
  assert(canvas_background == 0x354956)
  for index, cell in pairs(cells) do
    if index < horizon then assert(cell[3] == nil or cell[3] == canvas_background) end
  end
  assert(count(0x6d838e) > 0 and count(0xa4c5cf) > 0 and count(0xc3e0df) > 0)

  begin(shower(1, 2, 1, 1.4), 160, 57)
  update(1 / fps, 1 / fps)
  assert(count(0xffffce) > 40 and count(0xf3bd49) > 0)
  local filled, outlined, overlap, grass = 0, 0, 0, 0
  for index, cell in pairs(cells) do
    local leaves = cell[3] == 0x244932 or cell[3] == 0x183a28
    if leaves then filled = filled + 1 end
    if cell[2] == 0x1f3929 then
      if leaves then
        overlap = overlap + 1
      else
        outlined = outlined + 1
        assert(cell[3] == nil)
      end
    end
    if index >= horizon + COLS and cell[1] == "v" then grass = grass + 1 end
  end
  assert(filled > 400 and outlined > 100 and overlap > 0 and grass > 0 and count(0xdce6f5) == 0)

  begin(shower(0, 2, 1, 1.4), 160, 57)
  update(1 / fps, 1 / fps)
  assert(count(0xffffce) == 0 and count(0xf2f6ff) == 0)
  assert(count(0xa4c5cf) > 0 and count(0xc3e0df) > 0)
  local rainy_leaves = 0
  for _, cell in pairs(cells) do
    if cell[3] == 0x244932 or cell[3] == 0x183a28 then rainy_leaves = rainy_leaves + 1 end
  end
  assert(rainy_leaves == filled)

  begin(shower(1, 2, 2, 1.4), 160, 57)
  update(1 / fps, 1 / fps)
  assert(count(0xffe6a3) > 0 and count(0xffffce) == 0)
  local ground = upvalue(update, "GY")
  local sun_width = {}
  for index, cell in pairs(cells) do
    if cell[2] == 0xffe6a3 then
      local row = index // COLS
      assert(row >= ground - 3 and row < ground)
      sun_width[row] = (sun_width[row] or 0) + 1
    end
  end
  assert(sun_width[ground - 1] > sun_width[ground - 3])
  begin(shower(1, 2, 0, 1.4), 160, 57)
  update(1 / fps, 1 / fps)
  assert(count(0xffe6a3) == 0 and count(0xffffce) == 0 and count(0x28422e) > 100)

  begin(shower(1, 3, 1, 1.4), 160, 57)
  update(1 / fps, 1 / fps)
  assert(canvas_background == 0x688493 and count(0xe6ca8d) > 40 and count(0xffffce) == 0)
  local function is_falling_leaf(cell)
    return cell and (cell[2] == 0xbe873e or cell[2] == 0xad642f or cell[2] == 0x964737)
  end
  local foliage, frames, carpet = {}, 0, 0
  for index, cell in pairs(cells) do
    local row = index // COLS
    if cell[2] == 0xe6ca8d then assert(row >= ground * 0.35 and row < ground * 0.6) end
    if cell[3] then foliage[cell[3]] = true end
    if (cell[2] == 0x513922 or cell[2] == 0x50342a or cell[2] == 0x452a29) and not cell[3] then
      frames = frames + 1
    end
    if row >= ground and is_falling_leaf(cell) then carpet = carpet + 1 end
  end
  assert(foliage[0x745426] and foliage[0x754727] and foliage[0x713a2e])
  assert(frames > 100 and carpet > 0)
  local leaves_before = cells
  for frame = 2, fps do update(frame / fps, 1 / fps) end
  local drifted = false
  for index, cell in pairs(cells) do
    if index < ground * COLS and is_falling_leaf(cell) and not is_falling_leaf(leaves_before[index]) then
      drifted = true
    end
  end
  assert(drifted)

  begin(shower(0, 3, 2, 1.4), 160, 57)
  update(1 / fps, 1 / fps)
  assert(canvas_background == 0x303f49 and count(0xa4c5cf) > 0 and count(0xc3e0df) > 0)
  assert(count(0xe6ca8d) == 0 and count(0xd9a66d) == 0 and count(0xf2f6ff) == 0)

  begin(shower(1, 3, 2, 1.4), 160, 57)
  update(1 / fps, 1 / fps)
  local autumn_sun = 0
  for index, cell in pairs(cells) do
    if cell[2] == 0xd9a66d then
      local row = index // COLS
      assert(row >= ground - 3 and row < ground)
      autumn_sun = autumn_sun + 1
    end
  end
  assert(autumn_sun > 0 and cells[(ground - 1) * COLS + 126][3] >> 16 < 200)

  begin(shower(1, 3, 0, 1.4), 160, 57)
  update(1 / fps, 1 / fps)
  assert(count(0xe6ca8d) == 0 and count(0xd9a66d) == 0 and count(0x513922) == 0)
  assert(count(0x2f2822) > 0)

  begin(shower(2, 1, 1, 0), 160, 57)
  update(1 / fps, 1 / fps)
  assert(count(0xa4c5cf) == 0 and count(0xc3e0df) == 0)
end
for _, size in ipairs({{24, 16}, {320, 114}}) do
  begin(shower(2, 1, 1, 5), size[1], size[2])
  update(1, 0.125)
end

for _, weather in ipairs({1, 2}) do
  for _, wind in ipairs({-6, 6}) do
    local options = shower(weather, 3, 1, 1.4)
    options.wind, options.fire_power = wind, 0
    begin(options, 160, 57)
    local draw = upvalue(update, "draw_shaken_leaves")
    local released = upvalue(draw, "shakenLeaves")
    local trees = upvalue(update, "trees")
    local tree = trees[#trees]
    local gy = upvalue(update, "GY")
    local size = #tree.canopy
    local press = { inside = true, down = true, pressed = true, x = tree.x + tree.halfWidth, y = gy - 1 }
    update(0, 0.125, press)
    local burst = #released
    assert(burst > 0 and tree.leafShakeAt == 0)
    for _, leaf in ipairs(released) do assert(leaf.drift * wind > 0 and leaf.speed > 0) end
    press.pressed = false
    update(0.125, 0.125, press)
    assert(#released == burst)
    press.pressed = true
    for i = 1, 20 do update(i * 0.125, 0.125, press) end
    assert(#released == 144 and #tree.canopy == size)
    update(60, 0.125)
    assert(#released == 0)
    press.inside = false
    update(61, 0.125, press)
    assert(#released == 0)
    press.inside = true
    press.x = 0
    update(62, 0.125, press)
    assert(#released == 0)
    press.x = tree.x + tree.halfWidth
    update(63, 0.125, press)
    assert(#released == burst and tree.leafShakeAt == 63)
  end
end

local no_shake = shower(1, 3, 1, 1.4)
no_shake.tree_shake_power = 0
begin(no_shake, 160, 57)
local draw = upvalue(update, "draw_shaken_leaves")
local tree = upvalue(update, "trees")[1]
update(1, 0.125, { inside = true, down = true, pressed = true,
                  x = tree.x + tree.halfWidth, y = upvalue(update, "GY") - 1, vx = 0, vy = 0 })
assert(#upvalue(draw, "shakenLeaves") == 0 and not tree.leafShakeAt)

print("Scene checks passed for all four seasons, seasonal weather, sky, fire, and tree input at 8/15 FPS")
