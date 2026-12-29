-- Paths over a land of painted tiles on the grid layouts of Tiled, where the way around the water turns into sand: hexagonal maps that shift rows or columns, isometric maps and staggered isometric maps, each with the topology `navigation2d` reads.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local navigation2d = require('haylen.navigation2d')
local ui = require('haylen.ui')

local AlgorithmTest = require('categories.algorithms.algorithm-test')
local Art = require('categories.algorithms.art')
local Runner = require('categories.algorithms.runner')

local HexIso = haylen.class('HexIso', AlgorithmTest)

HexIso.code = [[
local hexes = navigation2d.newGrid(18, 12, {topology = 'hexagonal'})  -- Shifted rows.
local columns = navigation2d.newGrid(20, 9, {topology = 'hexagonal', staggerAxis = 'x'})
local diamonds = navigation2d.newGrid(12, 24, {topology = 'staggered'})
local isometric = navigation2d.newGrid(14, 14)  -- Isometric maps step like square ones.
local path, cost = hexes:findPath({0, 0}, {17, 11})  -- Steps through the six sides.
hexes:setWalkable({4, 6}, false)  -- Water, which the path goes around.]]

local kRadius = 26
local kSqrt3 = math.sqrt(3)
local kTile = 72
local kPickDistance = 40
-- The land drops this far at its edges, in the units of a layout, and its soil shows there.
local kDepth = 9
-- The coats of the slab under the tiles from the lowest: how far each cell grows, how far it moves down, its color and its layer.
local kSlab = {
    {scale = 1.1, drop = kDepth, color = '#FF4A2412', layer = 0},
    {scale = 1, drop = kDepth * 0.7, color = '#FF8A4B22', layer = 1},
    {scale = 1.02, drop = 0, color = '#FF3F7F33', layer = 2},
}
-- The water rises where the noise passes this height, which leaves lakes with land between them.
local kWater = 0.16
-- The runner stands this tall and crosses this many world units a second.
local kRunnerHeight, kRunnerSpeed = 84, 230

-- The painted tiles: the image of each shape, the size of one tile in it and the column of each ground.
local kHexTiles = {path = 'tiled/tiles/hexagons.png', width = 256, height = 288}
local kDiamondTiles = {path = 'tiled/tiles/diamonds.png', width = 288, height = 160}
local kGrounds = {grass = 0, water = 1, sand = 2}

-- Each layout gives the grid size, its topology, where the center and the corners of a cell are, with odd rows or columns shifted like Tiled's default stagger index, and the tiles it draws, which a grid of shifted columns turns by a quarter.
local kLayouts = {
    hexRows = {columns = 18, rows = 12, layout = {topology = 'hexagonal'}, tiles = kHexTiles, tileWidth = kSqrt3 * kRadius, tileHeight = kRadius * 2, center = function(column, row)
        return column * kSqrt3 * kRadius + (row % 2) * kSqrt3 * kRadius / 2, row * 1.5 * kRadius
    end, corner = function(index) return math.cos(math.rad(60 * index - 90)) * kRadius, math.sin(math.rad(60 * index - 90)) * kRadius end},
    hexColumns = {columns = 20, rows = 9, layout = {topology = 'hexagonal', staggerAxis = 'x'}, tiles = kHexTiles, tileWidth = kSqrt3 * kRadius, tileHeight = kRadius * 2, turn = math.pi / 2, center = function(column, row)
        return column * 1.5 * kRadius, row * kSqrt3 * kRadius + (column % 2) * kSqrt3 * kRadius / 2
    end, corner = function(index) return math.cos(math.rad(60 * index)) * kRadius, math.sin(math.rad(60 * index)) * kRadius end},
    isometric = {columns = 14, rows = 14, layout = {topology = 'square'}, tiles = kDiamondTiles, tileWidth = kTile, tileHeight = kTile / 2, center = function(column, row)
        return (column - row) * kTile / 2, (column + row) * kTile / 4
    end, corner = function(index) return ({0, kTile / 2, 0, -kTile / 2})[index + 1], ({-kTile / 4, 0, kTile / 4, 0})[index + 1] end, corners = 4},
    staggered = {columns = 12, rows = 24, layout = {topology = 'staggered'}, tiles = kDiamondTiles, tileWidth = kTile, tileHeight = kTile / 2, center = function(column, row)
        return column * kTile + (row % 2) * kTile / 2, row * kTile / 4
    end, corner = function(index) return ({0, kTile / 2, 0, -kTile / 2})[index + 1], ({-kTile / 4, 0, kTile / 4, 0})[index + 1] end, corners = 4},
}

function HexIso:enter()
    self:frame{
        hint = 'Tap or click cells with the selected brush. The path steps through six sides on hexagons and through sides and corners on diamonds, and turns to sand where it goes. Water blocks the way. R or the X button makes a new land.',
        code = HexIso.code,
        controls = {
            ui.formField{label = 'Grid', ui.radioGroup{id = 'layout', items = {{id = 'hexRows', text = 'Hex, shifted rows'}, {id = 'hexColumns', text = 'Hex, shifted columns'}, {id = 'isometric', text = 'Isometric'}, {id = 'staggered', text = 'Staggered isometric'}}, selected = 'hexRows', onChange = function(event) self:build(event.selected) end}},
            ui.formField{label = 'Brush', ui.radioGroup{id = 'brush', items = {{id = 'wall', text = 'Dig or fill water'}, {id = 'start', text = 'Move the start'}, {id = 'goal', text = 'Move the goal'}}, selected = 'wall', onChange = function(event) self.brush = event.selected end}},
            ui.button{id = 'random', text = 'New land', onClick = function() self:build(self.name) end},
        },
        focus = 'layout',
    }
    self.brush = 'wall'
    self.random = m.random(46)
    self.art = Art()
    self.runner = Runner(self.art, kRunnerHeight, kRunnerSpeed)
    self.tiles = {}
    for _, tiles in ipairs({kHexTiles, kDiamondTiles}) do
        self.tiles[tiles] = assets.texture(tiles.path, {filter = 'linear', mipmaps = true})
    end
    self.tileOptions = {source = {0, 0, 0, 0}, width = 0, height = 0, rotation = 0, layer = 0}
    self:build('hexRows')
end

function HexIso:build(name)
    self.name, self.shape = name, kLayouts[name]
    local shape = self.shape
    self.start, self.goal = {0, 0}, {shape.columns - 1, shape.rows - 1}
    -- A land whose lakes part the start from the goal gives way to the next one.
    repeat
        self:flood()
    until self.grid:findPath(self.start, self.goal)

    -- The grid is centered on the stage from the extent of its cell centers.
    local left, top, right, bottom = math.huge, math.huge, -math.huge, -math.huge
    for row = 0, shape.rows - 1 do
        for column = 0, shape.columns - 1 do
            local x, y = shape.center(column, row)
            left, top, right, bottom = math.min(left, x), math.min(top, y), math.max(right, x), math.max(bottom, y)
        end
    end
    -- The grid grows to fill the world of the test, with a cell of room around it.
    local width, height = right - left + kTile * 1.2, bottom - top + kTile * 1.2
    self.scale = math.min(1500 / width, 780 / height)
    self.offset = {-(left + right) / 2, -(top + bottom) / 2}
    self:buildSlab()
    self:search()
end

-- Makes a land with lakes where the noise rises, but under neither end of the path.
function HexIso:flood()
    local shape = self.shape
    local noise = m.noise2d(self.random:integer(1, 9999))
    self.grid = navigation2d.newGrid(shape.columns, shape.rows, shape.layout)
    self.walls = {}
    for row = 0, shape.rows - 1 do
        for column = 0, shape.columns - 1 do
            local x, y = shape.center(column, row)
            if noise:fractal(x / 210, y / 160, {octaves = 2}) > kWater then
                self:setWall(column, row, true)
            end
        end
    end
    self:setWall(self.start[1], self.start[2], false)
    self:setWall(self.goal[1], self.goal[2], false)
end

function HexIso:setWall(column, row, wall)
    self.walls[row * self.shape.columns + column] = wall or nil
    self.grid:setWalkable({column, row}, not wall)
end

function HexIso:center(column, row)
    local x, y = self.shape.center(column, row)
    return (x + self.offset[1]) * self.scale, (y + self.offset[2]) * self.scale
end

function HexIso:cellAt(x, y)
    local reach = kPickDistance * self.scale
    local best, bestColumn, bestRow = reach * reach, nil, nil
    for row = 0, self.shape.rows - 1 do
        for column = 0, self.shape.columns - 1 do
            local cx, cy = self:center(column, row)
            local distance = (cx - x) ^ 2 + (cy - y) ^ 2
            if distance < best then
                best, bestColumn, bestRow = distance, column, row
            end
        end
    end
    return bestColumn, bestRow
end

function HexIso:search()
    self.path, self.cost = self.grid:findPath({self.start[1], self.start[2]}, {self.goal[1], self.goal[2]})
    self.onPath, self.trail = {}, {}
    for _, cell in ipairs(self.path or {{x = self.start[1], y = self.start[2]}}) do
        self.onPath[cell.y * self.shape.columns + cell.x] = true
        local x, y = self:center(cell.x, cell.y)
        self.trail[#self.trail + 1] = x
        self.trail[#self.trail + 1] = y
    end
    self.runner:follow(self.trail)
end

function HexIso:update(dt)
    HexIso.super.update(self, dt)
    if input.pressed('reset') then
        self:build(self.name)
    end
    if self.pointer.pressed then
        local column, row = self:cellAt(self.pointer.worldX, self.pointer.worldY)
        if column then
            if self.brush == 'wall' then
                self:setWall(column, row, not self.walls[row * self.shape.columns + column])
            else
                self:setWall(column, row, false)
                self[self.brush] = {column, row}
            end
            self:search()
        end
    end
    self.runner:update(dt)
    local layout = self.grid.topology == 'square' and 'keeps its rows straight' or self.grid.staggerAxis == 'x' and 'shifts every other column' or 'shifts every other row'
    self:status(string.format('The topology "%s" %s, %s.', self.grid.topology, layout, self.path and string.format('with a path of %d cells and a cost of %.1f', #self.path, self.cost) or 'with no path between the flags'))
end

-- Builds the outlines of the slab of soil under the tiles once, since only another layout or another land changes them.
function HexIso:buildSlab()
    self.slab = {}
    for _, coat in ipairs(kSlab) do
        local outlines = {}
        for row = 0, self.shape.rows - 1 do
            for column = 0, self.shape.columns - 1 do
                outlines[#outlines + 1] = self:outline(column, row, coat.scale, coat.drop)
            end
        end
        self.slab[#self.slab + 1] = {outlines = outlines, color = coat.color, options = {layer = coat.layer}}
    end
end

-- Returns the outline of a cell, grown by `scale` and moved down by `drop`.
function HexIso:outline(column, row, scale, drop)
    local x, y = self:center(column, row)
    local points = {}
    for index = 0, (self.shape.corners or 6) - 1 do
        local dx, dy = self.shape.corner(index)
        points[#points + 1] = {x + dx * scale * self.scale, y + (dy * scale + drop) * self.scale}
    end
    return points
end

-- Draws a cell with the painted tile of its ground, a little smaller than the cell, so the grid shows between the tiles.
function HexIso:drawTile(column, row, ground, layer)
    local shape, options, source = self.shape, self.tileOptions, self.tileOptions.source
    local tiles = shape.tiles
    local x, y = self:center(column, row)
    source[1], source[2], source[3], source[4] = kGrounds[ground] * tiles.width, 0, tiles.width, tiles.height
    options.width, options.height = shape.tileWidth * 0.96 * self.scale, shape.tileHeight * 0.96 * self.scale
    options.rotation, options.layer = shape.turn or 0, layer
    graphics2d.draw(self.tiles[tiles], x, y, options)
end

-- The land is a slab of soil under its tiles: grass, lakes where the walls are and sand along the path.
function HexIso:draw(area)
    local shape = self.shape
    for _, coat in ipairs(self.slab) do
        for _, outline in ipairs(coat.outlines) do
            graphics2d.drawPolygon(outline, coat.color, coat.options)
        end
    end

    for row = 0, shape.rows - 1 do
        for column = 0, shape.columns - 1 do
            local index = row * shape.columns + column
            self:drawTile(column, row, self.walls[index] and 'water' or self.onPath[index] and 'sand' or 'grass', 3)
        end
    end
    Art.trail(self.trail, 9, 4)

    local sx, sy = self:center(self.start[1], self.start[2])
    local gx, gy = self:center(self.goal[1], self.goal[2])
    self.art:start(sx, sy + 8, 64, 10)
    self.art:goal(gx, gy + 8, 72, 14)
    self.runner:draw(12)
end

return HexIso
