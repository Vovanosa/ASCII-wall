font = { name = "Consolas", size = 12 }
background = 0x0b121e

local floor, min, max = math.floor, math.min, math.max
local random = math.random
local root3 = math.sqrt(3)
local draw_time, hold_time = 60, 8

local function grid_maps(cells)
  local maps = {}
  for index, cell in ipairs(cells) do
    maps[index] = {index / #cells, 1/3, 0, 0, 1/3, (cell % 3) / 3, (cell // 3) / 3}
  end
  return maps
end

local branch_angle, branch_scale = math.pi / 5, 0.68
local branch_cos = branch_scale * math.cos(branch_angle)
local branch_sin = branch_scale * math.sin(branch_angle)
-- Alternating turns maximize height. Two turns toward horizontal, followed by
-- alternating turns, maximize horizontal reach.
local tree_height = (1 + branch_cos) / (1 - branch_scale^2)
local tree_half_width = branch_sin + branch_scale^2 * math.sin(2 * branch_angle) / (1 - branch_scale)

-- Each map stores a cumulative probability, a 2x2 matrix, and an offset.
-- Repeatedly choosing and applying a map is the chaos game.
-- These indices match the Fractal choices in discover.c. Zero cycles through them.
local patterns = {
  { -- Sierpinski triangle: go halfway toward a random vertex.
    bounds = {0, 0, 1, root3 / 2},
    colors = {0x7797f0, 0x74a9f6, 0x72bcf8, 0x7ad4fa, 0xa2e7fb},
    maps = {
      {1/3, 0.5, 0, 0, 0.5, 0, 0},
      {2/3, 0.5, 0, 0, 0.5, 0.5, 0},
      {1,   0.5, 0, 0, 0.5, 0.25, root3 / 4},
    },
  },
  { -- Barnsley fern: stem, main frond, left leaflet, right leaflet.
    bounds = {-2.25, 0, 2.75, 10.1},
    colors = {0x55a580, 0x61bb8c, 0x76ce92, 0x96dd9b, 0xb9eca8},
    maps = {
      {0.01,  0,     0,     0,     0.16, 0, 0},
      {0.86,  0.85,  0.04, -0.04,  0.85, 0, 1.6},
      {0.93,  0.20, -0.26,  0.23,  0.22, 0, 1.6},
      {1,    -0.15,  0.28,  0.26,  0.24, 0, 0.44},
    },
  },
  { -- Sierpinski carpet: shrink to a third and move into a noncentral square.
    bounds = {0, 0, 1, 1},
    colors = {0x9b8bea, 0xb995ee, 0xd39eee, 0xe9afea, 0xf3c3e8},
    maps = grid_maps({0, 1, 2, 3, 5, 6, 7, 8}),
  },
  { -- Heighway dragon: rotate and shrink into one of two joined copies.
    bounds = {-1/3, -1/3, 7/6, 2/3},
    colors = {0xef9a72, 0xf3aa73, 0xf8bd7d, 0xf9cf91, 0xfbe0a5},
    maps = {
      {0.5,  0.5, -0.5,  0.5,  0.5, 0, 0},
      {1,   -0.5, -0.5,  0.5, -0.5, 1, 0},
    },
  },
  { -- Koch snowflake: four maps for one edge, copied around a triangle.
    bounds = {0, -root3 / 6, 1, root3 / 2},
    colors = {0x83aee3, 0xabc8e8, 0xcddff3, 0xe6f1fc, 0xf2f9ff},
    maps = {
      {0.25, 1/3, 0, 0, 1/3, 0, 0},
      {0.50, 1/6, root3/6, -root3/6, 1/6, 1/3, 0},
      {0.75, 1/6, -root3/6, root3/6, 1/6, 1/2, -root3/6},
      {1,    1/3, 0, 0, 1/3, 2/3, 0},
    },
    -- Cosine, sine, and offset for each side of the triangle.
    copies = {{1, 0, 0, 0}, {-0.5, root3/2, 1, 0}, {-0.5, -root3/2, 0.5, root3/2}},
  },
  { -- Fractal tree: project onto the trunk, or branch from its top.
    bounds = {-tree_half_width, 0, tree_half_width, tree_height},
    colors = {0xbf7951, 0xd69558, 0xc8a95f, 0xadbf6e, 0xc6d778, 0xe0e98f},
    maps = {
      {0.21, 0, 0, 0, 1/tree_height, 0, 0},
      {0.605, branch_cos, -branch_sin, branch_sin, branch_cos, 0, 1},
      {1,     branch_cos, branch_sin, -branch_sin, branch_cos, 0, 1},
    },
  },
  { -- Vicsek fractal: the center and four corners of a thirds grid.
    bounds = {0, 0, 1, 1},
    colors = {0x4ea69d, 0x55baaa, 0x69d0bc, 0x84e1cf, 0xb4f1de},
    maps = grid_maps({0, 2, 4, 6, 8}),
  },
  { -- Hexaflake: shrink to a third at the center and at six outer positions.
    bounds = {-1, -root3/2, 1, root3/2},
    colors = {0x65a0c9, 0x7dbad9, 0x98d4e5, 0xb9e8ef, 0xe2fcfa},
    maps = {
      {1/7, 1/3, 0, 0, 1/3, 0, 0},
      {2/7, 1/3, 0, 0, 1/3, 2/3, 0},
      {3/7, 1/3, 0, 0, 1/3, 1/3, root3/3},
      {4/7, 1/3, 0, 0, 1/3, -1/3, root3/3},
      {5/7, 1/3, 0, 0, 1/3, -2/3, 0},
      {6/7, 1/3, 0, 0, 1/3, -1/3, -root3/3},
      {1,   1/3, 0, 0, 1/3, 1/3, -root3/3},
    },
  },
  { -- Levy C curve: rotate the two copies by opposite 45-degree turns.
    bounds = {-0.5, -0.25, 1.5, 1},
    colors = {0x9e79d3, 0xb182db, 0xc98fe1, 0xe1a2e8, 0xf3bce9},
    maps = {
      {0.5, 0.5, -0.5,  0.5, 0.5, 0, 0},
      {1,   0.5,  0.5, -0.5, 0.5, 0.5, 0.5},
    },
  },
  { -- Cantor dust: keep only the four corners of a thirds grid.
    bounds = {0, 0, 1, 1},
    colors = {0xae806a, 0xc28e72, 0xdba47d, 0xedb990, 0xfbd5ae},
    maps = grid_maps({0, 2, 6, 8}),
  },
}

-- Braille cells carry eight independent dots while using the usual text renderer.
local dot_bits = {{1, 2, 4, 64}, {8, 16, 32, 128}}
local plot, mode

local function next_point()
  local roll = random()
  local maps = plot.pattern.maps
  local index = 1
  while roll >= maps[index][1] do index = index + 1 end
  local map = maps[index]
  local x, y = plot.x, plot.y
  plot.x = map[2] * x + map[3] * y + map[6]
  plot.y = map[4] * x + map[5] * y + map[7]
end

local function begin_drawing(id)
  local pattern = patterns[id]
  local left, bottom, right, top = table.unpack(pattern.bounds)
  local width, height = 2 * COLS, 4 * max(1, VIS_ROWS)
  local dot_width, dot_height = CELL_WIDTH / 2, CELL_HEIGHT / 4
  local scale = min(0.86 * (width - 1) * dot_width / (right - left),
    0.88 * (height - 1) * dot_height / (top - bottom))
  local sx, sy = scale / dot_width, scale / dot_height
  local area = (right - left) * sx * (top - bottom) * sy
  local limit = min(65000, max(12000, floor(0.4 * area)))
  plot = {
    id = id, pattern = pattern, cols = COLS, rows = VIS_ROWS,
    cell_width = CELL_WIDTH, cell_height = CELL_HEIGHT,
    sx = sx, sy = sy, origin_x = (width - 1 - (left + right) * sx) / 2,
    origin_y = (height - 1 + (bottom + top) * sy) / 2,
    x = 0, y = 0, masks = {}, colors = {}, progress = 0, limit = limit,
    hold = hold_time,
  }
  for i = 1, 24 do next_point() end
  local colors = pattern.colors
  for row = 0, VIS_ROWS - 1 do
    local y = (plot.origin_y - row * 4 - 1.5) / sy
    local band = floor((y - bottom) * #colors / (top - bottom)) + 1
    plot.colors[row] = colors[max(1, min(#colors, band))]
  end
  clear(background)
end

local function draw_point()
  next_point()
  local x, y = plot.x, plot.y
  local copies = plot.pattern.copies
  if copies then
    local c, s, dx, dy = table.unpack(copies[random(#copies)])
    x, y = c * x - s * y + dx, s * x + c * y + dy
  end
  x = floor(plot.origin_x + x * plot.sx + 0.5)
  y = floor(plot.origin_y - y * plot.sy + 0.5)
  if x < 0 or x >= 2 * plot.cols or y < 0 or y >= 4 * plot.rows then return end
  local col, row = x // 2, y // 4
  local index = row * plot.cols + col
  local before = plot.masks[index] or 0
  local mask = before | dot_bits[x % 2 + 1][y % 4 + 1]
  if mask == before then return end
  plot.masks[index] = mask
  put(col, row, 0x2800 + mask, plot.colors[row])
end

local function selected_mode()
  local id = scene_value("fractal", 0)
  return patterns[id] and id or 0
end

function init()
  mode = selected_mode()
  begin_drawing(max(1, mode))
end

function update(_, dt)
  local selected = selected_mode()
  if selected ~= mode then
    mode = selected
    begin_drawing(max(1, mode))
  elseif COLS ~= plot.cols or VIS_ROWS ~= plot.rows or
    CELL_WIDTH ~= plot.cell_width or CELL_HEIGHT ~= plot.cell_height then
    begin_drawing(plot.id)
  end
  if VIS_ROWS < 1 then return end
  -- The renderer retains the previous dots. Speed only changes the point budget.
  local speed = max(1, min(200, scene_value("speed", 100))) / 100
  while dt > 0 do
    if plot.progress < plot.limit then
      local rate = plot.limit * speed / draw_time
      local remaining = (plot.limit - plot.progress) / rate
      local elapsed = min(dt, remaining)
      local previous = floor(plot.progress)
      plot.progress = elapsed == remaining and plot.limit or plot.progress + elapsed * rate
      dt = dt - elapsed
      for i = previous + 1, floor(plot.progress) do draw_point() end
    else
      local elapsed = min(dt, plot.hold)
      plot.hold = plot.hold - elapsed
      dt = dt - elapsed
      if plot.hold == 0 then
        begin_drawing(mode == 0 and plot.id % #patterns + 1 or mode)
      end
    end
  end
end
