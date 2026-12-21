local species = { "daisies", "poppies", "cornflowers", "sunflowers", "lavender", "tulips", "roses" }
local bloom_colors = {
  { 0x9ca8d0, 0xeeecff, 0xfff9e8 },
  { 0xc23450, 0xf64b61, 0xff8a66 },
  { 0x5168d6, 0x737fff, 0x9fc1ff },
  { 0xcd752d, 0xffbb39, 0xffe26b },
  { 0x895bc3, 0xb978e4, 0xf1adff },
  { 0xb23173, 0xf950a2, 0xff9fca, 0xb95930, 0xf6a04b, 0xffc97e },
  { 0x9a2644, 0xc9365b, 0xfc637c, 0xab3157, 0xe94e75, 0xff8da4 },
}
local species_by_color = {}
for i, colors in ipairs(bloom_colors) do
  for _, color in ipairs(colors) do species_by_color[color] = i end
end

local function scene(settings, cols, rows, visible)
  local frame, draws = {}, 0
  local env = setmetatable({ COLS = cols, ROWS = rows, VIS_ROWS = visible,
    CELL_WIDTH = 8, CELL_HEIGHT = 15 }, { __index = _G })
  env.scene_value = function(key, fallback)
    if settings[key] == nil then return fallback end
    return settings[key]
  end
  env.clear = function(color)
    assert(color == env.background)
    frame, draws = {}, draws + 1
  end
  env.put = function(x, y, glyph, color)
    assert(math.type(x) == "integer" and x >= 0 and x < env.COLS)
    assert(math.type(y) == "integer" and y >= 0 and y < env.VIS_ROWS and y < env.ROWS)
    assert(#glyph == 1 and glyph:byte() >= 33 and glyph:byte() <= 126)
    assert(math.type(color) == "integer" and color >= 0 and color <= 0xffffff)
    local index = y * env.COLS + x + 1
    assert(not frame[index], "the depth buffer should emit a single winner per cell")
    frame[index] = glyph:byte() << 24 | color
  end
  assert(loadfile("src/discover/bouquet.lua", "t", env))()
  env.init()
  local time = 0
  return function(dt, input)
    time = time + dt
    env.update(time, dt, input)
    return frame, draws
  end, env
end

local function same(a, b)
  for key, value in pairs(a) do if b[key] ~= value then return false end end
  for key, value in pairs(b) do if a[key] ~= value then return false end end
  return true
end

local function flowers(frame)
  local found = {}
  for _, cell in pairs(frame) do
    local kind = species_by_color[cell & 0xffffff]
    if kind then found[kind] = true end
  end
  return found
end

local tuning = { seed = 2026, stems = 15, sway_speed = 0 }
local active, env = scene(tuning, 195, 72, 69)
local first, draws = active(0)
local repeat_scene = scene(tuning, 195, 72, 69)
assert(next(first) and same(first, repeat_scene(0)))
local found = flowers(first)
for i = 1, #species do
  assert(found[i] == (i <= 5 and true or nil), species[i] .. " has an incorrect fallback")
end
local all = scene({ seed = 2026, stems = 15, sway_speed = 0, tulips = 1, roses = 1 }, 195, 72, 69)
found = flowers(all(0))
for i = 1, #species do assert(found[i], species[i] .. " missing from the seven-species mix") end
local still, later_draws = active(1)
assert(first == still and draws == later_draws, "a static bouquet should reuse the last frame")
env.ROWS = env.ROWS + 1
local resized, resize_draws = active(0)
assert(resize_draws == later_draws + 1 and same(first, resized), "a new back buffer must receive the static frame")
tuning.seed = 2147483646
assert(not same(first, active(0)))
tuning.seed = 2026
assert(same(first, active(0)), "reapplying a seed should reproduce its geometry")

local function has_color(frame, color)
  for _, cell in pairs(frame) do if cell & 0xffffff == color then return true end end
  return false
end
for base = 1, 2 do
  tuning.base = base
  local changed = active(0)
  assert(not same(first, changed))
  assert(not has_color(changed, 0x446d7d) and has_color(changed, 0xca705e))
  assert(has_color(changed, 0xb3875a) == (base == 1), "kraft paper should only appear in the wrapped base")
  local independent = scene(tuning, 195, env.ROWS, 69)
  assert(same(changed, independent(0)), "the same seed and base should reproduce the same frame")
end
tuning.base = 0
assert(same(first, active(0)), "switching the base back should restore the original frame")

for _, size in ipairs({ {195, 72}, {110, 125} }) do
  for base = 0, 2 do
    local cols, rows = table.unpack(size)
    local centered = scene({ seed = 2026, stems = 25, sway_speed = 0, base = base, tulips = 1, roses = 1 },
      cols, rows + 3, rows)
    local function expect_balanced(frame)
      local first_row, last_row = rows, -1
      for index in pairs(frame) do
        local row = (index - 1) // cols
        first_row, last_row = math.min(first_row, row), math.max(last_row, row)
      end
      assert(last_row >= 0 and math.abs(first_row - (rows - 1 - last_row)) <= 2,
        "the bouquet should use the visible rows evenly")
    end
    expect_balanced(centered(0))
    expect_balanced(centered(1, { wheel = 2 }))
    expect_balanced(centered(1, { wheel = 20 }))
  end
end

for i = 0, #species do
  local options = { seed = 1771, stems = 5, sway_speed = 0 }
  for j, key in ipairs(species) do options[key] = i == j and 1 or 0 end
  local single = scene(options, 115, 98, 96)
  local frame = single(0)
  assert(next(frame), "foliage and vase should remain when flowers are disabled")
  local kinds = flowers(frame)
  for j = 1, #species do assert((kinds[j] == true) == (i == j)) end
end

local click = { inside = true, pressed = true, released = true, press_x = 95, press_y = 35, drag_x = 95, drag_y = 35 }
assert(same(first, active(1 / 15, click)), "a click must not rotate the camera")
active(1 / 15, { inside = true, pressed = true, down = true,
  press_x = 20, press_y = 30, drag_x = 20, drag_y = 30 })
local rotated = active(1 / 15, { inside = true, released = true, drag_x = 138, drag_y = 44 })
assert(not same(first, rotated), "a drag should orbit even when the release arrives in the same frame")
-- Replay the same unfinished orbit so inertia alone cannot satisfy the zoom check.
local function projection(wheel)
  local view = scene(tuning, 195, 72, 69)
  view(0)
  view(1/15, {inside = true, pressed = true, down = true,
    press_x = 20, press_y = 30, drag_x = 20, drag_y = 30})
  view(1/15, {inside = true, released = true, drag_x = 138, drag_y = 44})
  local frame = view(1, {wheel = wheel})
  local left, right = 195, 0
  for index in pairs(frame) do
    local x = (index - 1) % 195
    left, right = math.min(left, x), math.max(right, x)
  end
  assert(right > left)
  return right - left, frame
end
local normal = projection(0)
assert(projection(2) > normal and projection(-2) < normal, "wheel must change projected width in both directions")
for _, sign in ipairs({1, -1}) do
  local width, limit = projection(sign * 6)
  local _, beyond = projection(sign * 200)
  assert((width - projection(sign * 2)) * sign > 0 and same(limit, beyond), "wheel zoom clamp")
end

tuning.stems, tuning.sway_speed = 25, 100
local windy = active(0)
for _ = 1, 15 do active(1 / 15) end
assert(not same(windy, active(0)), "wind should move the upper stems and flowers")
tuning.sway_speed = 0
active(1)
local frozen = active(1)
assert(same(frozen, active(0.5)), "zero wind should freeze the current pose")

-- Resize in place and exercise clipping at both zoom limits and varied aspect ratios.
for i, size in ipairs({ {1, 1, 0}, {1, 1, 1}, {2, 20, 2}, {70, 185, 181}, {310, 67, 63}, {220, 150, 140} }) do
  env.COLS, env.ROWS, env.VIS_ROWS = table.unpack(size)
  tuning.seed = -50
  tuning.stems = 999
  tuning.base, tuning.tulips, tuning.roses = i % 3, 1, 1
  for _, wheel in ipairs({200, -400}) do
    local frame = active(1 / 8, {wheel = wheel})
    if env.VIS_ROWS > 0 then assert(next(frame), "empty resized bouquet " .. i) end
  end
  active(1 / 8, { inside = true, pressed = true, released = true,
    press_x = 0, press_y = env.ROWS - 1, drag_x = env.COLS - 1, drag_y = 0 })
end

local fast = scene({ sway_speed = 75 }, 150, 80, 77)
local slow = scene({ sway_speed = 75 }, 150, 80, 77)
fast(0)
slow(0)
for _ = 1, 60 do fast(1 / 60) end
for _ = 1, 8 do slow(1 / 8) end
assert(same(fast(0), slow(0)), "wind drift should follow elapsed seconds at either frame rate")
print("Wildflower Bouquet seed, species, bases, camera, wind, and bounds checks passed")
