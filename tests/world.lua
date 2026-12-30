local function upvalue(fn, wanted)
  local i = 1
  while true do
    local name, value = debug.getupvalue(fn, i)
    if name == wanted then return value end
    assert(name, "missing " .. wanted)
    i = i + 1
  end
end

local expected_palette = string.pack("<I4I4I4I4I4I4I4I4",
  0xa99b73, 0x347697, 0x286491, 0x65979b, 0xb7a27c, 0x978a6c, 0x839253, 0x5f8345)

local function start(machine, timestamp, start_time)
  local env = setmetatable({VIEW_WIDTH = 1920, VIEW_HEIGHT = 1080}, {__index = _G})
  local result = {paints = 0, changes = 0}
  env.terrain_world_ready = function(generation) result.ready = generation end
  env.scene_value = function(name, fallback) return name == "world_generation" and result.generation or fallback end
  env.os = {getenv = function(name) assert(name == "COMPUTERNAME"); return machine end,
    time = function() return timestamp end}
  env.terrain_raster = function(w, h, left, near, columns, rows, mesh)
    assert(w > 0 and h > 0 and #mesh == columns * rows * 8)
    return {w = w, h = h, mesh = mesh, near = near, far = near + (rows - 1) * 2}
  end
  local clock = 0
  env.terrain_clock = function() clock = clock + (result.clock_step or 1e-8); return clock end
  env.terrain_draw = function(mesh, x, z, water, palette)
    assert(#palette == 32 and z >= mesh.near and z + 228 <= mesh.far)
    assert(palette == expected_palette, "incorrect water and bank palette")
    result.mesh = mesh.mesh
    local signature = 0
    for id, color in pairs(water) do signature = signature ~ ((id * 16777619) + color) end
    local draw_inputs = string.pack("<i8i8i8i4i4", math.floor(x * 10000 + 0.5), math.floor(z * 10000 + 0.5),
      signature, mesh.w, mesh.h) .. palette
    if draw_inputs ~= result.draw_inputs then result.changes = result.changes + 1 end
    result.draw_inputs, result.paints = draw_inputs, result.paints + 1
    result.camera_z = z
  end
  assert(loadfile("src/discover/world.lua", "t", env))()
  env.init()
  env.update(start_time, 0)
  assert(result.paints == 0 and result.ready == nil, "loading a world must leave generation to playback frames")
  result.clock_step = 0.006
  env.update(start_time + 0.01, 0.01)
  assert(result.paints == 0 and result.ready == nil, "the first world must honor the frame budget")
  result.clock_step = 1e-8
  env.update(start_time + 0.02, 0.01)
  assert(result.paints == 1 and result.ready == 0)
  return env, result, upvalue(env.update, "world")
end

local env, result, world = start("fixture-a", 1765000000, 0.135)
local other_env, other, other_world = start("fixture-a", 1765000000, 0.135)
assert(world.seed == other_world.seed and result.mesh == other.mesh and result.draw_inputs == other.draw_inputs)
local _, _, later = start("fixture-a", 1765000000, 0.136)
local _, _, another_machine = start("fixture-b", 1765000000, 0.135)
local _, _, another_second = start("fixture-a", 1765000001, 0.135)
assert(later.seed ~= world.seed and another_machine.seed ~= world.seed and another_second.seed ~= world.seed)

local function advance(scene, seconds, fps)
  for i = 1, seconds * fps do scene.update(i / fps, 1 / fps) end
end

local opening = result.draw_inputs
advance(env, 1, 15)
assert(result.paints == 16 and result.changes > 2 and result.draw_inputs ~= opening,
  "movement must update inside a simulated year")
advance(other_env, 1, 8)
assert(other.paints == 9 and other.mesh == result.mesh and other.draw_inputs == result.draw_inputs, "FPS changed the end-of-year draw inputs")
local fast_env, fast = start("fixture-a", 1765000000, 0.135)
advance(fast_env, 1, 60)
assert(fast.paints == 61 and fast.mesh == result.mesh and fast.draw_inputs == result.draw_inputs, "60 FPS did not render each update at the same pace")
advance(env, 22, 15)
advance(other_env, 22, 8)
assert(result.mesh == other.mesh and result.draw_inputs == other.draw_inputs and math.abs(upvalue(env.update, "elapsed") - 23) < 1e-8)
local previous, previous_mesh = result.draw_inputs, result.mesh
local pre_resize = result.camera_z
env.update(23, 0)
assert(previous == result.draw_inputs and previous_mesh == result.mesh)
env.VIEW_WIDTH, env.VIEW_HEIGHT = 1080, 1920
env.update(23, 0)
assert(result.draw_inputs == previous and result.mesh == previous_mesh)
assert(result.camera_z == pre_resize and not upvalue(env.update, "resizing"))
result.clock_step = 0.006
env.update(23.01, 0.01)
assert(upvalue(env.update, "view").screen_width == 1920 and upvalue(env.update, "resizing"),
  "resizing must keep drawing the previous strip while the new size is prepared")
result.clock_step = 1e-8
env.update(23.02, 0.01)
assert(upvalue(env.update, "world") == world and upvalue(env.update, "view").screen_width == 1080)
assert(math.abs(result.camera_z - pre_resize - 0.033) < 1e-8, "resizing changed the flight pace")

result.generation = 1796635200000001
result.clock_step = 0.006
env.update(23.1, 0.1)
assert(upvalue(env.update, "world") == world and result.camera_z > pre_resize,
  "the current wallpaper should keep playing while a new world is built")
local poll_replacement = upvalue(env.update, "poll_replacement")
local superseded = assert(upvalue(poll_replacement, "replacement")).work
assert(coroutine.status(superseded) == "suspended")
result.generation = result.generation + 1
env.update(23.2, 0.1)
assert(coroutine.status(superseded) == "dead" and upvalue(env.update, "world") == world,
  "another request should cancel work on the older one")
local before_pause = result.paints
env.update(23.2, 0)
assert(result.paints == before_pause and upvalue(env.update, "world") == world)

result.clock_step = 1e-8
env.update(23.3, 0.1)
local replacement = upvalue(env.update, "world")
assert(replacement.seed ~= world.seed and upvalue(env.update, "elapsed") == 0 and result.camera_z == replacement.opening.anchor)
assert(result.ready == result.generation)
other.generation = result.generation
other_env.update(42, 0)
assert(upvalue(other_env.update, "world") == other_world, "a paused display should keep its old world")
other_env.update(42.1, 0.1)
assert(upvalue(other_env.update, "world").seed == replacement.seed)

local start_view_job = upvalue(env.update, "start_view_job")
local make_view = upvalue(start_view_job, "make_view")
local make_reach = upvalue(make_view, "make_reach")
local draw_reach = upvalue(upvalue(env.update, "draw"), "draw_reach")
local neck_width = upvalue(make_reach, "neck_width")
local oxbow_level = upvalue(draw_reach, "oxbow_level")
local oxbow_infill = upvalue(draw_reach, "oxbow_infill")
local oxbow_regrowth = upvalue(draw_reach, "oxbow_regrowth")
local channel_point = upvalue(neck_width, "channel_point")
local elevation = upvalue(make_view, "elevation") -- Terrain can be sampled well beyond the camera.
-- Values from the uncached sampler. Equal-seed flyovers alone can repeat the
-- same wrong terrain when two seeds share a slot or the cell changes on one axis.
local noise = upvalue(upvalue(elevation, "land_height"), "noise")
for _, sample in ipairs({
  {1, -2.75, 4.125, 0.18322367762425248},
  {1, -2.5, 4.875, 0.45745514510397733},
  {65, -2.5, 4.875, 0.91813806783020158},
  {65, -1.5, 4.875, 0.71525685014337159},
  {65, -1.5, 5.875, 0.26509667522384528},
}) do
  assert(math.abs(noise(sample[1], sample[2], sample[3]) - sample[4]) < 1e-14,
    "terrain noise reused a stale seed or cell")
end
for _, z in ipairs({-150000, -780, 940, 180000}) do
  assert(elevation(world, 3800, z) > 0)
end
local humid, dry
for cell = -20, 20 do
  local reach = make_reach(world, cell)
  assert(reach.cutoff and reach.cutoff < 45)
  assert(neck_width(world, reach, reach.migration) < neck_width(world, reach, 0))
  local x, z = channel_point(world, reach, 1, reach.migration)
  local nx, nz = channel_point(world, make_reach(world, cell + 1), 0, 0)
  assert(math.abs(x - nx) + math.abs(z - nz) < 1e-8, "channel did not join the next reach")
  if reach.humidity > 0.69 then humid = reach end
  if reach.humidity < 0.41 then dry = reach end
end
assert(humid and dry and oxbow_level(humid, humid.cutoff + 65) > 0.8 and oxbow_level(dry, dry.cutoff + 65) < 0.12)
local function marks(reach, age)
  local viewport = {water = {}, visible = setmetatable({}, {__index = function() return true end})}
  draw_reach(world, viewport, reach, reach.cutoff + age)
  local count = {0, 0, 0, 0, 0, 0, 0, 0}
  for _, color in pairs(viewport.water) do count[color] = count[color] + 1 end
  return count
end
local dry_floor, wet_lake = marks(dry, 65), marks(humid, 65)
assert(dry_floor[5] > wet_lake[5] and wet_lake[4] > dry_floor[4],
  "the dry reach should leave sediment and the humid reach should keep shallow water")
assert(oxbow_infill(humid, humid.cutoff) == 0 and oxbow_infill(humid, humid.cutoff + 10) < 0.06)
assert(oxbow_infill(humid, humid.cutoff + 65) < oxbow_infill(humid, humid.cutoff + 450))
local old_lake, old_floor = marks(humid, 450), marks(dry, 450)
assert(old_lake[2] + old_lake[4] > 0 and old_lake[2] + old_lake[4] < (wet_lake[2] + wet_lake[4]) * 0.65,
  "infill should shrink a humid oxbow over time while leaving a wet remnant")
assert(old_floor[2] + old_floor[4] == 0 and old_floor[5] + old_floor[6] > 0,
  "a dry oxbow should leave a weathered trace after centuries")
local early_lake, early_floor = marks(humid, 1), marks(dry, 1)
assert(early_lake[7] + early_lake[8] + early_floor[7] + early_floor[8] == 0,
  "newly abandoned channels cannot have mature growth")
assert(old_lake[8] > 0 and old_lake[7] == 0 and old_lake[5] + old_lake[6] > 0,
  "a wet remnant should have marsh growth and visible silt")
assert(old_floor[7] > 0 and old_floor[8] == 0,
  "dry exposed sediment should grow grass")
local marsh, grass = oxbow_regrowth(humid, humid.cutoff + 4, 0)
assert(marsh == 0 and grass == 0, "growth must wait until after the cutoff seals")

local surface_color = upvalue(make_view, "surface_color")
local temperature = upvalue(surface_color, "temperature")
local ground_cover = upvalue(surface_color, "ground_cover")
local dry_grass, dry_forest = ground_cover(0.52, 0.26, 0)
local meadow, meadow_forest = ground_cover(0.52, 0.46, 0)
local _, forest = ground_cover(0.52, 0.75, 0)
local cold_grass, cold_forest = ground_cover(0.13, 0.75, 0)
local cliff_grass, cliff_forest = ground_cover(0.52, 0.75, 0.9)
assert(dry_grass == 0 and dry_forest == 0)
assert(meadow > 0.9 and meadow_forest == 0 and forest > 0.95)
assert(cold_grass < 0.01 and cold_forest == 0 and cliff_grass < 0.2 and cliff_forest == 0)
assert(surface_color(world, 0, 0, 8, 0.5, 0, 0, 0.2) == surface_color(world, 0, 0, 8, 0.5, 0, 0, 0.8),
  "a pond bed's color must remain independent of vegetation")
local regional_temperature = upvalue(temperature, "regional_temperature")
local make_world = upvalue(upvalue(env.update, "poll_replacement"), "make_world")
local land_height = upvalue(elevation, "land_height")
local pond_site = upvalue(upvalue(elevation, "pond"), "pond_site")
local pond_water = upvalue(upvalue(env.update, "draw"), "pond_water")
local watershed = upvalue(make_view, "watershed")
local stream_ribbon = upvalue(make_view, "stream_ribbon")
local ribbon_key = upvalue(stream_ribbon, "key")
local visible = setmetatable({}, {__index = function() return true end})
local ribbon = {water = {}, visible = visible, heights = setmetatable({}, {__index = function() return 7 end})}
stream_ribbon(ribbon, 1, 0, 15, 14, 1.51, 8, 7, 0.24)
for z = 0, 14, 2 do
  assert(ribbon.water[ribbon_key(z + 1, z)] == 2, "a diagonal tributary lost a raster row")
end
ribbon.water = {}
ribbon.heights[ribbon_key(8, 0)] = 9
stream_ribbon(ribbon, 0, 0, 16, 0, 1.51, 8, 7, 0.24)
assert(not ribbon.water[ribbon_key(8, 0)], "the water ribbon painted over an exposed rise")
local downhill = upvalue(upvalue(watershed, "solve_drainage"), "downhill")
local pond_spill = upvalue(make_view, "pond_spill")
local river_stage = upvalue(draw_reach, "river_stage")
local stain = upvalue(draw_reach, "stain")
assert(not downhill(function(x) return 2 + math.sin(math.pi * x / 2) - x / 2 end, 0, 0, 2, 0, 2, 1),
  "a lower endpoint must not hide an uphill section")
assert(not downhill(function() return 2 end, 0, 0, 3, 0, 2, 2), "still water should not become an outlet")
assert(downhill(function(x) return 2 - x / 2 end, 0, 0, 3, 0, 2, 0.5))
local bank = {visible = {[0] = true}, heights = {[0] = 45}, water = {}}
stain(bank, 0, 0, 2, 3, 1, 8)
assert(not bank.water[0], "a river brush must not reach high ground")
bank.heights[0] = 7
stain(bank, 0, 0, 2, 3, 1, 8)
assert(bank.water[0] == 3, "the same brush should cover low ground")
for material = 2, 4 do
  bank.water[0] = material
  stain(bank, 0, 0, 2, 5, 6, 8)
  assert(bank.water[0] == material, "deposits must not cover an existing water surface")
  stain(bank, 0, 0, 2, 7, 8, 8)
  assert(bank.water[0] == material, "regrowth must not cover an existing water surface")
end
for cell = -3, 3 do
  local reach = make_reach(world, cell)
  for i = 1, 20 do
    assert(river_stage(reach, i / 20) > river_stage(reach, (i - 1) / 20), "river level rose downstream")
  end
  assert(math.abs(river_stage(reach, 1) - river_stage(make_reach(world, cell + 1), 0)) < 1e-8)
end
local plains, peaks, samples = 0, 0, 0
local cool, warm = 1, 0
local terrain_ponds = 0
local wet_spills = 0
local warm_first, cold_first = 0, 0
for seed = 1, 8 do
  local terrain = make_world(seed)
  for z = -135, 135, 15 do
    for x = -180, 180, 15 do
      local temp = temperature(terrain, x, z, 8)
      assert(temp > 0.40 and temp < 0.60, "the opening lowland should be temperate")
      assert(temperature(terrain, x, z, 70) < temp - 0.30, "high summits need to be substantially colder")
    end
  end
  local opening_heat = regional_temperature(terrain, -38, 0)
  local first_region = regional_temperature(terrain, -38, terrain.climate_span)
  local second_region = regional_temperature(terrain, -38, terrain.climate_span * 2)
  assert(opening_heat == 0.5 and (first_region - 0.5) * (second_region - 0.5) < 0,
    "the flight should cross distinct warm and cold regions")
  if first_region > 0.75 then warm_first = warm_first + 1
  elseif first_region < 0.25 then cold_first = cold_first + 1 end
  local previous_heat = opening_heat
  local changing = 0
  for z = 4, math.floor(terrain.climate_span), 4 do
    local heat = regional_temperature(terrain, -38, z)
    local delta = math.abs(heat - previous_heat)
    assert(delta < 0.009, "the regional climate changed abruptly along the flight")
    if delta > 0.001 then changing = changing + 1 end
    previous_heat = heat
  end
  assert(changing > 30, "the temperature shift should take place over a broad zone")
  for z = -2400, 2400, 160 do
    for x = -2400, 2400, 160 do
      local height = land_height(terrain, x, z)
      samples = samples + 1
      if height < 21 then plains = plains + 1 end
      if height > 46 then peaks = peaks + 1 end
      local temp = temperature(terrain, x, z, 8)
      cool, warm = math.min(cool, temp), math.max(warm, temp)
    end
  end
  for z = -4, 4 do
    for x = -4, 4 do
      local site = pond_site(terrain, x, z)
      if site then
        terrain_ponds = terrain_ponds + 1
        assert(elevation(terrain, site.x, site.z) < site.level)
        assert(pond_water(site, 0) ~= pond_water(site, 5), "a basin should respond to changing recharge")
        local spill = pond_spill(terrain, site)
        if spill then
          assert(spill.level >= 1 and spill.height >= spill.path[#spill.path].height)
          for i = spill.lip, #spill.path - 1 do
            local a, b = spill.path[i], spill.path[i + 1]
            assert(downhill(function(x, z) return elevation(terrain, x, z) end,
              a.x, a.z, b.x, b.z, a.height, b.height), "pond outlet climbed above the spill point")
          end
          local spills, stays = false, false
          for t = 0, 80 do
            if pond_water(site, t) >= spill.level then spills = true else stays = true end
          end
          if spills and stays then wet_spills = wet_spills + 1 end
        end
      end
    end
  end
end
assert(plains > samples * 0.65 and peaks > 0 and peaks < samples * 0.10, "expected mostly plains with rare peaks")
assert(cool < 0.34 and warm > 0.66 and terrain_ponds > 10)
assert(warm_first > 0 and cold_first > 0, "seeds should support warmer and colder departures")
assert(wet_spills > 0, "at least one generated pond should rise over a rim and drop below it again")

local streams = watershed(world, -150, 150, -110, 125)
local outgoing = {}
local joins = 0
for _, s in ipairs(streams) do
  assert(downhill(function(x, z) return elevation(world, x, z) end, s.x, s.z, s.tx, s.tz, s.h, s.th),
    "generated tributary climbs the terrain")
  outgoing[s.x .. ":" .. s.z] = s
  if s.joins then joins = joins + 1 end
end
local linked = 0
for _, s in ipairs(streams) do
  local downstream = outgoing[s.tx .. ":" .. s.tz]
  if downstream then
    assert(downstream.flow >= s.flow, "runoff should accumulate downstream up to the display cap")
    linked = linked + 1
  end
end
assert(linked > 0 and joins > 0, "expected a connected tributary network")

local function segment_index(list)
  local index = {}
  for _, segment in ipairs(list) do index[segment.x .. ":" .. segment.z] = segment end
  return index
end

-- Load the same area in a different order with a fresh cache. Cell coordinates,
-- receivers, and discharge have to agree even when tributaries leave a region.
local wide = watershed(make_world(world.seed), -190, 185, -143, 191)
local narrow_map = make_world(world.seed)
watershed(narrow_map, -240, -98, -131, 80)
local narrow_streams = watershed(narrow_map, -125, 125, -95, 155)
local narrow = segment_index(narrow_streams)
local matched, crossed = 0, 0
for _, s in ipairs(wide) do
  if s.x >= -125 and s.x <= 125 and s.z >= -95 and s.z <= 155 then
    local other = assert(narrow[s.x .. ":" .. s.z], "a tributary vanished at the query edge")
    assert(s.tx == other.tx and s.tz == other.tz and s.flow == other.flow and s.joins == other.joins,
      "loading regions in a different order changed a watershed")
    matched = matched + 1
    if s.x // 96 ~= s.tx // 96 or s.z // 96 ~= s.tz // 96 then crossed = crossed + 1 end
  end
end
assert(matched == #narrow_streams, "the smaller query invented new tributaries")
assert(matched > 10 and crossed > 0, "the fixture must contain a tributary crossing a region boundary")

local cache_key = upvalue(watershed, "key")
local cache_world = make_world(world.seed)
local cached = watershed(cache_world, -96, -1, 0, 95)
local first_key = cache_key(-1, 0)
assert(cache_world.drainage[first_key])
for i = 1, 47 do
  local id = cache_key(i, 100)
  cache_world.drainage[id] = {}
  cache_world.drainage_order[#cache_world.drainage_order + 1] = id
end
watershed(cache_world, 0, 95, 0, 95)
assert(#cache_world.drainage_order == 48 and not cache_world.drainage[first_key])
local rebuilt = watershed(cache_world, -96, -1, 0, 95)
assert(#cached > 0 and #cached == #rebuilt, "eviction changed the number of tributaries")
for i, s in ipairs(cached) do
  local after = rebuilt[i]
  assert(s.x == after.x and s.z == after.z and s.tx == after.tx and s.tz == after.tz and s.flow == after.flow,
    "regenerating an evicted drainage region changed it")
end

local view_world = make_world(world.seed)
local draw = upvalue(env.update, "draw")
local raster = env.terrain_raster
env.terrain_raster = function(w, h, left, near, columns, rows, mesh)
  local strip = raster(w, h, left, near, columns, rows, mesh)
  strip.terrain_rows = {}
  for z = 0, 180, 12 do
    local offset = ((z - near) // 2 * columns - left - 180) * 8
    strip.terrain_rows[z] = mesh:sub(offset + 1, offset + 360 * 8)
  end
  return strip
end
local first_view = make_view(view_world, 960, 540, 0, -99)
draw(view_world, first_view, 65)
local first_inputs, first_mesh = result.draw_inputs, result.mesh
local following = make_view(view_world, 960, 540, 3, -18)
draw(view_world, following, 65)
for z, samples in pairs(first_view.terrain.terrain_rows) do
  assert(samples == following.terrain.terrain_rows[z], "ground cover changed at shared world coordinates")
end
env.terrain_raster = raster
local shared_water = 0
for coordinate in pairs(first_view.heights) do
  if following.heights[coordinate] then
    assert(first_view.water[coordinate] == following.water[coordinate], "the same terrain sample changed water across views")
    if first_view.water[coordinate] then shared_water = shared_water + 1 end
  end
end
assert(shared_water > 50, "expected the views to share a substantial stretch of river")
view_world.drainage, view_world.drainage_order = {}, {}
local revisit = make_view(view_world, 960, 540, 0, -99)
draw(view_world, revisit, 65)
assert(result.mesh == first_mesh and result.draw_inputs == first_inputs, "rebuilding a region reset its river or pond history")

local opening_reach = upvalue(upvalue(env.update, "poll_replacement"), "opening_reach")
for seed = 1, 64 do
  local map = make_world(seed)
  local opening = opening_reach(map)
  local reach = make_reach(map, opening.cell)
  local _, bend_z = channel_point(map, reach, 0.5, reach.migration)
  assert(opening.cutoff >= 10 and opening.cutoff <= 35)
  local look_ahead = bend_z - (opening.anchor + opening.cutoff * 1.65)
  assert(look_ahead > 70 and look_ahead < 81, "the opening lost its featured bend at cutoff")
end
local _, initial, initial_world = start("flight-fixture", 1765000000, 0.135)
assert(initial.camera_z == initial_world.opening.anchor)
local flight_env, flight = start("flight-fixture", 1765000000, 0.135)
flight.clock_step = 0.004
flight_env.update(0.5, 0.5)
local job = assert(upvalue(flight_env.update, "pending"))
assert(job.work and not job.ready, "prefetch should yield when it runs out of time")
flight.clock_step = 1e-6
local handoffs, anchor = 0, upvalue(flight_env.update, "view").anchor
for i = 2, 170 do
  local previous_z = flight.camera_z
  flight_env.update(i * 0.5, 0.5)
  assert(math.abs(flight.camera_z - previous_z - 0.825) < 1e-8, "the camera stopped or snapped at a patch boundary")
  local active = upvalue(flight_env.update, "view").anchor
  if active ~= anchor then handoffs, anchor = handoffs + 1, active end
end
assert(handoffs == 2, "85 seconds should cross two prepared strips")
assert(math.abs(upvalue(flight_env.update, "elapsed") - 85) < 1e-8)
print(("World checks passed for %d flyover handoffs, %d cross-region channels, smooth climate transitions and %d pond spillways"):
  format(handoffs, crossed, wet_spills))
