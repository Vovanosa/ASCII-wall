-- A flyover of a continuous, coordinate-generated river valley.
local min, max, abs, floor, sqrt = math.min, math.max, math.abs, math.floor, math.sqrt
local sin, cos, pi = math.sin, math.cos, math.pi
local pack, concat = string.pack, table.concat
local clamp = function(t) return max(0, min(1, t)) end
local function mix(a, b, t) return a + (b - a) * t end
local function smooth(t) return t * t * (3 - 2 * t) end
local function key(x, z) return (x << 32) | (z & 0xffffffff) end
local world, view, elapsed, generation, camera_z, pending, replacement, resizing

local function random_at(seed, x, z)
  local h = (seed * 0x9e3779b1 + x * 0x85ebca77 + z * 0xc2b2ae3d) & 0xffffffff
  h = ((h ~ (h >> 16)) * 0x7feb352d) & 0xffffffff
  h = ((h ~ (h >> 15)) * 0x846ca68b) & 0xffffffff
  return ((h ~ (h >> 16)) & 0xffffff) / 0xffffff
end

-- Adjacent terrain samples usually share all four corners. Keep one cell per
-- seed slot, bounded across strip changes and regeneration of the world.
local noise_cells = {}
local function noise(seed, x, z)
  local ix, iz = floor(x), floor(z)
  local slot = seed & 63
  local cell = noise_cells[slot]
  if not cell then cell = {}; noise_cells[slot] = cell end
  if cell.seed ~= seed or cell.x ~= ix or cell.z ~= iz then
    cell.seed, cell.x, cell.z = seed, ix, iz
    cell.top, cell.bottom = random_at(seed, ix, iz), random_at(seed, ix, iz + 1)
    cell.dx_top = random_at(seed, ix + 1, iz) - cell.top
    cell.dx_bottom = random_at(seed, ix + 1, iz + 1) - cell.bottom
  end
  local tx, tz = smooth(x - ix), smooth(z - iz)
  local top = cell.top + cell.dx_top * tx
  local bottom = cell.bottom + cell.dx_bottom * tx
  return top + (bottom - top) * tz
end

local function session_seed(t, requested)
  -- The local machine name is used only as input to this in-memory hash.
  local started = requested and string.format("%.0f", requested) or (os.time() .. ":" .. string.format("%.9f", t))
  local source = (os.getenv("COMPUTERNAME") or "") .. ":" .. started
  local hash = 2166136261
  for i = 1, #source do hash = ((hash ~ source:byte(i)) * 16777619) & 0xffffffff end
  return hash
end

local function pixel(r, g, b, light)
  return pack("<I4", (floor(min(255, r * light)) << 16) | (floor(min(255, g * light)) << 8) | floor(min(255, b * light)))
end

local palette = {{78, 111, 143}, {107, 136, 146}, {145, 151, 121}, {172, 147, 108}, {181, 111, 79}}
local water_colors = {
  pixel(169, 155, 115, 1), -- damp bank
  pixel(52, 118, 151, 1),
  pixel(40, 100, 145, 1),
  pixel(101, 151, 155, 1), -- shallow oxbow
  pixel(183, 162, 124, 1), -- dry channel floor
  pixel(151, 138, 108, 1), -- weathered silt at the edge of the old channel
  pixel(131, 146, 83, 1), -- grass growing on exposed sediment
  pixel(95, 131, 69, 1), -- reeds and sedges on the wet margin
}
local REACH_LENGTH = 72
local function valley_x(map, z)
  return -38 + 11 * sin(z / 42 + map.phase) + 7 * sin(z / 94 + map.phase * 2)
end

local function valley_floor(z) return 7 + 3 * math.atan(z / 90) end

local function moisture(map, x, z)
  return 0.26 + 0.62 * noise(map.seed + 74, x / 151, z / 127)
end

local function climate_band(map, band)
  if band == 0 then return 0.50 end
  if band == 1 then return map.first_climate end
  if band == 2 or band == -1 then return 1 - map.first_climate end
  return 0.20 + 0.60 * random_at(map.seed + 62, band, 0)
end

local function regional_temperature(map, x, z)
  -- Climate bands span several views. World-space warping bends their edges
  -- without tying the temperature to the camera or the watershed strips.
  local bend = 94 * (noise(map.seed + 50, x / 530, z / 780) - map.climate_origin)
  local position = (z + x * map.climate_tilt + bend) / map.climate_span
  local band = floor(position)
  local transition = smooth(clamp((position - band - 0.27) / 0.53))
  return mix(climate_band(map, band), climate_band(map, band + 1), transition)
end

local function temperature(map, x, z, height)
  local local_offset = noise(map.seed + 59, x / 59, z / 63) - 0.5
  local elevation_cooling = 0.39 * smooth(clamp((height - 13) / 58))
  return clamp(regional_temperature(map, x, z) + local_offset * 0.05 - elevation_cooling)
end

local MASSIF_SPACING = 74

local function massif(map, i, j)
  local id = key(i, j)
  local peak = map.massifs[id]
  if not peak then
    local seed = map.seed
    peak = {
      x = MASSIF_SPACING * (i + 0.5) + 32 * (random_at(seed + 121, i, j) - 0.5),
      z = MASSIF_SPACING * (j + 0.5) + 34 * (random_at(seed + 122, i, j) - 0.5),
      length = 42 + 32 * random_at(seed + 125, i, j),
      width = 32 + 22 * random_at(seed + 126, i, j),
      height = 0.68 + 0.53 * random_at(seed + 127, i, j),
      turn = (random_at(seed + 129, i, j) - 0.5) * 0.68,
      face = random_at(seed + 136, i, j) < 0.5 and -1 or 1,
      offset = 0.33 + 0.27 * random_at(seed + 137, i, j)
    }
    map.massifs[id] = peak
  end
  return peak
end

local function uplift_profile(map, x, z, regime)
  local along = x * map.axis_x + z * map.axis_z
  local across = z * map.axis_x - x * map.axis_z
  local i, j = floor(along / MASSIF_SPACING), floor(across / MASSIF_SPACING)
  local best, shoulder = 0, 0
  local fault = smooth(clamp((regime - 0.42) / 0.23))
  for dj = -1, 1 do
    for di = -1, 1 do
      local peak = massif(map, i + di, j + dj)
      local a, b = along - peak.x, across - peak.z
      if abs(a) < 84 and abs(b) < 84 then
        local crest = (a - b * peak.turn) / peak.length
        local flank = (b + a * peak.turn) / peak.width
        local scarp = flank * peak.face > 0 and 1.50 or 0.76
        flank = flank * mix(1, scarp, fault)
        local body = clamp(1 - sqrt(crest * crest + flank * flank))
        local spur_a, spur_b = (crest + peak.offset) / 0.78, (flank - peak.face * 0.28) / 0.72
        local spur = clamp(1 - sqrt(spur_a * spur_a + spur_b * spur_b))
        local h = peak.height * max(body^1.18, 0.68 * spur^1.08)
        if h > best then best, shoulder = h, best else shoulder = max(shoulder, h) end
      end
    end
  end
  -- Overlapping bases form saddles. Warped erosion channels break across the flanks.
  local folds = noise(map.seed + 133, along / 28, across / 13)
  local drainage = noise(map.seed + 128, (along + folds * 13) / 17, across / 26)
  local cuts = (1 - abs(drainage * 2 - 1))^4
  local rock = noise(map.seed + 138, along / 6, across / 8) - 0.5
  return (best + shoulder * 0.26) * (0.90 + folds * 0.21 - cuts * 0.22 + rock * 0.10)
end

local function volcanic_profile(map, x, z, regime)
  local ix, iz = floor(x / 180), floor(z / 180)
  local cx = ix * 180 + 71 + 38 * random_at(map.seed + 131, ix, iz)
  local cz = iz * 180 + 71 + 38 * random_at(map.seed + 132, ix, iz)
  local shield = random_at(map.seed + 130, ix, iz) > 0.58
  local radius = shield and 66 or 39
  local distance = sqrt((x - cx)^2 + (z - cz)^2) / radius
  local slope = clamp(1 - distance)
  return smooth(clamp((regime - 0.76) / 0.19)) * (shield and 51 * smooth(slope) or 73 * slope^1.38)
end

local function land_height(map, x, z)
  local distance = abs(x - valley_x(map, z))
  local floodplain = smooth(clamp((distance - 34) / 45))
  local broad = noise(map.seed, x / 88, z / 76)
  local swales = noise(map.seed + 2, x / 19, z / 17)
  local rolling = 2.8 * broad + 5.2 * broad^2 + 1.1 * swales
  local province = noise(map.seed + 111, x / 188, z / 163)
  local relief = 0
  if floodplain > 0 and province > 0.57 then
    local potential = smooth(clamp((province - 0.57) / 0.34))^1.5
    local regime = noise(map.seed + 119, x / 244, z / 226)
    relief = 83 * potential * uplift_profile(map, x, z, regime)
    if regime > 0.76 then relief = mix(relief, volcanic_profile(map, x, z, regime), smooth(clamp((regime - 0.76) / 0.16))) end
  end
  return valley_floor(z) + min(distance, 50) * 0.048 + 0.42 * broad + floodplain * (rolling + relief)
    + 0.80 * (swales - 0.5) * (1 - floodplain) * smooth(clamp(distance / 13))
end

local function pond_site(map, ix, iz)
  local id = key(ix, iz)
  local stored = map.ponds[id]
  if stored ~= nil then return stored end
  map.ponds[id] = false
  local cx = ix * 54 + 16 + 22 * random_at(map.seed + 30, ix, iz)
  local cz = iz * 46 + 13 + 19 * random_at(map.seed + 43, ix, iz)
  local distance = abs(cx - valley_x(map, cz))
  local humid = moisture(map, cx, cz)
  if random_at(map.seed + 17, ix, iz) > humid * 0.77 or distance < 29 then return false end
  local height = land_height(map, cx, cz)
  local low, high = height, height
  for _, offset in ipairs({{-8, 0}, {8, 0}, {0, -8}, {0, 8}}) do
    local rim = land_height(map, cx + offset[1], cz + offset[2])
    low, high = min(low, rim), max(high, rim)
  end
  if high - low > 3.3 then return false end
  local site = {x = cx, z = cz, rx = 4 + 8 * random_at(map.seed + 52, ix, iz),
    rz = 3 + 6 * random_at(map.seed + 65, ix, iz), level = low - 0.23,
    humidity = humid, phase = random_at(map.seed + 83, ix, iz) * 2 * pi,
    evaporates = temperature(map, cx, cz, height)}
  map.ponds[id] = site
  return site
end

local function pond(map, x, z)
  local ix, iz = floor(x / 54), floor(z / 46)
  local site = pond_site(map, ix, iz)
  if not site then return 2 end
  local basin = ((x - site.x) / site.rx)^2 + ((z - site.z) / site.rz)^2 + 0.13 * sin(x * 0.7 + z * 0.31)
  return basin, site
end

local function elevation(map, x, z)
  local height = land_height(map, x, z)
  local basin, site = pond(map, x, z)
  if basin < 1.65 then
    height = mix(site.level + (max(0, basin) - 1) * 1.6, height, smooth(clamp((basin - 1) / 0.65)))
  end
  return height, basin, site
end

local COVER_SPACING = 8

local function cover_moisture(map, x, z, river_x)
  local patches = noise(map.seed + 402, x / 43, z / 48) - 0.5
  local floodplain = 0.09 * smooth(clamp(1 - abs(x - river_x) / 40))
  return moisture(map, x, z) + patches * 0.26 + floodplain
end

local function ground_cover(heat, wetness, slope)
  local exposure = smooth(clamp((slope - 0.16) / 0.68))
  local heat_stress = smooth(clamp((heat - 0.55) / 0.32))
  local available = wetness - heat_stress * 0.18 - exposure * 0.20
  local grass = smooth(clamp((available - 0.30) / 0.18)) *
    smooth(clamp((heat - 0.12) / 0.29)) * (1 - 0.83 * exposure)
  local forest = smooth(clamp((available - 0.51) / 0.19)) *
    smooth(clamp((heat - 0.24) / 0.17)) * (1 - exposure)
  return grass, forest
end

local function surface_color(map, x, z, height, basin, dx, dz, wetness)
  if basin < 0.99 then return pixel(161, 151, 112, 0.98) end
  local slope = sqrt(dx * dx + dz * dz)
  local sunshine = 0.55 + 0.58 * max(0, (0.84 + dx * 0.43 + dz * 0.32) / sqrt(1 + slope * slope))
  local grain = random_at(map.seed + 401, x, z) - 0.5
  local heat = temperature(map, x, z, height)
  local band = min(4, floor(heat * 4) + 1)
  local cool, warm = palette[band], palette[band + 1]
  local t = heat * 4 - band + 1
  local stone = smooth(clamp((height - 24) / 25)) * smooth(clamp((slope - 0.21) / 0.70)) * 0.66
  local r, g, b = mix(mix(cool[1], warm[1], t), 146, stone), mix(mix(cool[2], warm[2], t), 144, stone),
    mix(mix(cool[3], warm[3], t), 135, stone)
  local grass, forest = ground_cover(heat, wetness, slope)
  local straw = clamp((0.55 - wetness) * 2.8 + (heat - 0.48) * 0.7)
  r, g, b = mix(r, 109 + straw * 49, grass), mix(g, 140 + straw * 6, grass),
    mix(b, 82 + straw * 10, grass)
  if forest > 0 then
    r, g, b = mix(r, 54 + heat * 35, forest), mix(g, 91 + heat * 30, forest),
      mix(b, 77 - heat * 28, forest)
    -- Small canopy clusters cast darker mottling across the forest floor.
    local canopy = noise(map.seed + 403, x / 3, z / 4) - 0.5
    sunshine = sunshine + forest * (canopy * 0.43 + grain * 0.10)
  end
  return pixel(r, g, b, sunshine + grain * 0.13)
end

local function climate(reach, t)
  return reach.humidity + 0.10 * sin(t * 0.30 + reach.phase) + 0.06 * sin(t * 0.83 + reach.phase * 2)
end

local function pond_water(site, t)
  local recharge = site.humidity + 0.12 * sin(t * 0.24 + site.phase - 0.7)
  local runoff = 0.07 * sin(t * 0.57 + site.phase)
  return max(0, 0.20 + 1.03 * recharge + runoff - 0.25 * site.evaporates)
end

local lateral = {0, 0.035, 0.28, 0.72, 1, 0.72, 0.28, 0.035, 0}
local open_curve = {0, 0.14, 0.25, 0.36, 0.50, 0.64, 0.75, 0.86, 1}
local mature_curve = {0, 0.15, 0.485, 0.32, 0.50, 0.68, 0.515, 0.85, 1}

local function cubic(a, b, c, d, s)
  return b + s * (0.5 * (c - a) + s * (a - 2.5 * b + 2 * c - 0.5 * d +
    s * (0.5 * (d - a) + 1.5 * (b - c))))
end

local function spline(points, i, s)
  return cubic(points[max(1, i - 1)], points[i], points[i + 1], points[min(9, i + 2)], s)
end

local function channel_point(map, reach, u, migration)
  local segment = min(7, floor(u * 8))
  local i, s = segment + 1, u * 8 - segment
  local z = reach.start + REACH_LENGTH * mix(spline(open_curve, i, s), spline(mature_curve, i, s), migration / 0.735)
  local x = valley_x(map, z) + reach.side * (8 + migration * reach.travel) * spline(lateral, i, s)
  return x, z
end

local function river_stage(reach, u)
  -- The river runs from larger u to smaller u, even where a bend doubles back in map z.
  return valley_floor(reach.start + REACH_LENGTH * u) - 0.8
end

local function neck_width(map, reach, migration)
  local closest, throat = math.huge, 0.25
  for i = 0, 18 do
    local u = 0.20 + i * 0.008
    local ax, az = channel_point(map, reach, u, migration)
    local bx, bz = channel_point(map, reach, 1 - u, migration)
    local distance_sq = (bx - ax)^2 + (bz - az)^2
    if distance_sq < closest then closest, throat = distance_sq, u end
  end
  return sqrt(closest), throat
end

local function make_reach(map, cell)
  local r = {start = map.offset + cell * REACH_LENGTH,
    phase = random_at(map.seed + 190, cell, 1) * 2 * pi,
    side = cell % 2 == 0 and 1 or -1,
    travel = 24 + random_at(map.seed + 42, cell, 2) * 11,
    humidity = mix(0.26 + random_at(map.seed + 16, cell, 9) * 0.60, moisture(map, -38, map.offset + cell * REACH_LENGTH), 0.33),
    rate = 0.024 + random_at(map.seed + 67, cell, 3) * 0.023}
  -- Stop migration when the banks meet. A wet period then opens the shortcut.
  local bank_width = 2 * (1.95 + (r.humidity + 0.16) * 1.65) + 0.35
  local low, high = 0, 0.735
  for _ = 1, 13 do
    local middle = (low + high) / 2
    if neck_width(map, r, middle) > bank_width then low = middle else high = middle end
  end
  r.migration = high
  local _, throat = neck_width(map, r, high)
  r.throat = throat
  for month = math.ceil(high / r.rate * 12), 720 do
    local t = month / 12
    local wet = climate(r, t)
    if wet > r.humidity - 0.005 then
      r.cutoff = t
      break
    end
  end
  return r
end

local function oxbow_level(reach, t)
  local age = max(0, t - reach.cutoff)
  local retained = clamp((reach.humidity - 0.42) / 0.21)
  local rate = (1 - retained) * 0.16 + 0.02
  local refill = climate(reach, t - 0.7) - reach.humidity
  return clamp(retained + (1 - retained) * math.exp(-age * rate) + refill * 0.22)
end

local function oxbow_infill(reach, t)
  local age = max(0, t - reach.cutoff - 0.65)
  local delivery = 0.0026 + reach.humidity * 0.0015
  local capacity = 1 - 0.20 * clamp((reach.humidity - 0.60) / 0.23)
  return capacity * (1 - math.exp(-age * delivery))
end

local function oxbow_regrowth(reach, t, infill)
  local age = t - reach.cutoff
  local wetness = smooth(clamp((reach.humidity - 0.43) / 0.26))
  local marsh = wetness * smooth(clamp((age - 4) / 54)) * mix(0.36, 0.73, infill)
  local grass = (1 - wetness) * smooth(clamp((age - 15) / 110)) * (0.32 + reach.humidity)
  return marsh, grass
end

local function make_world(seed)
  local axis = random_at(seed + 117, 3, 5) * 2 * pi
  local first_climate = 0.30 + 0.04 * random_at(seed + 60, 2, 0)
  if random_at(seed + 61, 0, 0) >= 0.5 then first_climate = -first_climate end
  return {seed = seed, phase = random_at(seed, 1, 1) * 2 * pi,
    axis_x = cos(axis), axis_z = sin(axis), climate_origin = random_at(seed + 50, 0, 0),
    climate_tilt = (random_at(seed + 64, 0, 0) - 0.5) * 0.54,
    climate_span = 620 + 100 * random_at(seed + 63, 0, 0), first_climate = 0.50 + first_climate,
    offset = 8 + random_at(seed, 7, 4) * 31, ponds = {}, massifs = {}, drainage = {}, drainage_order = {}}
end

local function downhill(height_at, x, z, tx, tz, start_height, end_height)
  if end_height >= start_height then return false end
  local previous = start_height
  local steps = max(2, math.ceil(sqrt((tx - x)^2 + (tz - z)^2) * 1.5))
  for i = 1, steps - 1 do
    local h = height_at(mix(x, tx, i / steps), mix(z, tz, i / steps))
    if h > previous + 1e-6 then return false end
    previous = h
  end
  return end_height <= previous + 1e-6
end

local DRAINAGE_STEP, REGION_CELLS = 4, 24
local REGION_WIDTH = DRAINAGE_STEP * REGION_CELLS
local FLOW_UNITS, FLOW_LIMIT = 256, 198 * 256
local diagonal = DRAINAGE_STEP * sqrt(2)
local neighbor_offsets = {{-1, -1, diagonal}, {0, -1, DRAINAGE_STEP}, {1, -1, diagonal},
  {-1, 0, DRAINAGE_STEP}, {1, 0, DRAINAGE_STEP}, {-1, 1, diagonal}, {0, 1, DRAINAGE_STEP}, {1, 1, diagonal}}

local function solve_drainage(map, checkpoint)
  local nodes = {}
  local function ground(x, z) return elevation(map, x, z) end

  local function node_at(ix, iz)
    local id = key(ix, iz)
    local node = nodes[id]
    if not node then
      local x, z = ix * DRAINAGE_STEP, iz * DRAINAGE_STEP
      -- Bend the sampling lattice gently across the floodplain. Keep nodes in
      -- their owning region and check the actual displaced segment for rises.
      local row = z % REGION_WIDTH
      local drift = 2.8 * sin(x / 9 + z / 24 + map.phase) + 1.15 * sin(x / 17 - z / 31)
      z = z + max(-row, min(REGION_WIDTH - 0.1 - row, drift))
      local height, basin = elevation(map, x, z)
      local outlet = abs(x - valley_x(map, z)) < 3.2
      node = {ix = ix, iz = iz, x = x, z = z, height = height, outlet = outlet,
        rain = floor((0.3 + moisture(map, x, z)) * (DRAINAGE_STEP / 5)^2 * FLOW_UNITS + 0.5)}
      if outlet or basin < 0.94 then node.downstream = false end
      nodes[id] = node
      if checkpoint then checkpoint() end
    end
    return node
  end

  local function receiver(node)
    if node.downstream ~= nil then return node.downstream end
    local rejected = 0
    while true do
      local best, slope, bit = false, 0, 0
      for i, offset in ipairs(neighbor_offsets) do
        local candidate_bit = 1 << (i - 1)
        if rejected & candidate_bit == 0 then
          local next_node = node_at(node.ix + offset[1], node.iz + offset[2])
          local drop = (node.height - next_node.height) / offset[3]
          if drop > slope then best, slope, bit = next_node, drop, candidate_bit end
        end
      end
      -- Most cells drain directly to their steepest neighbor, so sample its
      -- intervening terrain first. Try the next slope only when a rise blocks it.
      if not best or downhill(ground, node.x, node.z, best.x, best.z, node.height, best.height) then
        node.downstream = best
        return best
      end
      rejected = rejected | bit
    end
  end

  local function discharge(node, limit)
    if node.flow then return min(node.flow, limit) end
    local flow = node.rain
    for _, offset in ipairs(neighbor_offsets) do
      if flow >= limit then break end
      local upstream = node_at(node.ix + offset[1], node.iz + offset[2])
      if upstream.height > node.height and receiver(upstream) == node then
        flow = flow + discharge(upstream, limit - flow)
      end
    end
    -- The displayed channel saturates at this flow. Only memoize complete results
    -- or values that reached that global cap; a parent's smaller budget is temporary.
    flow = min(flow, limit)
    if flow < limit or limit == FLOW_LIMIT then node.flow = flow end
    return flow
  end

  return function(region_x, region_z)
    local streams = {}
    for iz = region_z * REGION_CELLS, (region_z + 1) * REGION_CELLS - 1 do
      for ix = region_x * REGION_CELLS, (region_x + 1) * REGION_CELLS - 1 do
        local from = node_at(ix, iz)
        local to = receiver(from)
        if to then
          local flow = discharge(from, FLOW_LIMIT) / FLOW_UNITS
          if flow > 28 then
            streams[#streams + 1] = {x = from.x, z = from.z, tx = to.x, tz = to.z, h = from.height, th = to.height,
              flow = flow, joins = to.outlet}
          end
        end
        if checkpoint and ix % 8 == 0 then checkpoint() end
      end
    end
    return streams
  end
end

local function watershed(map, left, right, near, far, checkpoint)
  local bake = solve_drainage(map, checkpoint)
  local streams = {}
  for z = floor(near / REGION_WIDTH), floor(far / REGION_WIDTH) do
    for x = floor(left / REGION_WIDTH), floor(right / REGION_WIDTH) do
      local id = key(x, z)
      local region = map.drainage[id]
      if not region then
        region = bake(x, z)
        map.drainage[id] = region
        local order = map.drainage_order
        order[#order + 1] = id
        if #order > 48 then map.drainage[table.remove(order, 1)] = nil end
      end
      for _, stream in ipairs(region) do
        if stream.x >= left and stream.x <= right and stream.z >= near and stream.z <= far then
          streams[#streams + 1] = stream
        end
      end
    end
  end
  return streams
end

local stain

local function stream_ribbon(v, ax, az, bx, bz, radius, start_stage, end_stage, allowance, mouth)
  local dx, dz = bx - ax, bz - az
  local length_sq = dx * dx + dz * dz
  local radius_sq = radius * radius
  for z = math.ceil((min(az, bz) - radius) / 2) * 2, max(az, bz) + radius, 2 do
    local left, right = ax, bx
    if dz ~= 0 then
      left = ax + dx * clamp((z - radius - az) / dz)
      right = ax + dx * clamp((z + radius - az) / dz)
    end
    for x = math.ceil(min(left, right) - radius), max(left, right) + radius do
      local t = length_sq > 0 and clamp(((x - ax) * dx + (z - az) * dz) / length_sq) or 0
      if (x - mix(ax, bx, t))^2 + (z - mix(az, bz, t))^2 <= radius_sq then
        local id = key(x, z)
        local clearance = mouth and mix(allowance, mouth, smooth(clamp((t - 0.65) / 0.35))) or allowance
        local height = v.visible[id] and v.heights[id]
        if height and height <= mix(start_stage, end_stage, t) + clearance
          and v.water[id] ~= 3 then v.water[id] = 2 end
      end
    end
  end
end

local function pond_spill(map, site, checkpoint)
  local function ground(x, z) return elevation(map, x, z) end
  local best
  for direction = 0, 15 do
    local angle = direction * pi / 8
    local dx, dz = cos(angle) * site.rx, sin(angle) * site.rz
    local path, crest, lip = {}, -math.huge, 1
    -- Sample across the rim. Only the segment beyond the highest point is outflow.
    for i = 1, 10 do
      local r = 0.82 + i * 0.074
      local x, z = site.x + dx * r, site.z + dz * r
      local h = ground(x, z)
      path[i] = {x = x, z = z, height = h}
      if h > crest then crest, lip = h, i end
    end
    if lip < #path and (not best or crest < best.height) then
      local valid = true
      for i = lip, #path - 1 do
        local a, b = path[i], path[i + 1]
        if not downhill(ground, a.x, a.z, b.x, b.z, a.height, b.height) then valid = false; break end
      end
      if valid then best = {height = crest, path = path, lip = lip, level = 1 + max(0, crest - site.level) * 0.22} end
    end
    if checkpoint then checkpoint() end
  end
  if best then
    local path = best.path
    for _ = 1, 10 do
      local last, take, drop = path[#path], nil, 0
      for direction = 0, 7 do
        local angle = direction * pi / 4
        local x, z = last.x + cos(angle), last.z + sin(angle)
        local h = ground(x, z)
        if last.height - h > drop and downhill(ground, last.x, last.z, x, z, last.height, h) then
          take, drop = {x = x, z = z, height = h}, last.height - h
        end
      end
      if not take then break end
      path[#path + 1] = take
    end
  end
  return best
end

local FLIGHT_START, FLIGHT_SPEED, PATCH_TRAVEL, PATCH_GUARD = -99, 1.65, 64, 24
local OPENING_TRAVEL, OPENING_GUARD = 32, 16
local WATER_MARGIN = 30
local RASTER_EDGE = 600

local function camera_x_at(map, z)
  local opening = map.opening
  local offset = opening and mix(opening.side * 15, 22, smooth(clamp((z - opening.anchor - 44) / 70))) or 22
  return valley_x(map, z + 84) + offset
end

local function opening_reach(map)
  local best, score
  for cell = -1, 1 do
    local reach = make_reach(map, cell)
    if reach.cutoff then
      -- Keep the bend ahead of the center of the view as its neck closes.
      local anchor = reach.start + REACH_LENGTH * 0.5 - 76 - reach.cutoff * FLIGHT_SPEED
      local rank = abs(reach.cutoff - 23) + abs(anchor - FLIGHT_START) * 0.06
      if not best or rank < score then
        best, score = {anchor = anchor, side = reach.side, cell = cell, cutoff = reach.cutoff}, rank
      end
    end
  end
  return best or {anchor = FLIGHT_START, side = 1}
end

local function make_view(map, screen_width, screen_height, camera_x, camera_z, checkpoint, travel, guard)
  camera_x, camera_z = camera_x or 0, camera_z or FLIGHT_START
  travel, guard = travel or PATCH_TRAVEL, guard or PATCH_GUARD
  map.ponds, map.massifs = {}, {}
  local aspect = screen_width / screen_height
  local w = max(1, floor(RASTER_EDGE * min(1, aspect)))
  local h = max(1, floor(RASTER_EDGE / max(1, aspect)))
  local v = {screen_width = screen_width, screen_height = screen_height, anchor = camera_z, camera_x = camera_x,
    travel = travel, guard = guard,
    water = {}, reaches = {}, visible = {}, ponds = {}, heights = {}, spills = {}, join_ground = {}, reach_by_cell = {},
    feeders = {}, joins = {}}

  -- Prepare a fixed world-space strip. Its extra length covers forward motion
  -- and gives the next strip time to finish even at a low wallpaper frame rate.
  local extent = min(2000, math.ceil(aspect * 129) + 32)
  local left, right = floor(camera_x - extent), math.ceil(camera_x + extent)
  local near = floor((camera_z - 40) / 2) * 2
  local far = math.ceil((camera_z + travel + guard + 228) / 2) * 2
  local columns, rows = right - left + 1, (far - near) // 2 + 1
  local function inside(x, z)
    return x >= left and x <= right and z >= near and z <= far
  end
  local function height_row(z)
    local height, basins, sites = {}, {}, {}
    for x = left - 2, right + 2 do
      height[x], basins[x], sites[x] = elevation(map, x, z)
      if checkpoint and x % 48 == 0 then checkpoint() end
    end
    return height, basins, sites
  end
  local previous = height_row(near - 2)
  local current, basins, sites = height_row(near)
  local texels, mesh, wetness = {}, {}, {}
  local left_cover, right_cover = left // COVER_SPACING, right // COVER_SPACING + 1
  for z = near, far, 2 do
    local following, next_basins, next_sites = height_row(z + 2)
    local river_x = valley_x(map, z)
    -- Sample moisture on the same world coordinates in overlapping strips.
    for cell = left_cover, right_cover do
      wetness[cell] = cover_moisture(map, cell * COVER_SPACING, z, river_x)
    end
    for x = left, right do
      local height, basin, site = current[x], basins[x], sites[x]
      local pond_pixel = basin < 0.99
      local cell = x // COVER_SPACING
      local wet = mix(wetness[cell], wetness[cell + 1], (x % COVER_SPACING) / COVER_SPACING)
      local color = surface_color(map, x, z, height, basin, (current[x + 2] - current[x - 2]) / 4,
        (previous[x] - following[x]) / 4, wet)
      texels[x - left + 1] = pack("<f", min(130, pond_pixel and site.level or height)) .. color
      if pond_pixel or abs(x - river_x) < 53 then
        local id = key(x, z)
        v.heights[id], v.visible[id] = height, true
        if pond_pixel then v.ponds[id] = {site = site, depth = basin} end
      end
      if checkpoint and x % 48 == 0 then checkpoint() end
    end
    mesh[#mesh + 1] = concat(texels)
    previous, current, basins, sites = current, following, next_basins, next_sites
  end
  v.terrain = terrain_raster(w, h, left, near, columns, rows, concat(mesh))

  local function coordinates(id)
    return id >> 32 >= 0x80000000 and (id >> 32) - 0x100000000 or id >> 32,
      (id & 0x80000000) ~= 0 and (id & 0xffffffff) - 0x100000000 or id & 0xffffffff
  end
  local brush = {water = {}, visible = setmetatable({}, {__index = function(_, id) return inside(coordinates(id)) end}),
    heights = setmetatable({}, {__index = function(heights, id)
      local height = v.heights[id] or elevation(map, coordinates(id))
      heights[id] = height
      return height
    end})}
  for _, segment in ipairs(watershed(map, left - WATER_MARGIN, right + WATER_MARGIN,
      near - WATER_MARGIN, far + WATER_MARGIN, checkpoint)) do
    local radius = 1.51 + clamp((segment.flow - 28) / 170) * 0.44
    stream_ribbon(brush, segment.x, segment.z, segment.tx, segment.tz, radius, segment.h, segment.th, 0.24)
    for id in pairs(brush.water) do
      v.feeders[id] = max(v.feeders[id] or 0, segment.flow)
      v.visible[id], brush.water[id] = true, nil
      v.heights[id] = brush.heights[id]
    end
    if segment.joins then v.joins[#v.joins + 1] = segment end
    if checkpoint then checkpoint() end
  end
  -- A pond can be beyond the frame while its downhill spillway is still visible.
  for iz = floor((near - WATER_MARGIN) / 46), floor((far + WATER_MARGIN) / 46) do
    for ix = floor((left - WATER_MARGIN) / 54), floor((right + WATER_MARGIN) / 54) do
      local site = pond_site(map, ix, iz)
      local can_overflow = site and 0.27 + 1.03 * (site.humidity + 0.12) - 0.25 * site.evaporates >= 1
      local spill = can_overflow and pond_spill(map, site, checkpoint)
      if spill then
        for i = 1, #spill.path - 1 do
          local a, b = spill.path[i], spill.path[i + 1]
          local start_stage, end_stage = a.height, b.height
          if i < spill.lip then start_stage, end_stage = spill.height, spill.height end
          stream_ribbon(brush, a.x, a.z, b.x, b.z, 1.36, start_stage, end_stage, 0.16)
        end
        local pixels = brush.water
        for id in pairs(pixels) do
          v.visible[id], v.heights[id] = true, brush.heights[id]
        end
        if next(pixels) then v.spills[#v.spills + 1] = {site = site, level = spill.level, pixels = pixels} end
        brush.water = {}
      end
      if checkpoint then checkpoint() end
    end
  end
  local first = floor((near - WATER_MARGIN - map.offset) / REACH_LENGTH)
  local last = floor((far + WATER_MARGIN - map.offset) / REACH_LENGTH)
  for cell = first, last do
    local reach = make_reach(map, cell)
    v.reach_by_cell[cell] = reach
    if reach.start + REACH_LENGTH >= near - 5 and reach.start <= far + 5 then
      v.reaches[#v.reaches + 1] = reach
    end
    if checkpoint then checkpoint() end
  end
  return v
end

stain = function(v, x, z, radius, core, edge, ceiling)
  local radius_sq = radius * radius
  for row = math.ceil((z - radius) / 2) * 2, z + radius, 2 do
    local rz = (row - z)^2
    for col = math.ceil(x - radius), x + radius do
      local d = (col - x)^2 + rz
      if d <= radius_sq then
        local i = key(col, row)
        local color = d < radius_sq * 0.63 and core or edge
        if v.visible[i] and (not ceiling or not v.heights or v.heights[i] <= ceiling) then
          local previous = v.water[i]
          if not previous or color == 3 or (previous ~= 3 and color >= 2 and color <= 4) or
            (previous >= 5 and (color >= 7 or (previous == 6 and color == 5))) then
            v.water[i] = color
          end
        end
      end
    end
  end
end

local function draw_reach(map, v, r, t)
  local wet = climate(r, t)
  local radius = 1.95 + wet * 1.65
  local migration = min(r.migration, t * r.rate)
  local function arc(from, to, width, core, edge, marsh, grass)
    local segments = math.ceil((to - from) * 78)
    for i = 0, segments do
      local u = mix(from, to, i / segments)
      local x, z = channel_point(map, r, u, migration)
      local material = core
      if marsh then
        local patch = noise(map.seed + 404, x / 5, z / 5)
        if patch < marsh then material = 8
        elseif patch < marsh + (1 - marsh) * grass then material = 7 end
      end
      -- Allow the shallow channel cut in the floodplain, and keep it off higher slopes.
      stain(v, x, z, width, material, edge, river_stage(r, u) + 2.85)
    end
  end
  if r.cutoff and t >= r.cutoff then
    local separation = smooth(clamp((t - r.cutoff) / 0.65))
    local level = oxbow_level(r, t)
    local infill = oxbow_infill(r, t)
    local marsh, grass = oxbow_regrowth(r, t, infill)
    local abandoned = max(0.32, r.throat + 0.072)
    arc(abandoned, 1 - abandoned, mix(2.9, 2.25, infill), 5, 6, (marsh + grass > 0) and marsh or nil, grass)
    if level > 0.12 then
      local rim = mix(0.43, abandoned, level)
      -- Deposits advance from both plugs and the shallow margins. Rain can raise
      -- the oxbow level again without removing the accumulated material.
      local accretion = (0.49 - rim) * infill
      local width = (0.95 + level * 1.55) * mix(1, 0.33, infill)
      arc(rim + accretion * 0.82, 1 - rim - accretion * 1.18, width, level > 0.5 and 2 or 4, 4)
    end
    arc(0, r.throat, radius, 3, 1)
    arc(1 - r.throat, 1, radius, 3, 1)
    if separation < 1 then
      arc(r.throat, mix(0.48, r.throat, separation), radius * (1 - 0.45 * separation), 3, 1)
      arc(mix(0.52, 1 - r.throat, separation), 1 - r.throat, radius * (1 - 0.45 * separation), 3, 1)
    end
    local ax, az = channel_point(map, r, r.throat, migration)
    local bx, bz = channel_point(map, r, 1 - r.throat, migration)
    for i = 1, 8 do
      stain(v, mix(ax, bx, i / 9), mix(az, bz, i / 9), radius * mix(0.48, 1, separation), 3, 1,
        mix(river_stage(r, r.throat), river_stage(r, 1 - r.throat), i / 9) + 2.85)
    end
  else
    arc(0, 1, radius, 3, 1)
  end
end

local function join_stream(map, v, segment, t)
  local cell = floor((segment.tz - map.offset) / REACH_LENGTH)
  local reach = v.reach_by_cell[cell]
  if not reach then return end
  local migration = min(reach.migration, t * reach.rate)
  local best, bx, bz, end_stage = 26^2, nil, nil, nil
  local function consider(x, z, stage)
    local distance_sq = (x - segment.tx)^2 + (z - segment.tz)^2
    if stage >= segment.th or distance_sq >= best then return end
    local steps = max(1, math.ceil(sqrt(distance_sq)))
    for i = 1, steps - 1 do
      local f = i / steps
      local wx, wz = floor(mix(segment.tx, x, f) + 0.5), floor(mix(segment.tz, z, f) + 0.5)
      local id = key(wx, wz)
      local terrain = v.join_ground[id]
      if not terrain then
        terrain = elevation(map, wx, wz)
        v.join_ground[id] = terrain
      end
      local clearance = mix(0.25, 2.85, smooth(clamp((f - 0.65) / 0.35)))
      if terrain > mix(segment.th, stage, f) + clearance then return end
    end
    best, bx, bz, end_stage = distance_sq, x, z, stage
  end
  local cut = reach.cutoff and t >= reach.cutoff
  for i = 0, 18 do
    local u = i / 18
    if not cut or u <= reach.throat or u >= 1 - reach.throat then
      local x, z = channel_point(map, reach, u, migration)
      consider(x, z, river_stage(reach, u))
    end
  end
  if cut then
    local ax, az = channel_point(map, reach, reach.throat, migration)
    local cx, cz = channel_point(map, reach, 1 - reach.throat, migration)
    consider((ax + cx) / 2, (az + cz) / 2,
      (river_stage(reach, reach.throat) + river_stage(reach, 1 - reach.throat)) / 2)
  end
  if not bx then return end
  stream_ribbon(v, segment.tx, segment.tz, bx, bz, 1.51, segment.th, end_stage, 0.25, 2.85)
end

local water_palette = concat(water_colors)

local function draw(map, v, t, x, z)
  local water = v.water
  for id in pairs(water) do water[id] = nil end
  local runoff = 1 + 0.23 * sin(t * 0.31 + map.phase) + 0.12 * sin(t * 0.66 - map.phase)
  local flow_threshold = 50 / runoff
  for id, flow in pairs(v.feeders) do
    if flow >= flow_threshold then water[id] = 2 end
  end
  for _, segment in ipairs(v.joins) do
    if segment.flow >= flow_threshold then join_stream(map, v, segment, t) end
  end
  for id, sample in pairs(v.ponds) do
    local site = sample.site
    if site.last_t ~= t then site.last_t, site.fill = t, pond_water(site, t) end
    if sample.depth < site.fill then water[id] = sample.depth < site.fill * 0.64 and 3 or 2 end
  end
  for _, spill in ipairs(v.spills) do
    local site = spill.site
    if site.last_t ~= t then site.last_t, site.fill = t, pond_water(site, t) end
    if site.fill >= spill.level then
      for id in pairs(spill.pixels) do water[id] = 2 end
    end
  end
  for _, reach in ipairs(v.reaches) do draw_reach(map, v, reach, t) end
  terrain_draw(v.terrain, x or v.camera_x, z or v.anchor, water, water_palette)
end

local function start_view_job(map, width, height, anchor, travel, guard)
  local job = {anchor = anchor, width = width, height = height}
  job.work = coroutine.create(function()
    return make_view(map, width, height, camera_x_at(map, anchor), anchor, function()
      if terrain_clock() >= job.deadline then coroutine.yield() end
    end, travel, guard)
  end)
  return job
end

local function advance_view_job(job, budget)
  if job.ready then return job.ready end
  job.deadline = terrain_clock() + budget
  local ok, ready = coroutine.resume(job.work)
  if not ok then error(ready) end
  if ready then job.ready, job.work = ready, nil end
  return ready
end

local function cancel_view_job(job)
  if job and job.work then coroutine.close(job.work) end
end

local function poll_resize(dt)
  if not resizing or resizing.width ~= VIEW_WIDTH or resizing.height ~= VIEW_HEIGHT then
    cancel_view_job(resizing)
    cancel_view_job(pending)
    pending = nil
    resizing = start_view_job(world, VIEW_WIDTH, VIEW_HEIGHT, camera_z)
  end
  local ready = advance_view_job(resizing, min(0.006, max(0.002, dt * 0.08)))
  if ready then view, resizing = ready, nil end
end

local function poll_replacement(requested, t, dt)
  if not replacement or replacement.generation ~= requested or
    replacement.width ~= VIEW_WIDTH or replacement.height ~= VIEW_HEIGHT then
    local map = replacement and replacement.generation == requested and replacement.world
      or make_world(session_seed(t, requested ~= 0 and requested or nil))
    map.opening = map.opening or opening_reach(map)
    cancel_view_job(replacement)
    if pending and not pending.ready then
      cancel_view_job(pending)
      pending = nil
    end
    replacement = start_view_job(map, VIEW_WIDTH, VIEW_HEIGHT, map.opening.anchor, OPENING_TRAVEL, OPENING_GUARD)
    replacement.world, replacement.generation = map, requested
  end
  if dt == 0 then return false end
  local budget = world and min(0.006, max(0.002, dt * 0.08))
    or min(0.012, max(0.005, dt * 0.24))
  local ready = advance_view_job(replacement, budget)
  if not ready then return false end
  world, view, generation = replacement.world, ready, requested
  elapsed, camera_z, pending, replacement = 0, ready.anchor, nil, nil
  return true
end

function init()
  world, view, elapsed, generation = nil, nil, 0, 0
  camera_z, pending, replacement, resizing = FLIGHT_START, nil, nil, nil
end

function update(t, dt)
  local requested = scene_value("world_generation", 0)
  local swapped = false
  if not view then
    swapped = poll_replacement(requested, t, dt)
    if not swapped then return end
  elseif dt == 0 then
    return
  else
    elapsed = elapsed + dt -- One simulated year per second, including fractional years.
    local size_changed = view.screen_width ~= VIEW_WIDTH or view.screen_height ~= VIEW_HEIGHT
    if resizing and (requested ~= generation or not size_changed) then
      cancel_view_job(resizing)
      resizing = nil
    end
    if requested ~= generation then
      swapped = poll_replacement(requested, t, dt)
    elseif size_changed then
      poll_resize(dt)
    else
      if not pending then
        pending = start_view_job(world, VIEW_WIDTH, VIEW_HEIGHT, view.anchor + view.travel)
      end
      advance_view_job(pending, min(0.030, max(0.0022, dt * 0.10)))
    end
    if not swapped then
      camera_z = min(camera_z + dt * FLIGHT_SPEED, view.anchor + view.travel + view.guard)
      if pending and pending.ready and camera_z >= pending.anchor then
        view, pending = pending.ready, nil
      end
    end
  end
  draw(world, view, elapsed, camera_x_at(world, camera_z), camera_z)
  if swapped then terrain_world_ready(generation) end
end
