-- Seasonal campfire scene.
-- Engine APIs:
--   put(x, y, ch [, fg [, bg]])
--   text(x, y, str [, fg [, bg]])
--   fill(x, y, w, h, ch [, fg [, bg]])
--   clear([bg])
--   scene_value(name [, default])
-- update(t, dt, input) receives mouse position/speed and button state in cell coordinates.
-- Engine/render frame rate is independent from every animation speed below.

font = { name = "Consolas", size = 14 }

local rand, floor, ceil, abs, sin, cos, sqrt, exp =
  math.random, math.floor, math.ceil, math.abs, math.sin, math.cos, math.sqrt, math.exp
local min, max = math.min, math.max
local LIGHT_COLORS = { 0xffd34e, 0xff5148, 0x55aaff, 0x55ed69 }
local MAX_INTERACTION_FLAKES = 160

local function clamp(v, lo, hi)
  return v < lo and lo or (v > hi and hi or v)
end

local function cfg(name, default)
  local v = scene_value(name, default)
  return v == v and v or default
end

-- These values match the scene choices in Settings and settings.ini.
local WINTER, SPRING, SUMMER, AUTUMN = 0, 1, 2, 3
local SNOW, CLEAR, RAIN = 0, 1, 2
local DAY, SUNSET = 1, 2
local season = floor(clamp(cfg("season", WINTER), WINTER, AUTUMN) + 0.5)
local winter, spring = season == WINTER, season == SPRING
local summer, autumn = season == SUMMER, season == AUTUMN
local filledCanopies = summer or autumn
local function read_weather()
  local value = floor(clamp(cfg("weather", SNOW), SNOW, RAIN) + 0.5)
  return value == CLEAR and CLEAR or (winter and SNOW or RAIN)
end
local weather = read_weather()
local timeOfDay, daylight, sunset, night
local function read_lighting()
  timeOfDay = floor(clamp(cfg("time_of_day", 0), 0, SUNSET) + 0.5)
  daylight, sunset = timeOfDay == DAY, timeOfDay == SUNSET
  night = not daylight and not sunset
end
read_lighting()
local clearSunset, rainBehindTrees
local function update_sky_background()
  clearSunset = sunset and weather == CLEAR
  rainBehindTrees = filledCanopies and weather == RAIN
  if night then
    background = 0x070a14
  elseif sunset then
    background = weather == RAIN and (autumn and 0x303f49 or 0x354956)
      or (winter and 0x111b2c or 0x263552)
  elseif weather == CLEAR then
    background = autumn and 0x688493 or 0x83b4d2
  else
    background = autumn and 0x4d626a or 0x576f7b
  end
end
update_sky_background()

local function mix(a, b, k)
  local ar, ag, ab = (a >> 16) & 255, (a >> 8) & 255, a & 255
  local br, bgc, bb = (b >> 16) & 255, (b >> 8) & 255, b & 255
  k = clamp(k, 0, 1)
  return (floor(ar + (br - ar) * k + 0.5) << 16)
       | (floor(ag + (bgc - ag) * k + 0.5) << 8)
       |  floor(ab + (bb - ab) * k + 0.5)
end

local function light_by_time(day, dark)
  if sunset then return mix(day, dark, 0.55) end
  return daylight and day or dark
end

local function autumn_light(color)
  return light_by_time(color, mix(color, 0x171b22, 0.58))
end

local RAMP = " .,:;+*#%@"
local BANDS = { 0x4a0c02, 0x8a1c04, 0xc23306, 0xe8550c,
                0xff8420, 0xffad3a, 0xffd36e, 0xfff3c8 }
local fireCh, fireCol = {}, {}
local MAXH = 36
for h = 0, MAXH do
  local k = h / MAXH
  local i = floor(k * (#RAMP - 1)) + 1
  fireCh[h], fireCol[h] = RAMP:sub(i, i),
    BANDS[min(#BANDS, floor(k * #BANDS) + 1)]
end

local LAYER_CH = { ".", "·", "*" }
local LAYER_COL = { 0x4b5672, 0x98a5c2, 0xf2f6ff }
local LAYER_V = { 2.5, 4.5, 7.5 }

local W, H, GY, FW, FH, FX, FY, DECAY
local heat, stars, flakes, sparks, coals, trees = {}, {}, {}, {}, {}, {}
local groundCh, groundD, groundAccent = {}, {}, {}
local springFlowers
local groundBg, groundFg = {}, {}
local groundReflection
local rain, rainGlyph
local sunCells, moonRows, clouds, skyHeight
local fallingLeaves, shakenLeaves, autumnCanopyBackgrounds
local MAX_SHAKEN_LEAVES = 144
local sunsetBands, sunsetBandWidth
local groundTraces = {}
local fireClock, glow, glowTimer = 0, 1, 0
local coalTimer = 0
local baseFlakeCount = 0
local previousMouseX, previousMouseY
local fireGust = { x = 0, y = 0, dx = 0, dy = 0, strength = 0 }
local settings
local mouseGatherSuppressed = false

local CLOUD_BANDS = {
  { -- Small
    { "   .-~-.", ".-------..", "  '----'" },
    { "  .--~--.", " .--~----.", "    '--'" },
    { "    .--.", " .-~-----..", "    '---'" },
  },
  { -- Medium
    { "      .--~-------.     ", "  .---===----~~------.  ", "       '--------'      " },
    { "       .---~---.       ", "    .---~-------~-..   ", "          '----'       " },
    { "  .---~----------..    ", "     '---==--------'   ", "            '---'      " },
  },
  { -- Large
    { "          .----~~--------.", "      .---~-------------~----..",
      " .-----===------~~--------====----.", "       '-------' '-------------'" },
    { "              .--~------.", "      .----~--------------~-----.",
      "  .------==---~--------===-----------..", "        '---------'  '-----------'" },
    { "       .-----~----.", "   .---~----------~-----..",
      " .-----===-----~~------==-----------.", "      '--------------' '--------'" },
  },
}
local MIXED_CLOUD_SIZES = { 2, 3, 1 }
local CLOUD_COLORS
local function update_cloud_colors()
  if sunset then
    CLOUD_COLORS = clearSunset and (autumn and { 0x8e7887, 0xae8d85, 0x6a6279 } or { 0x9d89a1, 0xc4a2a3, 0x776b8a })
      or { 0x516a78, 0x6d838e, 0x485d6c }
  elseif weather == CLEAR then
    CLOUD_COLORS = daylight and (autumn and { 0x9baeb0, 0xbdc7bb, 0x849ca3 } or { 0xdce9ee, 0xf6faf4, 0xb9d3e1 })
      or { 0x354968, 0x4a6080, 0x2a3d5a }
  else
    CLOUD_COLORS = daylight and { 0x839ba5, 0xa2b4b8, 0x758c97 } or { 0x27334c, 0x394961, 0x202c42 }
  end
end
update_cloud_colors()
local METEOR_CH = { "*", "\\", "\\", ".", "." }
local METEOR_COLORS = { 0xddeaff, 0x8799b4, 0x65788f, 0x485b73, 0x32435d }

local function winter_sunset_glow(position)
  return 0.12 + 0.88 * exp(-((position - 0.73) / 0.43) ^ 2)
end

local function init_sunset_sky()
  sunsetBands = {}
  sunsetBandWidth = max(1, ceil(W / 56))
  for y = 0, GY - 1 do
    local bands = {}
    local height = y / max(1, GY - 1)
    local cool, warm
    if autumn then
      cool = mix(background, 0x535f70, height)
      warm = mix(mix(0x624b60, 0x9d6555, height ^ 1.4), 0xc49966, height ^ 5)
    elseif not winter then
      cool = mix(background, 0x59617a, height)
      warm = mix(mix(0x613a55, 0xb85246, height ^ 1.3), 0xe9aa55, height ^ 7)
    else
      cool = mix(background, 0x1d2b40, height)
      warm = mix(mix(0x292237, 0x402c3b, height ^ 1.4), 0x583f3f, height ^ 4)
    end
    for x = 0, W - 1, sunsetBandWidth do
      local position = (x + (min(W - x, sunsetBandWidth) - 1) / 2) / max(1, W - 1)
      local glow = not winter
        and exp(-((position - 0.85) / 0.34) ^ 2) * (0.25 + 0.75 * height ^ 0.65)
        or winter_sunset_glow(position) * 0.78 * height ^ 1.8
      if autumn then glow = glow * (0.58 + 0.26 * height) end
      bands[#bands + 1] = mix(cool, warm, glow)
    end
    sunsetBands[y] = bands
  end
end

local function sunset_bg(x, y)
  local bands = sunsetBands[floor(y)]
  return bands and bands[floor(x / sunsetBandWidth) + 1] or background
end

-- Keep the local sky color behind glyphs as they cross the gradient.
local host_put, host_text = put, text
local function gradient_put(x, y, ch, fg, bg)
  host_put(x, y, ch, fg, bg or sunset_bg(x, y))
end
local function gradient_text(x, y, str, fg, bg)
  for _, code in utf8.codes(str) do
    if code ~= 32 then gradient_put(x, y, utf8.char(code), fg, bg) end
    x = x + 1
  end
end
local put = clearSunset and gradient_put or host_put
local text = clearSunset and gradient_text or host_text

local function init_sun()
  sunCells = {}
  if not filledCanopies or weather ~= CLEAR or night or GY < 7 or W < 12 then return end
  local ry = min(sunset and 3 or 4, max(1, floor(H * 0.075)), floor((W - 4) / 5))
  local rx = 2 * ry
  local cx = clamp(floor(W * (sunset and 0.87 or 0.77)), rx + 2, W - rx - 3)
  local dayY = autumn and GY * 0.46 or skyHeight * 0.46
  local cy = sunset and GY or clamp(floor(dayY), ry + 1, GY - ry - 1)
  local rim = daylight and 0xf3bd49 or 0xf08d4e
  local lit = daylight and 0xffffce or 0xffe6a3
  if autumn then
    rim = daylight and 0xbc965d or 0xa96443
    lit = daylight and 0xe6ca8d or 0xd9a66d
  end
  for y = -ry, (sunset and -1 or ry) do
    -- At sunset the disk is centered between the last sky row and the first ground row.
    local offset = sunset and y + 0.5 or y
    for x = -rx, rx do
      local radius = (x / (rx + 0.3)) ^ 2 + (offset / (ry + 0.25)) ^ 2
      if radius <= 1 then
        local texture = (x * 3 + y * 5) % 7
        if radius > 0.82 then
          sunCells[#sunCells + 1] = { cx + x, cy + y, "o", lit, rim }
        else
          local bg = mix(lit, rim, 0.46 + 0.18 * offset / ry)
          sunCells[#sunCells + 1] = { cx + x, cy + y, texture < 2 and "." or "o", lit, bg }
        end
      end
    end
  end
  if daylight and not autumn then
    sunCells[#sunCells + 1] = { cx - rx - 2, cy, "-", rim }
    sunCells[#sunCells + 1] = { cx + rx + 2, cy, "-", rim }
    sunCells[#sunCells + 1] = { cx, cy - ry - 2, "|", rim }
    sunCells[#sunCells + 1] = { cx, cy + ry + 2, "|", rim }
  end
end

local function init_sky()
  if clearSunset then init_sunset_sky() end
  skyHeight = max(0, min(GY, floor(H * 0.54)))
  init_sun()
  moonRows, clouds = {}, {}
  if settings.moonPhase > 0 and skyHeight >= 5 and W >= 9 then
    local ry = min(settings.moonSize, floor((skyHeight - 1) / 2), floor((W - 1) / 4))
    local rx = ry * 2
    local cx = rx + floor((W - 1 - 2 * rx) * settings.moonX)
    local cy = ry + floor((skyHeight - 1 - 2 * ry) * settings.moonY)
    local phase = settings.moonPhase
    for dy = -ry, ry do
      local half = floor(rx * sqrt(max(0, 1 - (dy / (ry + 0.35)) ^ 2)))
      local firstLit = phase == 3 and -half or (phase == 2 and 0 or floor(half * 0.55))
      local shaded = {}
      for dx = firstLit, half do
        local edge = (dx / (rx + 0.5)) ^ 2 + (dy / (ry + 0.35)) ^ 2
        local texture = (dx * 13 + dy * 23 + dx * dy * 3) % 17
        shaded[#shaded + 1] = edge > 0.86 and "." or texture < 3 and ":" or texture < 9 and "o" or "O"
      end
      moonRows[#moonRows + 1] = { cx - half, cy + dy, 2 * half + 1, cx + firstLit, table.concat(shaded) }
    end
  end

  local count = skyHeight >= 4 and ceil(settings.cloudCoverage * 5) or 0
  for i = 1, count do
    local variation = (i - 1) % 3 + 1
    local size = settings.cloudSize
    if size == 0 then size = MIXED_CLOUD_SIZES[variation] end
    local band = CLOUD_BANDS[size][variation]
    local width = 0
    for _, row in ipairs(band) do width = max(width, #row) end
    local y = floor((skyHeight - #band) * ((i * 37) % 100) / 100)
    clouds[i] = { y, floor((W + width) * (i - 0.5) / count), band, width }
  end
end

local function draw_sky(t)
  for _, row in ipairs(moonRows) do
    if clearSunset then
      for x = row[1], row[1] + row[3] - 1 do
        local bg = sunset_bg(x, row[2])
        put(x, row[2], " ", bg, bg)
      end
    else
      fill(row[1], row[2], row[3], 1, " ", background, background)
    end
    text(row[4], row[2], row[5], 0xc6d7f0)
  end
  if settings.shootingStars > 0 and W >= 16 and skyHeight >= 8 then
    local period = 60 / settings.shootingStars
    local time = t + period - 5
    local age = time % period
    if age < 1.1 then
      local event = floor(time / period)
      local dx = floor(age * min(17, W * 0.22))
      local x = (event * 37 + floor(W * 0.17)) % max(1, W - 20) + dx
      local y = (event * 17 + 2) % (skyHeight - 6) + floor(dx / 3)
      for i = #METEOR_CH, 1, -1 do
        if i <= dx + 1 then
          put(x - i + 1, y - floor((i - 1) / 3), METEOR_CH[i], METEOR_COLORS[i])
        end
      end
    end
  end
  local shift = floor(t * settings.cloudSpeed)
  for _, cloud in ipairs(clouds) do
    local band = cloud[3]
    local width = cloud[4]
    local x = (cloud[2] + shift) % (W + width) - width
    for i, row in ipairs(band) do
      text(x, cloud[1] + i - 1, row, CLOUD_COLORS[min(i, #CLOUD_COLORS)])
    end
  end
end

local function snow_landing_row(phase)
  return GY + floor(phase / 6.28 * max(1, H - GY))
end

local function resetFlake(f, anywhere)
  local l = rand(1, 3)
  f.l, f.x = l, rand() * W
  local start = rand()
  f.v = LAYER_V[l] * settings.snowSpeed * (0.8 + rand() * 0.4)
  f.ph, f.sw = rand() * 6.28, 0.6 + rand()
  f.impact = snow_landing_row(f.ph)
  f.y = anywhere and start * f.impact or -start * 4
  f.held, f.extra, f.landed = false, false, false
  f.holdX, f.holdY = nil, nil
  f.kickX, f.kickY, f.kickTime = 0, 0, 0
  return f
end

local function init_rain()
  rain = {}
  if weather ~= RAIN then return end
  rainGlyph = settings.wind > 2 and "\\" or settings.wind < -2 and "/" or "|"
  local count = min(2600, floor(W * max(0, GY) / 95 * settings.rainDensity))
  for i = 1, count do
    local speed = 16 + rand() * 9
    local impact = GY + rand(0, max(0, H - GY - 1))
    local period = impact / speed + 0.24
    rain[i] = { x = rand() * W, phase = rand() * period, speed = speed,
      impact = impact, period = period, color = i % 4 == 0 and 0xa4c5cf or 0x839fab }
  end
end

local function ground_light(index)
  return min(6, floor(max(0, 1 - groundD[index]) * glow * 6))
end

local function ground_background(x, y)
  local light = ground_light((y - GY) * W + x)
  local reflection = groundReflection and groundReflection[x]
  return reflection and reflection.bg[light] or groundBg[light]
end

local function draw_rain(t)
  for _, drop in ipairs(rain) do
    local age = (t + drop.phase) % drop.period
    local y = age * drop.speed
    local x = floor((drop.x + settings.wind * min(age, drop.impact / drop.speed)) % W)
    if y < drop.impact then
      y = floor(y)
      local bg = y >= GY and ground_background(x, y) or background
      put(x, y, rainGlyph, drop.color, bg)
    else
      local splash = age > drop.period - 0.11 and "." or "-"
      local bg = ground_background(x, drop.impact)
      put(x, drop.impact, splash, 0xc3e0df, bg)
    end
  end
end

local function stepFire()
  local power = clamp(settings.firePower, 0, 3)
  local base = (FH - 1) * FW
  for x = 0, FW - 1 do
    local p = (x - (FW - 1) / 2) / (FW / 2)
    local left = 0.82 * exp(-((p + 0.68) / 0.16) ^ 2)
    local center = exp(-(p / 0.19) ^ 2)
    local right = 0.76 * exp(-((p - 0.66) / 0.16) ^ 2)
    local profile = max(left, center, right)
    local heightBonus = power * 12 * profile
    heat[base + x] = rand() < profile * 0.82
      and clamp(MAXH - rand(0, 4) + heightBonus, 0, MAXH)
      or rand(0, 5)
  end
  for y = 1, FH - 1 do
    local row = y * FW
    for x = 0, FW - 1 do
      local nx = x + rand(-1, 1)
      if nx < 0 then nx = 0 elseif nx >= FW then nx = FW - 1 end
      local nh = heat[row + x] - rand(0, DECAY)
      heat[row - FW + nx] = nh > 0 and nh or 0
    end
  end
end

local function deciduous_branches(h, halfWidth, center, position)
  local cells = {}
  local bark = light_by_time(0x332a28, 0x553b30)
  local twig = light_by_time(0x483a35, 0x6b5142)
  local barkLight = light_by_time(0x926547, 0x654730)
  local barkShade = light_by_time(0x58402f, 0x443028)
  local girth = h >= 16 and 2 or h >= 12 and 1 or 0
  if position % 4 == 3 and h >= 10 then
    girth = h >= 12 and 2 or 1
  end
  local function add(x, row, ch, color)
    cells[#cells + 1] = { x, row, ch, color }
  end
  for row = 1, h + 1 do
    local roots = girth > 0 and row == h + 1
    local half = roots and girth + 1 or min(girth, max(0, floor((row / h - 0.47) * 5)))
    if half == 0 then
      add(0, row, "|", bark)
    else
      for x = -half, half do
        local ch = (row + x + center) % 4 == 0 and ":" or "|"
        if roots then
          if x == -half then ch = "/" end
          if x == half then ch = "\\" end
        end
        add(x, row, ch, x < 0 and barkLight or x > 0 and barkShade or twig)
      end
    end
  end
  for branch = 1, 5 do
    local side = (branch + center) % 2 == 0 and 1 or -1
    local root = floor(h * (0.36 + branch * 0.095))
    local length = max(2, floor(halfWidth * (0.32 + branch * 0.11)))
    local slope = side == 1 and "/" or "\\"
    for step = 1, length do
      local x = side * step
      local row = root - ceil(step * 0.55)
      add(x, row, step % 2 == 0 and "_" or slope, twig)
      if step == length or step == length - 2 then
        add(x, row - 1, slope, twig)
      end
    end
  end

  return cells
end

local AUTUMN_CANOPIES = {
  { 0xcaa651, 0xb58a43, 0xa47439, 0x865b30, 0x513922, 0x745426, 0x584122 },
  { 0xc98a55, 0xb37043, 0xa25c36, 0x83482d, 0x50342a, 0x754727, 0x593624 },
  { 0xbf775b, 0xac5946, 0x9a4939, 0x7d3b31, 0x452a29, 0x713a2e, 0x542c26 }
}

local function deciduous_canopy(h, halfWidth, center, position)
  local cells = {}
  local tip = light_by_time(0x78b84e, 0x537738)
  local highlight = light_by_time(0x6da44a, 0x496a32)
  local leaf = light_by_time(0x6f9d55, 0x4a653a)
  local shade = light_by_time(0x436e41, 0x344c32)
  local outline = light_by_time(0x274d31, 0x294632)
  local leavesLit, leavesShade
  local lean = (center % 5 - 2) * 0.06
  local lobes = {
    { lean, 0.23, 0.61, 0.24 },
    { -0.46, 0.41 + lean, 0.58, 0.27 },
    { 0.45, 0.39 - lean, 0.60, 0.26 },
    { lean, 0.51, 0.69, 0.23 }
  }
  local glyphs = { "o", "O", "+", "o", "%", "O", "o" }
  local bottom = floor(h * 0.74)
  if summer then
    tip = light_by_time(0x63954d, 0x42673a)
    highlight = light_by_time(0x528447, 0x3a5b35)
    leaf = light_by_time(0x467543, 0x324d31)
    shade = light_by_time(0x39653a, 0x2a412c)
    outline = light_by_time(0x1f3929, 0x28422e)
    leavesLit = light_by_time(0x244932, 0x172b20)
    leavesShade = light_by_time(0x183a28, 0x102218)
  elseif autumn then
    local side = center > W / 2 and 1 or 0
    local palette = AUTUMN_CANOPIES[(position - 1 + side) % #AUTUMN_CANOPIES + 1]
    tip, highlight, leaf = autumn_light(palette[1]), autumn_light(palette[2]), autumn_light(palette[3])
    shade, outline = autumn_light(palette[4]), autumn_light(palette[5])
    leavesLit, leavesShade = autumn_light(palette[6]), autumn_light(palette[7])
  end
  if filledCanopies then
    lobes = {
      { lean, 0.28, 0.68, 0.30 },
      { -0.42, 0.43 + lean * 0.4, 0.62, 0.30 },
      { 0.42, 0.43 - lean * 0.4, 0.62, 0.31 },
      { lean, 0.55, 0.79, 0.26 }
    }
    bottom = floor(h * 0.81)
  end
  local mask = { [-1] = {}, [bottom + 1] = {} }
  for row = 0, bottom do
    local y = row / h
    mask[row] = {}
    for x = -halfWidth, halfWidth do
      local edge = math.huge
      for _, lobe in ipairs(lobes) do
        edge = min(edge, ((x / halfWidth - lobe[1]) / lobe[3]) ^ 2
          + ((y - lobe[2]) / lobe[4]) ^ 2)
      end
      mask[row][x] = edge < 1
    end
  end
  for row = 0, bottom do
    local band = mask[row]
    for x = -halfWidth, halfWidth do
      if band[x] then
        local texture = (center * 13 + x * (17 + x * 5 + row * 3) + row * 23) % 29
        local edge = not (band[x - 1] and band[x + 1] and mask[row - 1][x] and mask[row + 1][x])
        local light = row / h + (texture % 9 - 4) * 0.045
        local color = edge and outline
          or light < 0.17 and tip or light < 0.34 and highlight or light < 0.55 and leaf or shade
        local ch = edge and (texture % 4 == 0 and "%" or "o") or glyphs[texture % #glyphs + 1]
        local bg
        if filledCanopies and not edge then bg = light < 0.47 and leavesLit or leavesShade end
        cells[#cells + 1] = { x, row, ch, color, bg }
      end
    end
  end
  return cells
end

local function evergreen_colors(x)
  local needles, snowColor = light_by_time(0x244b44, 0x1f4d3a), 0xdce6f5
  if clearSunset and winter then
    local glow = winter_sunset_glow(x / max(1, W - 1))
    needles = mix(0x233d39, 0x3c5143, glow * 0.6)
    snowColor = mix(0xb3c2d6, 0xdfc2ac, glow * 0.65)
  end
  return needles, snowColor
end

local function makeTree(x, scale, position)
  local h = floor(6 + scale * 5)
  local halfWidth = max(2, floor(h * 0.65))
  local width = halfWidth * 2 + 1
  local snowRows = winter and settings.treeSnow > 0
    and max(1, floor(h * settings.treeSnow + 0.5)) or 0
  local needles, snowColor = evergreen_colors(x)
  return {
    x = x - halfWidth,
    h = h,
    width = width,
    halfWidth = halfWidth,
    position = position,
    branches = not winter and deciduous_branches(h, halfWidth, x, position) or nil,
    canopy = not winter and deciduous_canopy(h, halfWidth, x, position) or nil,
    needles = needles,
    snowColor = snowColor,
    snowRows = snowRows,
    lights = {}
  }
end

local function addTreeLights(tree)
  local index = 0
  for row = 2, tree.h - 2 do
    local half = min(tree.halfWidth, ceil(row * tree.halfWidth / (tree.h - 1)))
    local first = row % 2 == 0 and -half + 1 or half - 1
    local last = -first
    local step = row % 2 == 0 and 3 or -3
    for offset = first, last, step do
      index = index + 1
      tree.lights[#tree.lights + 1] = {
        row = row,
        offset = offset,
        color = LIGHT_COLORS[(index - 1) % #LIGHT_COLORS + 1],
        phase = index % 2 == 0 and settings.treeLightInterval * 0.5 or 0
      }
    end
  end
end

local function draw_evergreen(tree, top, cx)
  local halfWidth = tree.halfWidth

  for row = 0, tree.h - 1 do
    local half = row == 0 and 0
      or min(halfWidth, ceil(row * halfWidth / (tree.h - 1)))
    local yy = top + row
    if yy >= 0 and yy < GY then
      if row == 0 then
        local color = tree.snowRows > 0 and tree.snowColor or tree.needles
        put(cx, yy, "^", color)
      else
        local snow = row < tree.snowRows
        for xx = cx - half, cx + half do
          if xx >= 0 and xx < W then
            local edge = xx == cx - half or xx == cx + half
            local ch = edge and (xx < cx and "/" or "\\") or "^"
            local color = snow and tree.snowColor or tree.needles
            put(xx, yy, ch, color)
          end
        end
      end
    end
  end

end

local function canopy_sway(tree, t)
  local age = tree.leafShakeAt and t - tree.leafShakeAt
  if age and age >= 0 and age < 0.36 then
    return floor(age / 0.12) % 2 == 0 and 1 or -1
  end
  return 0
end

local function drawTree(tree, top, t)
  local cx = tree.x + floor(tree.width / 2)
  if tree.branches then
    for _, cell in ipairs(tree.branches) do
      put(cx + cell[1], top + cell[2], cell[3], cell[4], cell[5])
    end
    local sway = canopy_sway(tree, t)
    for _, cell in ipairs(tree.canopy) do
      put(cx + cell[1] + sway, top + cell[2], cell[3], cell[4], cell[5])
    end
    return
  end
  draw_evergreen(tree, top, cx)
  for _, light in ipairs(tree.lights) do
    local cycle = floor((t + light.phase) / settings.treeLightInterval)
    if cycle % 2 == 0 then
      put(cx + light.offset, top + light.row, "+", light.color)
    end
  end
  local trunkY = top + tree.h
  local trunkWidth = tree.width >= 9 and 3 or 1
  for row = 0, 1 do
    for xx = cx - floor(trunkWidth / 2), cx + floor(trunkWidth / 2) do
      put(xx, trunkY + row, trunkWidth == 3 and "|" or "I", 0x4a3020)
    end
  end
end

local function read_settings()
  local fireSpeed = clamp(cfg("fire_speed", 1), 0, 5) / 4
  local firePower = clamp(cfg("fire_power", 1), 0, 3)
  return {
    rainDensity = clamp(cfg("rain_density", 1), 0, 5),
    starsDensity = clamp(cfg("stars_density", 1), 0, 5),
    starsSpeed = clamp(cfg("stars_speed", 1), 0, 10),
    starsVariety = clamp(cfg("stars_variety", 1), 0, 1),
    moonPhase = daylight and 0 or floor(clamp(cfg("moon_phase", 0), 0, 3) + 0.5),
    moonSize = floor(clamp(cfg("moon_size", 4), 2, 9) + 0.5),
    moonX = clamp(cfg("moon_x", 75), 0, 100) / 100,
    moonY = clamp(cfg("moon_y", 25), 0, 100) / 100,
    cloudCoverage = clamp(cfg("cloud_coverage", 0), 0, 1),
    cloudSize = floor(clamp(cfg("cloud_size", 0), 0, 3) + 0.5),
    cloudSpeed = clamp(cfg("cloud_speed", 1.5), 0, 12),
    shootingStars = night and clamp(cfg("shooting_stars", 0), 0, 6) or 0,
    snowDensity = clamp(cfg("snow_density", 1), 0, 5),
    snowSpeed = clamp(cfg("snow_speed", 1), 0, 10),
    snowDrift = clamp(cfg("snow_drift", 1), 0, 5),
    wind = clamp(cfg("wind", 0), -20, 20),
    firePower = firePower,
    fireSpeed = fireSpeed,
    fireEnabled = fireSpeed > 0 and firePower > 0,
    fireWidth = clamp(cfg("fire_width", 1), 0.25, 3),
    mouseFirePower = clamp(cfg("mouse_fire_power", 1), 0, 3),
    mouseSnowRadius = clamp(cfg("mouse_snow_radius", 7), 1, 12),
    mouseSnowPull = clamp(cfg("mouse_snow_pull", 1), 0.1, 3),
    mouseSnowLimit = floor(clamp(cfg("mouse_snow_limit", 36), 1, 72) + 0.5),
    treeShakePower = clamp(cfg("tree_shake_power", 1), 0, 3),
    treeCount = floor(clamp(cfg("tree_count", 10), 0, 20) + 0.5),
    treeJitter = clamp(cfg("tree_jitter", 0.25), 0, 0.45),
    treeLightCount = floor(clamp(cfg("tree_light_count", 4), 0, 20) + 0.5),
    treeLightsEnabled = winter and cfg("tree_lights", 1) > 0,
    treeMin = clamp(cfg("tree_min_scale", 0.75), 0.35, 3),
    treeMax = max(clamp(cfg("tree_max_scale", 1.9), 0.35, 4),
                  clamp(cfg("tree_min_scale", 0.75), 0.35, 3)),
    treeSnow = clamp(cfg("tree_snow", 0.15), 0, 1),
    treeLightInterval = clamp(cfg("tree_light_interval", 1.5), 0.25, 30),
    groundTraceSeconds = clamp(cfg("ground_trace_seconds", 10), 1, 60),
    groundTracePermanent = cfg("ground_trace_permanent", 0) > 0,
    coalRate = max(0, cfg("coal_rate", 0.35)),
    glowPower = clamp(cfg("glow_power", 1), 0, 3)
  }
end

local function init_fire()
  FW = max(14, min(max(14, W - 2), floor(W * 0.11 * settings.fireWidth)))
  FH = max(10, min(24, floor(H * 0.28 * (0.7 + settings.firePower * 0.30))))
  FX, FY = floor((W - FW) / 2), GY - 1 - FH
  DECAY = max(2, floor(2 * MAXH / (0.9 * FH) + 0.5))
  for i = 0, FW * FH - 1 do heat[i] = 0 end
end

local function init_stars()
  stars = {}
  if not night then return end
  local starCount = floor(W * GY / 90 * settings.starsDensity)
  for i = 1, starCount do
    local target = rand(1, 3) == 1 and 0x7daaff
      or rand(1, 2) == 1 and 0xffb77d or 0xffedc4
    local tint = mix(0xc3d3ee, target, settings.starsVariety)
    stars[i] = {
      x = rand(0, W - 1),
      y = rand(0, max(0, GY - 8)),
      color = mix(background, tint, 0.72),
      tint = tint,
      bright = mix(tint, 0xffffff, 0.35),
      ph = rand() * 6.28,
      speed = 0.45 + rand() * 0.75,
      twinkle = rand() < 0.55
    }
  end
end

local function init_snow()
  flakes = {}
  local flakeCount = weather == SNOW and floor(W * GY / 60 * settings.snowDensity) or 0
  for i = 1, flakeCount do flakes[i] = resetFlake({}, true) end
  baseFlakeCount = #flakes
end

local function fill_tree_segment(first, last, count)
  if count <= 0 or last <= first then return end
  local spacing = count > 1 and (last - first) / (count - 1) or 0
  for i = 1, count do
    local center = count == 1 and (first + last) * 0.5 or first + (i - 1) * spacing
    center = center + (rand() * 2 - 1) * spacing * settings.treeJitter
    center = floor(clamp(center, first, last))
    local scale = settings.treeMin + rand() * (settings.treeMax - settings.treeMin)
    trees[#trees + 1] = makeTree(center, scale, i)
  end
end

local function layer_filled_canopies()
  -- An outline takes its background from the sky or the leaves behind it.
  local backgrounds = {}
  for _, tree in ipairs(trees) do
    local cx = tree.x + tree.halfWidth
    local top = GY - tree.h - 2
    for _, layer in ipairs({ tree.branches, tree.canopy }) do
      for _, cell in ipairs(layer) do
        local x = cx + cell[1]
        if x >= 0 and x < W then
          local index = (top + cell[2]) * W + x
          cell[5] = cell[5] or backgrounds[index]
          backgrounds[index] = cell[5]
        end
      end
    end
  end
  if autumn then autumnCanopyBackgrounds = backgrounds end
end

local function init_trees()
  trees = {}
  if settings.treeCount > 0 then
    local maxTreeH = floor(6 + settings.treeMax * 5)
    local maxTreeHalf = max(2, floor(maxTreeH * 0.65))
    local leftFirst, leftLast = maxTreeHalf + 2, FX - 8
    local rightFirst, rightLast = FX + FW + 8, W - maxTreeHalf - 2
    local leftLength = max(0, leftLast - leftFirst)
    local rightLength = max(0, rightLast - rightFirst)
    local totalLength = leftLength + rightLength
    local leftCount = totalLength > 0
      and floor(settings.treeCount * leftLength / totalLength + 0.5) or 0
    leftCount = min(settings.treeCount, leftCount)
    local rightCount = settings.treeCount - leftCount
    if leftLength < 4 then leftCount, rightCount = 0, settings.treeCount end
    if rightLength < 4 then rightCount, leftCount = 0, settings.treeCount end

    fill_tree_segment(leftFirst, leftLast, leftCount)
    fill_tree_segment(rightFirst, rightLast, rightCount)
  end
  if filledCanopies then layer_filled_canopies() end
  if settings.treeLightsEnabled then
    local lightCount = min(settings.treeLightCount, #trees)
    for i = 1, lightCount do
      local index = floor(i * (#trees + 1) / (lightCount + 1) + 0.5)
      addTreeLights(trees[index])
    end
  end
end

local function ground_palette(base, texture, fireLight)
  local bg, fg = {}, {}
  for light = 0, 6 do
    bg[light] = mix(base, 0xa0582a, light / 6 * fireLight)
    fg[light] = mix(bg[light], texture, 0.35)
  end
  return bg, fg
end

local AUTUMN_LEAF_CH = { ",", "~", "'" }
local AIRBORNE_LEAF_CH = { "o", "%", "~" }
local AUTUMN_LEAF_COLORS = {
  autumn_light(0xbe873e), autumn_light(0xad642f), autumn_light(0x964737)
}

local function init_falling_leaves()
  fallingLeaves, shakenLeaves = {}, {}
  for _, tree in ipairs(trees) do
    local center = tree.x + tree.halfWidth
    local y = max(0, GY - tree.h * 0.70 - 2)
    for side = -1, 1, 2 do
      local speed = 1.2 + rand() * 1.3
      local fallTime = (GY - y) / speed
      local period = fallTime + 2 + rand() * 4
      local color = AUTUMN_LEAF_COLORS[(#fallingLeaves % #AUTUMN_LEAF_COLORS) + 1]
      fallingLeaves[#fallingLeaves + 1] = {
        x = center + side * tree.halfWidth * 0.85, y = y, speed = speed,
        drift = settings.wind * 0.55 + side * (0.45 + rand() * 0.9),
        phase = rand() * period, fallTime = fallTime, period = period, color = color
      }
    end
  end
end

local function draw_airborne_leaf(leaf, age, foreground)
  local spin = leaf.spin or 0
  local flutter = (sin(age * 2.4 + spin) - sin(spin)) * 1.4
  local x = (leaf.x + leaf.drift * age + flutter) % W
  local y = leaf.y + age * leaf.speed
  local ch = AIRBORNE_LEAF_CH[(floor(age * 2.5) + spin) % #AIRBORNE_LEAF_CH + 1]
  local bg = foreground and autumnCanopyBackgrounds[floor(y) * W + floor(x)] or nil
  put(x, y, ch, leaf.color, bg)
end

local function draw_falling_leaves(t)
  for _, leaf in ipairs(fallingLeaves) do
    local age = (t + leaf.phase) % leaf.period
    if age < leaf.fallTime then draw_airborne_leaf(leaf, age) end
  end
end

local function draw_shaken_leaves(t)
  for i = #shakenLeaves, 1, -1 do
    local leaf = shakenLeaves[i]
    local age = t - leaf.started
    if age < leaf.fallTime then
      draw_airborne_leaf(leaf, age, true)
    else
      table.remove(shakenLeaves, i)
    end
  end
end

local function update_ground_palette()
  local base = spring and light_by_time(0x456148, 0x25382e)
    or light_by_time(0x9daeb4, 0x283146)
  if summer then base = light_by_time(0x4b663c, 0x203823) end
  if autumn then base = light_by_time(0x53432f, 0x282323) end
  if weather == RAIN then base = mix(base, 0x213d42, 0.55) end
  local texture = summer and 0xb0cb79 or spring and 0xb9c68a or 0xe6edf8
  if autumn then texture = autumn_light(0xb99a76) end
  local fireLight = daylight and 0.42 or sunset and 0.56 or 0.7
  groundBg, groundFg = ground_palette(base, texture, fireLight)
  groundReflection = nil
  if clearSunset and winter then
    -- Cache the reflected sky color for each column, at every firelight level.
    groundReflection = {}
    local palettes = {}
    for x = 0, W - 1 do
      local band = floor(winter_sunset_glow(x / max(1, W - 1)) * 12 + 0.5)
      local palette = palettes[band]
      if not palette then
        local snow = mix(0x65768b, 0xaa8e86, band / 12 * 0.55)
        local bg, fg = ground_palette(snow, texture, fireLight)
        palette = { bg = bg, fg = fg }
        palettes[band] = palette
      end
      groundReflection[x] = palette
    end
  end
  return base
end

local function init_ground()
  local cx = FX + FW / 2
  groundCh, groundD, groundAccent = {}, {}, {}
  springFlowers = spring and {} or nil
  local base = update_ground_palette()
  for y = GY, ROWS - 1 do
    for x = 0, W - 1 do
      local i, r = (y - GY) * W + x, rand()
      if autumn then
        if r < 0.18 then
          local leaf = floor(r * 16) + 1
          groundCh[i] = AUTUMN_LEAF_CH[leaf]
          groundAccent[i] = AUTUMN_LEAF_COLORS[leaf]
        else
          groundCh[i] = r < 0.25 and "." or " "
        end
      elseif summer then
        groundCh[i] = r < 0.09 and "v" or r < 0.16 and "'" or r < 0.23 and "/" or r < 0.27 and "." or " "
      elseif spring then
        if r < 0.035 and abs(x - cx) > FW * 0.48 then
          groundCh[i] = r < 0.015 and "*" or "+"
          springFlowers[i] = r < 0.015 and 0xf2dfa0 or r < 0.025 and 0xe6b8cf or 0xd1dcec
          groundAccent[i] = springFlowers[i]
          if not daylight then groundAccent[i] = mix(base, groundAccent[i], 0.65) end
        else
          groundCh[i] = r < 0.12 and "'" or r < 0.19 and "," or r < 0.23 and "." or " "
        end
      else
        groundCh[i] = r < 0.05 and "." or r < 0.08 and "'" or r < 0.10 and "~" or " "
      end
      groundD[i] = sqrt((x - cx) ^ 2 + (2 * (y - GY + 1)) ^ 2) / (FW * 1.8)
    end
  end
end

function init()
  W, H = COLS, VIS_ROWS
  GY = H - max(4, floor(H * 0.12))
  settings = read_settings()
  init_sky()
  init_fire()
  init_stars()
  init_snow()
  init_trees()
  init_ground()
  init_rain()
  if autumn then init_falling_leaves() end

  sparks, coals = {}, {}
  groundTraces = {}
  previousMouseX, previousMouseY = nil, nil
  mouseGatherSuppressed = false
  fireGust = { x = 0, y = 0, dx = 0, dy = 0, strength = 0 }
  fireClock, glowTimer, coalTimer = 0, 0, 0
end

function update_conditions()
  local previous, previousWeather, previousTime = settings, weather, timeOfDay
  read_lighting()
  settings, weather = read_settings(), read_weather()
  local lightingChanged = previousTime ~= timeOfDay
  local weatherChanged = previousWeather ~= weather
  if weatherChanged or lightingChanged then
    update_sky_background()
    update_cloud_colors()
    put = clearSunset and gradient_put or host_put
    text = clearSunset and gradient_text or host_text
    local base = update_ground_palette()
    if spring then
      for i, color in pairs(springFlowers) do
        groundAccent[i] = daylight and color or mix(base, color, 0.65)
      end
    end
    if lightingChanged then
      init_stars()
    else
      for _, star in ipairs(stars) do star.color = mix(background, star.tint, 0.72) end
    end
    if winter then
      for _, tree in ipairs(trees) do
        tree.needles, tree.snowColor = evergreen_colors(tree.x + tree.halfWidth)
      end
    elseif lightingChanged then
      for _, tree in ipairs(trees) do
        local center = tree.x + tree.halfWidth
        tree.branches = deciduous_branches(tree.h, tree.halfWidth, center, tree.position)
        tree.canopy = deciduous_canopy(tree.h, tree.halfWidth, center, tree.position)
      end
      if filledCanopies then layer_filled_canopies() end
    end
  end
  if weatherChanged or lightingChanged or previous.cloudCoverage ~= settings.cloudCoverage then init_sky() end
  if weatherChanged or previous.rainDensity ~= settings.rainDensity then init_rain() end
  if winter and (weatherChanged or previous.snowDensity ~= settings.snowDensity) then init_snow() end
  if weather == RAIN then rainGlyph = settings.wind > 2 and "\\" or settings.wind < -2 and "/" or "|" end
end

local function add_falling_snow(x, y, count, halfWidth, burst)
  local limit = baseFlakeCount + MAX_INTERACTION_FLAKES
  for _ = 1, count do
    if #flakes >= limit then break end
    local l = rand(1, 3)
    local spread = max(1, halfWidth)
    local flake = {
      x = clamp(x + (rand() * 2 - 1) * spread, 0, W - 1),
      y = y + rand() * (burst and max(1, spread * 0.8) or 0.4),
      l = l,
      v = LAYER_V[l] * settings.snowSpeed * (0.8 + rand() * 0.4),
      ph = rand() * 6.28,
      sw = 0.6 + rand(),
      extra = true,
      life = 8,
      kickX = (rand() * 2 - 1) * (burst and (3 + spread * 0.65) or 1.5),
      kickY = burst and -(1.5 + rand() * 2.5) or 0,
      kickTime = burst and 0.9 or 0.35
    }
    flake.impact = snow_landing_row(flake.ph)
    flakes[#flakes + 1] = flake
  end
end

local function tree_at(x, y)
  for i = #trees, 1, -1 do
    local tree = trees[i]
    local top = GY - tree.h - 2
    if x >= tree.x and x < tree.x + tree.width
      and y >= top and y < top + tree.h then
      return tree, top, true
    end
    local cx = tree.x + floor(tree.width / 2)
    local trunkWidth = tree.width >= 9 and 3 or 1
    if x >= cx - floor(trunkWidth / 2) and x <= cx + floor(trunkWidth / 2)
      and y >= top + tree.h and y < top + tree.h + 2 then
      return tree, top, false
    end
  end
end

local function autumn_tree_at(x, y, t)
  x, y = floor(x), floor(y)
  for i = #trees, 1, -1 do
    local tree = trees[i]
    local top = GY - tree.h - 2
    if y >= top and y < GY and x >= tree.x - 1 and x <= tree.x + tree.width then
      local cx = tree.x + tree.halfWidth
      local sway = canopy_sway(tree, t)
      for _, cell in ipairs(tree.canopy) do
        if x == cx + cell[1] + sway and y == top + cell[2] then return tree, top end
      end
      for _, cell in ipairs(tree.branches) do
        if x == cx + cell[1] and y == top + cell[2] then return tree, top end
      end
    end
  end
end

local function shake_autumn_tree(input, t)
  if not input.inside or not input.pressed or settings.treeShakePower <= 0 then return end
  local tree, top = autumn_tree_at(input.x, input.y, t)
  if not tree or #tree.canopy == 0 then return end
  tree.leafShakeAt = t
  local cx = tree.x + tree.halfWidth
  local count = floor(min(32, (8 + tree.h * 0.35) * settings.treeShakePower) + 0.5)
  for i = 1, count do
    if #shakenLeaves >= MAX_SHAKEN_LEAVES then table.remove(shakenLeaves, 1) end
    local cell = tree.canopy[rand(1, #tree.canopy)]
    local y = clamp(top + cell[2], 0, GY - 1)
    local speed = 1.45 + rand() * 1.35
    shakenLeaves[#shakenLeaves + 1] = {
      x = cx + cell[1], y = y, speed = speed, started = t, spin = (i - 1) % #AIRBORNE_LEAF_CH,
      drift = settings.wind * 0.55 + (rand() - 0.5) * 2,
      fallTime = (GY - y) / speed,
      color = AUTUMN_LEAF_COLORS[(i - 1) % #AUTUMN_LEAF_COLORS + 1]
    }
  end
end

local function shed_tree_snow(tree, top)
  local count = floor(min(72, (42 + tree.h * 2) * settings.treeShakePower) + 0.5)
  if count == 0 or #flakes >= baseFlakeCount + MAX_INTERACTION_FLAKES then return end
  local row = tree.snowRows - 1
  local center = tree.x + floor(tree.width / 2)
  tree.snowRows = row
  add_falling_snow(center, top + row, count, tree.halfWidth, true)
end

local function handle_mouse_press(input)
  local tree, top, canopy = tree_at(input.x, input.y)
  if not tree then return false end
  if canopy and tree.snowRows > 0 then
    shed_tree_snow(tree, top)
  end
  return true
end

local function add_ground_trace(x, y, t)
  x, y = floor(x + 0.5), floor(y + 0.5)
  if x < 0 or x >= W or y < GY or y >= ROWS then return end
  local index = (y - GY) * W + x + 1
  groundTraces[index] = settings.groundTracePermanent and -1 or t + settings.groundTraceSeconds
end

local function update_ground_trace(input, t)
  if not input.inside then
    previousMouseX, previousMouseY = nil, nil
    return
  end
  if input.moved then
    local x0, y0 = previousMouseX or input.x, previousMouseY or input.y
    local dx, dy = input.x - x0, input.y - y0
    local steps = min(256, max(1, ceil(max(abs(dx), abs(dy)))))
    for i = 0, steps do
      local k = i / steps
      add_ground_trace(x0 + dx * k, y0 + dy * k, t)
    end
  end
  previousMouseX, previousMouseY = input.x, input.y
end

local function update_fire_gust(input, dt)
  if not settings.fireEnabled then
    fireGust.strength = 0
    return
  end
  fireGust.strength = fireGust.strength * exp(-dt * 0.9)
  local speed = sqrt(input.vx * input.vx + input.vy * input.vy)
  if not input.moved or speed <= 0.1 then return end

  local moveX, moveY = input.dx, input.dy
  local distance = sqrt(moveX * moveX + moveY * moveY)
  if distance < 0.01 then
    moveX, moveY, distance = input.vx, input.vy, speed
  end
  local startX, startY = input.x - moveX, input.y - moveY
  local samples = min(64, max(1, ceil(distance)))
  local bestDistance, hitX, hitY = math.huge, nil, nil
  local fireCenterX, fireCenterY = FX + FW / 2, FY + FH / 2
  for i = 0, samples do
    local k = i / samples
    local x, y = startX + moveX * k, startY + moveY * k
    if x >= FX - 2 and x < FX + FW + 2 and y >= FY - 2 and y < GY then
      local dx, dy = (x - fireCenterX) / FW, (y - fireCenterY) / FH
      local d = dx * dx + dy * dy
      if d < bestDistance then
        bestDistance, hitX, hitY = d, x, y
      end
    end
  end
  if hitX then
    fireGust.x, fireGust.y = hitX, hitY
    fireGust.dx, fireGust.dy = moveX / distance, moveY / distance
    fireGust.strength = max(fireGust.strength,
      min(3.2, speed / 9) * settings.mouseFirePower)
  end
end

local function update_mouse_flakes(input, dt, t)
  if input.pressed then
    mouseGatherSuppressed = handle_mouse_press(input)
  end
  if not input.down then mouseGatherSuppressed = false end

  local gather = weather == SNOW and input.inside and input.down and not mouseGatherSuppressed
  local held = 0
  for _, f in ipairs(flakes) do
    if f.held then
      if gather then
        held = held + 1
      else
        f.held, f.holdX, f.holdY = false, nil, nil
        f.impact = max(f.impact, min(H - 1, floor(f.y)))
      end
    end
  end
  if gather and held < settings.mouseSnowLimit then
    for _, f in ipairs(flakes) do
      if not f.held and not f.landed and held < settings.mouseSnowLimit then
        local dx, dy = f.x - input.x, f.y - input.y
        if dx * dx + dy * dy <= settings.mouseSnowRadius ^ 2 then
          f.held = true
          f.holdX, f.holdY = dx * 0.35, dy * 0.35
          held = held + 1
        end
      end
    end
  end

  for i = #flakes, 1, -1 do
    local f = flakes[i]
    if f.extra and (f.landed or f.life <= 0) then
      flakes[i] = flakes[#flakes]
      flakes[#flakes] = nil
    elseif f.landed then
      resetFlake(f, false)
    elseif f.held then
      local pull = min(1, dt * 10 * settings.mouseSnowPull)
      f.x = f.x + (input.x + f.holdX - f.x) * pull
      f.y = f.y + (input.y + f.holdY - f.y) * pull
    else
      if f.kickTime > 0 then
        f.kickTime = max(0, f.kickTime - dt)
        f.kickX = f.kickX * exp(-2.4 * dt)
        f.kickY = f.kickY + 8 * dt
        if f.kickTime == 0 then f.kickX, f.kickY = 0, 0 end
      end
      f.x = (f.x + (settings.wind
        + sin(t * f.sw + f.ph) * 0.4 * f.l * settings.snowDrift
        + f.kickX) * dt) % W
      f.y = f.y + (f.v + f.kickY) * dt
      if f.extra and f.v == 0 then f.life = f.life - dt end
      if f.y >= f.impact then
        f.y, f.landed = f.impact, true
      end
    end
  end
end

local function draw_snow()
  for i = #flakes, 1, -1 do
    local f = flakes[i]
    local x, y = floor(f.x), floor(f.y)
    local bg = x >= 0 and x < W and y >= GY and y < ROWS and ground_background(x, y) or nil
    put(x, y, LAYER_CH[f.l], LAYER_COL[f.l], bg)
  end
end

local function draw_background(t)
  if clearSunset then
    for y = 0, GY - 1 do
      for i, bg in ipairs(sunsetBands[y]) do
        fill((i - 1) * sunsetBandWidth, y, sunsetBandWidth, 1, " ", bg, bg)
      end
    end
  end
  for _, s in ipairs(stars) do
    local b = s.twinkle and sin(t * s.speed * settings.starsSpeed + s.ph) or -1
    local bright = b > 0.72
    put(s.x, s.y, bright and "+" or ".", bright and s.bright or s.color)
  end
  for _, cell in ipairs(sunCells) do put(cell[1], cell[2], cell[3], cell[4], cell[5]) end
  if settings.moonPhase > 0 or settings.cloudCoverage > 0 or settings.shootingStars > 0 then draw_sky(t) end
end

local function draw_ground(t, dt)
  if settings.fireEnabled then
    glowTimer = glowTimer - dt
    if glowTimer <= 0 then
      glowTimer = 0.33
      glow = (0.85 + rand() * 0.3) * settings.glowPower
    end
  else
    glow = 0
  end

  for y = GY, ROWS - 1 do
    local row = (y - GY) * W
    for x = 0, W - 1 do
      local i = row + x
      local l = min(6, floor(max(0, 1 - groundD[i]) * glow * 6))
      local reflection = groundReflection and groundReflection[x]
      local bg = reflection and reflection.bg[l] or groundBg[l]
      local fg = reflection and reflection.fg[l] or groundFg[l]
      put(x, y, groundCh[i], groundAccent[i] or fg, bg)
      local traceExpiry = groundTraces[i + 1]
      if traceExpiry then
        if traceExpiry == -1 or traceExpiry > t then
          put(x, y, "*", 0x111827, bg)
        else
          groundTraces[i + 1] = nil
        end
      end
    end
  end
end

local function draw_fire_logs()
  -- Crossed support logs and a broad base, with the ground kept on row GY.
  local logY = GY - 1
  local cx = FX + floor(FW / 2)
  local rise = max(2, floor(FH * 0.22))
  local span = max(3, floor(FW * 0.42))
  for i = 0, span do
    local y = logY - floor(i * rise / span)
    local leftX, rightX = cx - span + i, cx + span - i
    local bark = i % 4 == 0 and "#" or "="
    put(leftX, y, i % 4 == 0 and "/" or bark, 0x70401f)
    put(leftX, y - 1, bark, 0x5c3317)
    put(rightX, y, i % 4 == 0 and "\\" or bark, 0x70401f)
    put(rightX, y - 1, bark, 0x5c3317)
  end
  local baseLeft, baseRight = cx - span - 1, cx + span + 1
  for x = baseLeft, baseRight do
    local i = x - baseLeft
    put(x, logY, i % 5 == 0 and "#" or "=", i % 5 == 0 and 0x80502d or 0x5c3317)
    if i % 6 == 2 then put(x, logY - 1, ".", 0x9a5428) end
  end
end

local function draw_flames(dt)
  fireClock = fireClock + dt * settings.fireSpeed
  while fireClock >= 1 / 30 do
    stepFire()
    fireClock = fireClock - 1 / 30
  end
  for y = 0, FH - 1 do
    local windShift = floor(settings.wind * 0.035 * (FH - 1 - y) + 0.5)
    local vertical = y / max(1, FH - 1)
    local halfWidth = FW * 0.5 * (0.15 + 0.85 * vertical ^ 0.78)
    local center = (FW - 1) * 0.5
    for x = 0, FW - 1 do
      local screenX, screenY = FX + x, FY + y
      local dx, dy = (screenX - fireGust.x) / 5, (screenY - fireGust.y) / 3
      local influence = exp(-(dx * dx + dy * dy)) * fireGust.strength
      local warp = 4 * influence
      local sourceX = clamp(x - floor(fireGust.dx * warp + 0.5), 0, FW - 1)
      local sourceY = clamp(y - floor(fireGust.dy * warp + 0.5), 0, FH - 1)
      local h = clamp(floor(heat[sourceY * FW + sourceX] or 0) - floor(influence * 10), 0, MAXH)
      if h > 3 and abs(x - center) <= halfWidth then
        local ch = fireCh[h] or " "
        put(FX + x + windShift, FY + y, ch, fireCol[h] or 0xff8420)
      end
    end
  end
end

local function update_sparks(t, dt)
  if rand() < dt * 5 then
    sparks[#sparks + 1] = {
      x = FX + FW / 2 + (rand() - 0.5) * FW * 0.4,
      y = FY + FH * 0.50,
      vy = -(4 + rand() * 6),
      life = 1 + rand() * 1.5,
      ph = rand() * 6.28
    }
  end
  for i = #sparks, 1, -1 do
    local s = sparks[i]
    s.life = s.life - dt
    if s.life <= 0 then
      sparks[i] = sparks[#sparks]; sparks[#sparks] = nil
    else
      s.x = s.x + (sin(t * 4 + s.ph) * 2 + settings.wind * 0.35) * dt
      s.y = s.y + s.vy * dt
      put(s.x, s.y, s.life > 0.8 and "'" or ".", s.life > 0.8 and 0xffc04d or 0xa8481a)
    end
  end
end

local function update_coals(dt)
  coalTimer = coalTimer - dt
  if coalTimer <= 0 then
    coalTimer = 1.2 + rand() * 3.8
    if rand() < clamp(settings.coalRate, 0, 1) then
      local side = rand() < 0.5 and -1 or 1
      coals[#coals + 1] = {
        x = side < 0 and FX + FW * 0.18 or FX + FW * 0.82,
        y = FY + FH * (0.55 + rand() * 0.25),
        vx = side * (1.2 + rand() * 2.2) + settings.wind * 0.25,
        vy = -(0.3 + rand() * 1.0),
        life = 1.1 + rand() * 1.2
      }
    end
  end
  for i = #coals, 1, -1 do
    local c = coals[i]
    c.life = c.life - dt
    c.vy = c.vy + dt * 3
    c.x = c.x + c.vx * dt
    c.y = c.y + c.vy * dt
    if c.life <= 0 or c.y >= GY - 1 or c.x < 0 or c.x >= W then
      coals[i] = coals[#coals]; coals[#coals] = nil
    else
      put(c.x, c.y, c.life > 0.8 and "*" or ".", c.life > 0.8 and 0xff7335 or 0x5a1d12)
    end
  end
end

function update(t, dt, input)
  input = input or {
    inside = false, down = false, pressed = false, moved = false,
    x = 0, y = 0, vx = 0, vy = 0
  }
  clear(background)
  draw_background(t)

  update_ground_trace(input, t)
  update_fire_gust(input, dt)
  if autumn then
    shake_autumn_tree(input, t)
    draw_falling_leaves(t)
  end
  if rainBehindTrees then
    draw_ground(t, dt)
    draw_rain(t)
  end
  for _, tree in ipairs(trees) do
    local top = GY - tree.h - 2
    drawTree(tree, top, t)
  end
  if winter then update_mouse_flakes(input, dt, t) end

  if not rainBehindTrees then
    draw_ground(t, dt)
    if weather == RAIN then draw_rain(t) end
  end
  if winter then draw_snow() end
  if autumn then draw_shaken_leaves(t) end
  if settings.fireEnabled then
    draw_fire_logs()
    draw_flames(dt)
    update_sparks(t, dt)
    update_coals(dt)
  end
end
