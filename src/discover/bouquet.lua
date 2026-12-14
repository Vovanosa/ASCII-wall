-- Wildflower Bouquet. Geometry is rebuilt only when the arrangement changes.
font = { name = "Consolas", size = 14 }
background = 0x10151c

local sin, cos, exp, sqrt = math.sin, math.cos, math.exp, math.sqrt
local floor, ceil, min, max, abs = math.floor, math.ceil, math.min, math.max, math.abs
local tau, golden_angle = 2 * math.pi, math.pi * (3 - sqrt(5))
local pivot_y, sway_base, sway_span = 10.35, 4.1, 17
local function clamp(v, lo, hi) return max(lo, min(hi, v)) end
local function round(v) return floor(v + 0.5) end

-- Each material has three light levels, with denser characters on lit facets.
local paper = {}
local function material(glyphs, dark, middle, light)
  for _, color in ipairs({ dark, middle, light }) do
    -- A little pigment behind the ink keeps fine petals readable at small symbol sizes.
    local r, g, b = color >> 16, (color >> 8) & 255, color & 255
    paper[color] = floor(16 + r * 0.13) << 16 | floor(21 + g * 0.13) << 8 | floor(28 + b * 0.13)
  end
  return { glyphs:sub(1, 1), dark, glyphs:sub(2, 2), middle, glyphs:sub(3, 3), light }
end
local daisy = material(":o@", 0x9ca8d0, 0xeeecff, 0xfff9e8)
local pollen = material(".o#", 0xc47a22, 0xffbf42, 0xffeb78)
local poppy = material("co@", 0xc23450, 0xf64b61, 0xff8a66)
local poppy_eye = material(".o#", 0x4b294f, 0x733957, 0xb36a6c)
local cornflower = material("v*@", 0x5168d6, 0x737fff, 0x9fc1ff)
local cornflower_eye = material(".o*", 0x45438f, 0x8c65c9, 0xeb9bef)
local sunflower = material(",o@", 0xcd752d, 0xffbb39, 0xffe26b)
local sunflower_eye = material(".o#", 0x6e3c36, 0xb57046, 0xefab61)
local lavender = material(":o*", 0x895bc3, 0xb978e4, 0xf1adff)
local tulip_red = material("co@", 0xb23173, 0xf950a2, 0xff9fca)
local tulip_gold = material("co@", 0xb95930, 0xf6a04b, 0xffc97e)
local rose_outer = material(":o@", 0x9a2644, 0xc9365b, 0xfc637c)
local rose_inner = material(".o@", 0xab3157, 0xe94e75, 0xff8da4)
local leaf = material(".v#", 0x35685e, 0x549672, 0x8cc88a)
local fern = material(".v*", 0x39817f, 0x61b099, 0xa0e0ab)
local ceramic = material(":o#", 0x344c5a, 0x446d7d, 0x69a79f)
local rim = material(".o=", 0x715450, 0xc18a65, 0xfad495)
local kraft = material(".,/", 0x725440, 0xb3875a, 0xe4b780)
local fold = material(".,/", 0x8c6448, 0xc69b69, 0xf6cea1)
local ribbon = material(":=#", 0x925247, 0xca705e, 0xffae85)

local species = { "daisies", "poppies", "cornflowers", "sunflowers", "lavender", "tulips", "roses" }
local vase_base, paper_base, tied_base = 0, 1, 2
local petals = { daisy, poppy, cornflower, sunflower }
local centers = { pollen, poppy_eye, cornflower_eye, sunflower_eye }
-- One foreground bloom of each selected species, with seeded position offsets.
local foreground = {
  {-3.7, 19.35, 4.65}, {5.4, 17.0, 3.0}, {-6.1, 15.1, 3.3}, {0.7, 16.8, 4.7}, {4.1, 19.0, 2.4},
  {-1.25, 19.2, 2.5}, {2.55, 17.45, 5.2},
}
local meshes, seed, stems, mix, wind, base_style
local camera, phase, grid_cols, grid_rows, full_rows, aspect
local depths, glyphs, colors, touched = {}, {}, {}, {}
local used = 0
local native_mesh, native_frame, native_project, native_draw = bouquet_mesh, bouquet_frame, bouquet_project, bouquet_draw
if not native_project then native_mesh, native_frame, native_draw = nil, nil, nil end
local native_depth

local function mesh()
  return { points = {}, faces = {}, lines = {}, projected = {} }
end

local function point(m, x, y, z)
  local p = m.points
  local i = #p + 1
  p[i], p[i + 1], p[i + 2] = x, y, z
  return i
end

local function triangle(m, a, b, c, surface)
  local p, f = m.points, m.faces
  local ux, uy, uz = p[b] - p[a], p[b + 1] - p[a + 1], p[b + 2] - p[a + 2]
  local vx, vy, vz = p[c] - p[a], p[c + 1] - p[a + 1], p[c + 2] - p[a + 2]
  local nx, ny, nz = uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx
  local length = sqrt(nx * nx + ny * ny + nz * nz)
  if length == 0 then return end
  -- The light shines from above and left. Thin plant surfaces are two-sided.
  local light = abs(-0.49 * nx + 0.75 * ny + 0.44 * nz) / length
  local shade = light > 0.79 and 5 or (light > 0.42 and 3 or 1)
  local i = #f + 1
  f[i], f[i + 1], f[i + 2], f[i + 3], f[i + 4] = a, b, c, surface[shade], surface[shade + 1]
end

local function line(m, a, b, color)
  local l = m.lines
  local i = #l + 1
  l[i], l[i + 1], l[i + 2] = a, b, color
end

local function blade(m, x, y, z, angle, reach, width, rise, surface)
  local dx, dz = cos(angle), sin(angle)
  local base = point(m, x, y, z)
  local left = point(m, x + dx * reach * 0.48 - dz * width, y + rise * 0.3, z + dz * reach * 0.48 + dx * width)
  local vein = point(m, x + dx * reach * 0.57, y + rise * 0.63 + width * 0.32, z + dz * reach * 0.57)
  local right = point(m, x + dx * reach * 0.48 + dz * width, y + rise * 0.23, z + dz * reach * 0.48 - dx * width)
  local tip = point(m, x + dx * reach, y + rise, z + dz * reach)
  triangle(m, base, left, vein, surface)
  triangle(m, base, vein, right, surface)
  triangle(m, vein, left, tip, surface)
  triangle(m, vein, tip, right, surface)
end

local function flower(m, kind, x, y, z, angle, radius, random)
  -- Local flower plane, tilted upward and facing out from the bouquet.
  local side_x, side_z = cos(angle), -sin(angle)
  local up_x, up_z = -sin(angle) * 0.44, -cos(angle) * 0.44
  local function at(u, v, h)
    return point(m, x + side_x * u + up_x * v - up_x * 2.04 * h,
      y + 0.898 * v + 0.44 * h, z + side_z * u + up_z * v - up_z * 2.04 * h)
  end
  local count = ({ 9, 5, 8, 12 })[kind]
  local hub = radius * (kind == 4 and 0.44 or 0.26)
  local cup = kind == 2 and 0.56 or 0.12
  local offset = random() * tau
  local function ring(n, stagger, size, lift)
    for i = 1, n do
      local a = i * tau / n + stagger
      local dx, dy = cos(a), sin(a)
      local reach = size * (0.87 + random() * 0.21)
      local wide = radius * (kind == 2 and 0.46 or (kind == 3 and 0.22 or 0.16))
      local function petal(d, w, h) return at(dx * d - dy * w, dy * d + dx * w, h + lift) end
      local base = petal(hub * 0.6, 0, 0)
      local left = petal(reach * 0.62, -wide, cup * 0.70)
      local fold = petal(reach * 0.69, 0, cup * 0.31)
      local right = petal(reach * 0.70, wide, cup * 0.88)
      local tip = petal(reach, 0, cup)
      local color = petals[kind]
      triangle(m, base, left, fold, color)
      triangle(m, base, fold, right, color)
      if kind == 2 or kind == 3 then
        local edge = petal(reach * 0.95, -wide * 0.72, cup * 0.96)
        local edge2 = petal(reach * 0.91, wide * 0.76, cup * 1.15)
        if kind == 3 then
          local notch = petal(reach * 0.82, -wide * 0.26, cup)
          local notch2 = petal(reach * 0.80, wide * 0.32, cup)
          triangle(m, fold, edge, notch, color)
          triangle(m, fold, notch, tip, color)
          triangle(m, fold, tip, notch2, color)
          triangle(m, fold, notch2, edge2, color)
        else
          triangle(m, fold, edge, tip, color)
          triangle(m, fold, tip, edge2, color)
        end
        triangle(m, fold, left, edge, color)
        triangle(m, fold, edge2, right, color)
      else
        triangle(m, fold, left, tip, color)
        triangle(m, fold, tip, right, color)
      end
    end
  end
  ring(count, offset, radius, 0)
  if kind == 4 then ring(9, offset + 0.19, radius * 0.79, 0.16) end
  local center = at(0, 0, 0.36)
  local previous = at(hub, 0, 0.13)
  for i = 1, 9 do
    local a = i * tau / 9
    local edge = at(hub * cos(a), hub * sin(a), 0.13)
    triangle(m, center, previous, edge, centers[kind])
    previous = edge
  end
end

local function sprig(m, x, y, z, angle, random)
  local tip_x, tip_z = cos(angle) * 0.63, sin(angle) * 0.63
  line(m, point(m, x, y, z), point(m, x + tip_x, y + 2.95, z + tip_z), 0x9785be)
  for i = 0, 5 do
    local f = i / 6
    local cy, radius = y + 0.24 + f * 2.72, 0.84 - 0.57 * f
    for j = 0, 3 do
      blade(m, x + tip_x * f, cy, z + tip_z * f, j * tau / 4 + i * 0.83,
        radius * (0.83 + random() * 0.27), radius * 0.45, 0.59, lavender)
    end
  end
end

local function tulip(m, x, y, z, angle, size, random)
  local rotation = random() * tau
  local color = random() < 0.6 and tulip_red or tulip_gold
  for i = 0, 5 do
    local a = rotation + i * tau / 6
    local dx, dz = cos(a), sin(a)
    local tier = i % 2
    local function petal(radius, side, height)
      return point(m, x + size * (dx * radius - dz * side + height * 0.17 * cos(angle)),
        y + size * height, z + size * (dz * radius + dx * side + height * 0.17 * sin(angle)))
    end
    local bottom = petal(0.13, 0, 0)
    local left, right = petal(0.67, -0.57, 0.9), petal(0.67, 0.57, 0.9)
    local shoulder = petal(1.02 - 0.11 * tier, 0, 1.15)
    local upper = 1.64 + 0.18 * tier + random() * 0.14
    local top_left, top_right = petal(0.86, -0.43, upper), petal(0.86, 0.43, upper)
    local tip = petal(0.80, 0, upper + 0.22)
    triangle(m, bottom, left, shoulder, color)
    triangle(m, bottom, shoulder, right, color)
    triangle(m, shoulder, left, top_left, color)
    triangle(m, shoulder, top_right, right, color)
    triangle(m, shoulder, top_left, tip, color)
    triangle(m, shoulder, tip, top_right, color)
  end
end

local function rose(m, x, y, z, angle, size, random)
  local dx, dz = cos(angle), -sin(angle)
  local fx, fz = sin(angle), cos(angle)
  local rotation = random() * tau
  local count = { 6, 5, 4 }
  for tier = 1, #count do
    local radius = size * (1.24 - tier * 0.26)
    local lift = (tier - 1) * size * 0.25
    for i = 1, count[tier] do
      local a = rotation + i * tau / count[tier] + tier * 0.47
      local ca, sa = cos(a), sin(a)
      local function curl(r, side, h)
        local u, v = (ca * r - sa * side) * radius, (sa * r + ca * side) * radius
        h = lift + h * radius
        return point(m, x + dx * u + fx * (h * 0.82 - v * 0.57),
          y + v * 0.82 + h * 0.57, z + dz * u + fz * (h * 0.82 - v * 0.57))
      end
      local center = curl(0.13, 0, -0.02)
      local left, right = curl(0.61, -0.54, 0.09), curl(0.69, 0.56, 0.33)
      local ridge = curl(0.85, 0.04, 0.39)
      local tip = curl(0.95 + random() * 0.12, -0.26, 0.28)
      local curled = curl(0.87, 0.42, 0.48)
      local surface = tier == 1 and rose_outer or rose_inner
      triangle(m, center, left, ridge, surface)
      triangle(m, center, ridge, right, surface)
      triangle(m, ridge, left, tip, surface)
      triangle(m, ridge, tip, curled, surface)
      triangle(m, ridge, curled, right, surface)
    end
  end
end

local function vase()
  local m, previous = mesh(), nil
  local sides = 16
  local rings = { {0, 1.75}, {0.25, 2.03}, {0.53, 2.20}, {0.74, 2.25}, {2.30, 2.36},
    {3.15, 1.89}, {3.47, 1.15}, {3.69, 1.15}, {3.80, 1.43}, {4.05, 1.43}, {4.09, 1.13} }
  for i, ring in ipairs(rings) do
    local first
    for j = 0, sides - 1 do
      local a = j * tau / sides
      local vertex = point(m, ring[2] * cos(a), ring[1], ring[2] * sin(a))
      first = first or vertex
    end
    if previous then
      local surface = (i == 4 or i >= 9) and rim or ceramic
      for j = 0, sides - 1 do
        local a, b = 3 * j, 3 * ((j + 1) % sides)
        triangle(m, previous + a, first + a, first + b, surface)
        triangle(m, previous + a, first + b, previous + b, surface)
      end
    end
    previous = first
  end
  return m
end

local function wrapped_base()
  local m = mesh()
  local wrapped = base_style == paper_base
  local sides = 10
  for i = 0, sides - 1 do
    local a, b = (i - 0.5) * tau / sides, (i + 0.5) * tau / sides
    local function at(angle, radius, y)
      return point(m, radius * sin(angle), y, radius * cos(angle))
    end
    local tie = wrapped and 1.38 or 0.65
    local low_a, low_b = at(a, tie, 3.47), at(b, tie, 3.47)
    local high_a, high_b = at(a, tie, 3.96), at(b, tie, 3.96)
    triangle(m, low_a, low_b, high_a, ribbon)
    triangle(m, high_a, low_b, high_b, ribbon)
    if wrapped then
      -- Kraft paper flares behind the flowers, with a folded lip across the front.
      local hem_a, hem_b = at(a, 0.86, 0.88), at(b, 0.86, 0.88)
      triangle(m, hem_a, hem_b, low_a, kraft)
      triangle(m, low_a, hem_b, low_b, kraft)
      local peak = 6.28 + (i % 3 == 0 and 1.05 or 0.22) - 0.90 * cos(i * tau / sides)
      local lip_a = at(a, 3.03, 6.38 - 0.9 * cos(a))
      local lip_b = at(b, 3.03, 6.38 - 0.9 * cos(b))
      local crease = at((a + b) * 0.5, 3.58, peak)
      triangle(m, high_a, high_b, crease, kraft)
      triangle(m, high_a, crease, lip_a, fold)
      triangle(m, high_b, lip_b, crease, fold)
    end
  end
  local front = wrapped and 1.51 or 0.79
  local knot = point(m, 0, 3.72, front + 0.12)
  for side = -1, 1, 2 do
    local loop_top = point(m, side * 0.99, 4.35, front)
    local loop_end = point(m, side * 1.34, 4.12, front - 0.20)
    local loop_low = point(m, side * 1.07, 3.67, front)
    triangle(m, knot, loop_top, loop_end, ribbon)
    triangle(m, knot, loop_end, loop_low, ribbon)
    triangle(m, knot, point(m, side * 0.85, 2.32, front - 0.13),
      point(m, side * 0.38, 2.56, front + 0.07), ribbon)
  end
  return m
end

local function build()
  local state = seed
  local function random()
    state = state * 48271 % 2147483647
    return state / 2147483647
  end
  local selected = {}
  for i = 1, #species do
    if mix & (1 << (i - 1)) ~= 0 then selected[#selected + 1] = i end
  end
  meshes = { base_style == vase_base and vase() or wrapped_base() }
  local rotation = random() * tau
  local offset = #selected > stems and seed % #selected or 0
  for i = 1, stems do
    local m = mesh()
    meshes[i + 1] = m
    m.phase = random() * tau
    local a = i * golden_angle + rotation + (random() - 0.5) * 0.34
    local distance = 7.5 * sqrt((i - 0.5) / stems)
    local x, z = cos(a) * distance, sin(a) * distance * 0.8 - 1.55
    local height = 22.1 - distance * 0.73 + (random() - 0.5) * 4.3
    local kind = #selected == 0 and 0 or selected[(i <= #selected and i - 1 + offset or i + seed - 2) % #selected + 1]
    local anchor = i <= #selected and foreground[kind]
    if anchor then
      local spread = #selected == 1 and 0.47 or 1
      x = anchor[1] * spread + (random() - 0.5) * 1.54
      height = anchor[2] + (random() - 0.5) * 1.50
      z = anchor[3] + (random() - 0.5) * 1.31
      a = math.atan(z, x)
    elseif kind == 5 then
      height = height - 1.25
    end
    local base_x, base_z = cos(a) * 0.46, sin(a) * 0.46
    local function stem(f)
      local bend = f * (0.40 + 0.60 * f)
      return base_x + (x - base_x) * bend, 3.72 + (height - 3.72) * f, base_z + (z - base_z) * bend
    end
    local previous = point(m, stem(0))
    if base_style ~= vase_base then
      local cut = point(m, base_x * (1.3 + i % 4 * 0.19), 0.72 + (i % 5) * 0.19, base_z * 1.65)
      line(m, cut, previous, 0x81b478)
    end
    for j = 1, 6 do
      local tip = point(m, stem(j / 6))
      line(m, previous, tip, j % 2 == 0 and 0x619c71 or 0x79ac76)
      previous = tip
    end
    for j = 1, 3 do
      local lx, ly, lz = stem(0.12 + j * 0.21 + random() * 0.075)
      local heading = a + (j % 2 == 0 and -0.91 or 1.07) + (random() - 0.5) * 0.54
      if kind == 5 or kind == 0 then
        local dx, dz = cos(heading), sin(heading)
        line(m, point(m, lx, ly, lz), point(m, lx + dx * 2.12, ly + 1.65, lz + dz * 2.12), 0x70aa92)
        for k = 0, 2 do
          blade(m, lx + dx * k * 0.65, ly + k * 0.51, lz + dz * k * 0.65,
            heading + 0.83, 1.34 - k * 0.22, 0.24, 0.90, fern)
          blade(m, lx + dx * k * 0.65, ly + k * 0.51, lz + dz * k * 0.65,
            heading - 0.88, 1.22 - k * 0.18, 0.21, 0.83, fern)
        end
      else
        blade(m, lx, ly, lz, heading, 1.8 + random() * 1.58, 0.42 + random() * 0.30,
          0.72 + random() * 0.71, leaf)
      end
    end
    if kind == 5 then
      sprig(m, x, height, z, a, random)
    elseif kind == 6 then
      tulip(m, x, height - 0.65, z, a, (anchor and 1.48 or 1.13) * (0.9 + random() * 0.21), random)
    elseif kind == 7 then
      rose(m, x, height, z, x * 0.08, (anchor and 2.03 or 1.60) * (0.9 + random() * 0.21), random)
    elseif kind ~= 0 then
      local radius = (kind == 4 and 2.45 or (kind == 2 and 2.10 or 1.81)) * (0.88 + random() * 0.23)
      if not anchor then radius = radius * 0.81 end
      flower(m, kind, x, height, z, x * 0.073 + (random() - 0.5) * 0.83, radius, random)
    end
  end
  if native_mesh then
    for i, m in ipairs(meshes) do
      meshes[i] = { phase = m.phase, native = native_mesh(m.points, m.faces, m.lines, paper, pivot_y, sway_base, sway_span) }
    end
  end
end

local function read_tuning()
  local next_seed = floor(clamp(scene_value("seed", 2026), 1, 2147483646))
  local next_stems = floor(clamp(scene_value("stems", 15), 5, 25))
  local next_mix = 0
  for i, key in ipairs(species) do
    if scene_value(key, i <= 5 and 1 or 0) >= 1 then next_mix = next_mix | (1 << (i - 1)) end
  end
  local next_base = floor(clamp(scene_value("base", vase_base), vase_base, tied_base))
  wind = clamp(scene_value("sway_speed", 35), 0, 100) / 100
  if next_seed == seed and next_stems == stems and next_mix == mix and next_base == base_style then return false end
  seed, stems, mix, base_style = next_seed, next_stems, next_mix, next_base
  build()
  return true
end

local function orbit(input, dt)
  local c = camera
  if input.pressed then
    c.drag, c.moved = input.inside, false
    c.x, c.y = input.press_x, input.press_y
  end
  if c.drag then
    if input.inside and (input.down or input.released) then
      local dx, dy = input.drag_x - c.x, (input.drag_y - c.y) / aspect
      c.moved = c.moved or dx * dx + dy * dy >= (max(0.65, grid_cols * 0.004)) ^ 2
      if c.moved then
        c.target_yaw = c.target_yaw - dx * 5.3 / grid_cols
        c.target_pitch = clamp(c.target_pitch + dy * 3.5 / grid_cols, -1.05, 1.05)
        c.x, c.y = input.drag_x, input.drag_y
      end
      if input.released then c.drag = false end
    else
      c.drag = false
    end
  end
  c.target_zoom = clamp(c.target_zoom + (input.wheel or 0) * 0.12, -0.49, 0.64)
  local alpha = 1 - exp(-dt / 0.085)
  local dyaw, dpitch, dzoom = c.target_yaw - c.yaw, c.target_pitch - c.pitch, c.target_zoom - c.zoom
  if dyaw == 0 and dpitch == 0 and dzoom == 0 then return false end
  c.yaw = abs(dyaw) < 0.00015 and c.target_yaw or c.yaw + dyaw * alpha
  c.pitch = abs(dpitch) < 0.00015 and c.target_pitch or c.pitch + dpitch * alpha
  c.zoom = abs(dzoom) < 0.00015 and c.target_zoom or c.zoom + dzoom * alpha
  if c.yaw == c.target_yaw then
    c.yaw = c.yaw % tau
    c.target_yaw = c.yaw
  end
  return true
end

local function write_cell(x, y, z, glyph, color)
  local index = y * grid_cols + x + 1
  local old_depth = depths[index]
  if old_depth and z <= old_depth + 1e-8 then return end
  if not old_depth then
    used = used + 1
    touched[used] = index
  end
  depths[index], glyphs[index], colors[index] = z, glyph, color
end

local function draw_face(p, a, b, c, glyph, color)
  local ax, ay, az = p[a], p[a + 1], p[a + 2]
  local bx, by, bz = p[b], p[b + 1], p[b + 2]
  local cx, cy, cz = p[c], p[c + 1], p[c + 2]
  local left, right = max(0, ceil(min(ax, bx, cx))), min(grid_cols - 1, floor(max(ax, bx, cx)))
  local top, bottom = max(0, ceil(min(ay, by, cy))), min(grid_rows - 1, floor(max(ay, by, cy)))
  if left > right or top > bottom then return end
  local ux, uy, vx, vy = bx - ax, by - ay, cx - ax, cy - ay
  local area = ux * vy - uy * vx
  if abs(area) < 1e-8 then return end
  local dx_u, dx_v = vy / area, -uy / area
  local dy_u, dy_v = -vx / area, ux / area
  local dz_u, dz_v = bz - az, cz - az
  for y = top, bottom do
    local u = (left - ax) * dx_u + (y - ay) * dy_u
    local v = (left - ax) * dx_v + (y - ay) * dy_v
    for x = left, right do
      if u >= -1e-8 and v >= -1e-8 and u + v <= 1.00000001 then
        write_cell(x, y, az + u * dz_u + v * dz_v, glyph, color)
      end
      u, v = u + dx_u, v + dx_v
    end
  end
end

local function draw_line(p, a, b, color)
  local x, y, z = p[a], p[a + 1], p[a + 2]
  local dx, dy, dz = p[b] - x, p[b + 1] - y, p[b + 2] - z
  local steps = max(1, ceil(max(abs(dx), abs(dy))))
  local glyph = abs(dy) > 1.8 * abs(dx) and "|" or (abs(dx) > 2.3 * abs(dy) and "-" or
    (dx * dy > 0 and "\\" or "/"))
  for i = 0, steps do
    local f = i / steps
    local sx, sy = round(x + f * dx), round(y + f * dy)
    if sx >= 0 and sx < grid_cols and sy >= 0 and sy < grid_rows then
      write_cell(sx, sy, z + f * dz, glyph, color)
    end
  end
end

local function draw()
  if grid_rows == 0 then
    clear(background)
    return
  end
  local c = camera
  local yaw_cos, yaw_sin, pitch_cos, pitch_sin = cos(c.yaw), sin(c.yaw), cos(c.pitch), sin(c.pitch)
  local cx = (grid_cols - 1) * 0.5
  local scale = min(grid_cols / 23, grid_rows / (26 * aspect)) * exp(c.zoom)
  local row_scale = scale * aspect
  local top, bottom = math.huge, -math.huge
  for _, m in ipairs(meshes) do
    local sway_x, sway_z = 0, 0
    if m.phase and wind > 0 then
      sway_x = (0.28 * sin(phase) + 0.17 * sin(phase * 1.31 + m.phase)) * (0.54 + wind * 0.46)
      sway_z = 0.19 * cos(phase * 1.17 + m.phase) * (0.54 + wind * 0.46)
    end
    if native_project then
      local first, last = native_project(m.native, sway_x, sway_z, yaw_cos, yaw_sin, pitch_cos, pitch_sin,
        cx, scale, row_scale)
      top, bottom = min(top, first), max(bottom, last)
    else
      local p, src = m.projected, m.points
      local sway_y = (sway_x * yaw_sin + sway_z * yaw_cos) * pitch_sin * row_scale
      for i = 1, #src, 3 do
        local x, y, z = src[i], src[i + 1], src[i + 2]
        local flex = max(0, (y - sway_base) / sway_span) ^ 2
        x, z = x + sway_x * flex, z + sway_z * flex
        local side, near = x * yaw_cos - z * yaw_sin, x * yaw_sin + z * yaw_cos
        y = y - pivot_y
        p[i] = cx + side * scale
        p[i + 1] = (near * pitch_sin - y * pitch_cos) * row_scale
        p[i + 2] = near * pitch_cos + y * pitch_sin
        local rest_y = p[i + 1] - sway_y * flex
        top, bottom = min(top, rest_y), max(bottom, rest_y)
      end
    end
  end
  -- Center the projected silhouette before wind so the vase does not bob with the flowers.
  local offset = (grid_rows - 1 - top - bottom) * 0.5
  if native_frame then
    native_depth = native_frame(native_depth, grid_rows)
    for _, m in ipairs(meshes) do native_draw(native_depth, m.native, offset) end
    return
  end
  for _, m in ipairs(meshes) do
    local p, f, l = m.projected, m.faces, m.lines
    for i = 2, #p, 3 do p[i] = p[i] + offset end
    for i = 1, #f, 5 do draw_face(p, f[i], f[i + 1], f[i + 2], f[i + 3], f[i + 4]) end
    for i = 1, #l, 3 do draw_line(p, l[i], l[i + 1], l[i + 2]) end
  end
  clear(background)
  for i = 1, used do
    local index = touched[i]
    local color = colors[index]
    put((index - 1) % grid_cols, (index - 1) // grid_cols, glyphs[index], color, paper[color])
    depths[index] = nil
  end
  used = 0
end

function init()
  if not camera then
    camera = { yaw = 0.18, target_yaw = 0.18, pitch = 0.24, target_pitch = 0.24, zoom = 0, target_zoom = 0 }
    phase = 0
  end
  grid_cols = nil
end

function update(_, dt, input)
  local old_wind = wind
  local changed = read_tuning()
  local rows = max(0, min(ROWS, VIS_ROWS or ROWS))
  local ratio = (CELL_WIDTH or 1) / (CELL_HEIGHT or 2)
  if COLS ~= grid_cols or rows ~= grid_rows or ROWS ~= full_rows or ratio ~= aspect then
    grid_cols, grid_rows, aspect = COLS, rows, ratio
    full_rows = ROWS
    depths, glyphs, colors, touched = {}, {}, {}, {}
    changed = true
  end
  local turning = input and orbit(input, dt)
  if wind > 0 then phase = phase + dt * (0.24 + 1.58 * wind) end
  if changed or turning or wind > 0 or wind ~= old_wind then draw() end
end
