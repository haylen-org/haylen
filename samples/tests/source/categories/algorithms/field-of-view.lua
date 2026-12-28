-- Sight on a grid and in the open: symmetric shadowcasting through the rooms of a castle at night under a fog of war that remembers what was seen, a Bresenham line to a guard and a Bresenham circle of the sight radius, and a visibility polygon that lights a garden among its hedges.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local profiler = require('haylen.debug')
local spatial2d = require('haylen.spatial2d')
local ui = require('haylen.ui')

local AlgorithmTest = require('categories.algorithms.algorithm-test')
local Art = require('categories.algorithms.art')
local Board = require('categories.algorithms.board')
local Cover = require('categories.algorithms.cover')
local picture = require('categories.algorithms.picture')
local Props = require('categories.algorithms.props')

local FieldOfView = haylen.class('FieldOfView', AlgorithmTest)

FieldOfView.code = [[
local map = spatial2d.newCellGrid(40, 21)
map:set(14, 6, 1)  -- Solid cells block sight.
local visible = spatial2d.fieldOfView(map, 2, 2, 10)
local sight, ring = spatial2d.line(2, 2, 22, 13), spatial2d.circle(2, 2, 10)
local polygon = spatial2d.visibilityPolygon({120, 40}, {{{300, 200}, {300, 400}}}, {-740, -400, 1480, 800})]]

local kColumns, kRows, kCell = 40, 21, 38
local kRoom = {13, 10}
local kBounds = {-740, -400, 1480, 800}
-- The night over the cells out of sight: a warm glow over the ones in sight, dusk over the ones seen before and deep blue over the rest.
local kFog = {visible = '#1CFFD98A', seen = '#8C141B3C', hidden = '#D80C1026'}
-- What stands in the rooms and blocks the sight like a wall, and how tall it draws.
local kFurniture = {'barrel', 'crate', 'barrel', 'chest'}
local kFurnitureCount, kFurnitureHeights = 26, {barrel = 58, crate = 56, chest = 54}
local kHedgeLook = {height = 9, side = '#FF1E4A2A', lineWidth = 3, line = Art.outline, color = '#FF9AB4C8'}

function FieldOfView:enter()
    self:frame{
        hint = 'Move the pointer to walk through the castle at night. The grid remembers the cells you saw, and the guard sees you exactly when you see him. The gold squares are the Bresenham circle of the sight radius and the dots the Bresenham line to the guard. R or the X button builds a new map.',
        code = FieldOfView.code,
        controls = {
            ui.formField{label = 'Sight', ui.radioGroup{id = 'mode', items = {{id = 'grid', text = 'Shadowcasting on a grid'}, {id = 'polygon', text = 'Visibility polygon'}}, selected = 'grid', onChange = function(event) self.mode = event.value end}},
            ui.formField{label = 'Sight radius in cells', ui.slider{id = 'radius', value = 10, min = 2, max = 30, step = 1, showValue = true, decimals = 0, onChange = function(event) self.radius = event.value end}},
            ui.button{id = 'forget', text = 'Forget what was seen', onClick = function()
                self.seen = {}
                self.fogKey = nil
            end},
            ui.button{id = 'reset', text = 'New map', onClick = function() self:build() end},
        },
        focus = 'mode',
    }
    self.mode, self.radius = 'grid', 10
    self.random = m.random(79)
    self.board = Board(kColumns, kRows, kCell)
    self.art, self.props = Art(), Props()
    self.floor, self.walls = Cover('stone'), Cover('rock')
    self.lawn, self.hedges = Cover('lawn'), Cover('hedge')
    self.light = function() graphics2d.drawPolygon(self.polygon, '#FFFFFFFF') end
    self:build()
end

-- Rooms of walls with doorways and what stands in them, which the grid holds as solid cells, and hedges as segments for the visibility polygon.
function FieldOfView:build()
    self.grid = spatial2d.newCellGrid(kColumns, kRows)
    self.guard = {22, 13}
    self.viewer = {16, 12}
    for column = 0, kColumns - 1, kRoom[1] do
        for row = 0, kRows - 1 do
            if row % kRoom[2] ~= 4 and row % kRoom[2] ~= 5 then
                self.grid:set(column, row, 1)
            end
        end
    end
    for row = 0, kRows - 1, kRoom[2] do
        for column = 0, kColumns - 1 do
            if column % kRoom[1] ~= 6 and column % kRoom[1] ~= 7 then
                self.grid:set(column, row, 1)
            end
        end
    end
    self.walls:clear()
    self.walls:addCells(self.board, function(column, row) return self.grid:get(column, row) == 1 end)
    self:furnish()
    self:plantHedges()
    self.seen, self.visibleSet, self.sightLine, self.ring = {}, {}, {}, {}
    self.fogKey = nil
end

-- Stands barrels, crates and chests on free cells away from the guard and the viewer.
function FieldOfView:furnish()
    self.furniture = {}
    while #self.furniture < kFurnitureCount do
        local column, row = self.random:integer(1, kColumns - 2), self.random:integer(1, kRows - 2)
        local free = self.grid:get(column, row) == 0
        for _, person in ipairs({self.guard, self.viewer}) do
            free = free and math.abs(column - person[1]) + math.abs(row - person[2]) > 2
        end
        if free then
            self.grid:set(column, row, 1)
            local x, y = self.board:center(column, row)
            self.furniture[#self.furniture + 1] = {name = kFurniture[self.random:integer(1, #kFurniture)], x = x, y = y + kCell * 0.45}
        end
    end
    table.sort(self.furniture, function(a, b) return a.y < b.y end)
end

function FieldOfView:plantHedges()
    self.segments = {}
    local shape = {}
    for _ = 1, 20 do
        local x, y = self.random:range(-700, 600), self.random:range(-380, 300)
        local width, height = self.random:range(46, 180), self.random:range(46, 120)
        local corners = {{x, y}, {x + width, y}, {x + width, y + height}, {x, y + height}}
        for index = 1, 4 do
            self.segments[#self.segments + 1] = {corners[index], corners[index % 4 + 1]}
        end
        shape = m.polygon.unite(shape, corners)
    end
    self.hedges:clear()
    self.hedges:addOutlines(shape)
end

-- Covers the map with fog by what the viewer sees and saw, as a picture of one pixel per cell that blends between the cells, so the edge of sight is soft. It changes only when the cells in sight do.
function FieldOfView:updateFog()
    local key = self.viewer[1] .. ',' .. self.viewer[2] .. ',' .. self.radius
    if key == self.fogKey then
        return
    end
    self.fogKey = key
    self.fog = picture.cells(kColumns, kRows, function(column, row)
        local cell = row * kColumns + column
        return self.visibleSet[cell] and kFog.visible or self.seen[cell] and kFog.seen or kFog.hidden
    end, true)
end

function FieldOfView:update(dt)
    FieldOfView.super.update(self, dt)
    if input.pressed('reset') then
        self:build()
    end
    if self.mode == 'grid' then
        local column, row = self.board:cellAt(self:aim(-120, 40))
        if column and self.grid:get(column, row) == 0 then
            self.viewer = {column, row}
        end
        profiler.beginScope('fieldOfView')
        self.visible = spatial2d.fieldOfView(self.grid, self.viewer[1], self.viewer[2], self.radius)
        profiler.endScope()
        self.visibleSet = {}
        for _, cell in ipairs(self.visible) do
            local key = cell.y * kColumns + cell.x
            self.visibleSet[key] = true
            self.seen[key] = true
        end
        self.sightLine = spatial2d.line(self.viewer[1], self.viewer[2], self.guard[1], self.guard[2])
        self.ring = spatial2d.circle(self.viewer[1], self.viewer[2], self.radius)
        self:updateFog()
        local spotted = self.visibleSet[self.guard[2] * kColumns + self.guard[1]]
        self:status(string.format('%d cells are in sight, shadowcast in %s, and the guard %s.', #self.visible, AlgorithmTest.milliseconds(self:timing('fieldOfView')), spotted and 'sees you' or 'does not see you'))
    else
        local x, y = self:aim(-200, -60)
        self.eye = {x, y}
        local bounds = m.rect2d(kBounds)
        if bounds:contains({x, y}) then
            profiler.beginScope('visibilityPolygon')
            self.polygon = spatial2d.visibilityPolygon({x, y}, self.segments, kBounds)
            profiler.endScope()
        end
        self:status(string.format('The %d sides of the hedges leave a polygon of %d corners, found in %s.', #self.segments, self.polygon and #self.polygon or 0, AlgorithmTest.milliseconds(self:timing('visibilityPolygon'))))
    end
end

-- The painted castle lies under the night, the circle of the sight radius shows as gold squares and the line to the guard as dots, and the guard stands in the dark until the viewer sees him.
function FieldOfView:renderGrid()
    local board = self.board
    self.floor:paint(board.left, board.top, board.width, board.height, 0, '#FFB8B4CC')
    self.walls:draw(1, {height = 10, side = '#FF5F5A80', lineWidth = 3, line = Art.outline, shadow = 9})
    for _, thing in ipairs(self.furniture) do
        Art.shadow(thing.x, thing.y - 3, kCell * 1.1, 4)
        self.props:draw(thing.name, thing.x, thing.y + 3, kFurnitureHeights[thing.name], 4)
    end
    if self.fog then
        board:drawPicture(self.fog, {layer = 6})
    end
    Art.frame(board:bounds(), 14)

    for _, cell in ipairs(self.ring) do
        if board:contains(cell.x, cell.y) then
            graphics2d.drawShape(board:cellRect(cell.x, cell.y, 6), {radius = 6, color = '#30FFD36B', borderWidth = 2.5, borderColor = '#C0FFD36B', layer = 7})
        end
    end
    local spotted = self.visibleSet[self.guard[2] * kColumns + self.guard[1]]
    for _, cell in ipairs(self.sightLine) do
        local x, y = board:center(cell.x, cell.y)
        graphics2d.drawCircle(x, y, 6, spotted and '#FFFFE07A' or '#C0FF6B5E', {layer = 8})
    end

    local vx, vy = board:center(self.viewer[1], self.viewer[2])
    local gx, gy = board:center(self.guard[1], self.guard[2])
    local layer = spotted and 9 or 5
    Art.shadow(gx, gy + kCell * 0.4, kCell * 1.2, layer)
    self.props:draw('guard', gx, gy + kCell * 0.5, 92, layer, gx > vx)
    if spotted then
        self.art:label('He sees you', gx, gy - 74, 24, '#FFFFE07A', 11)
    end
    Art.shadow(vx, vy + kCell * 0.4, kCell * 1.2, 9)
    self.art:character(vx, vy + kCell * 0.45, 88, 'blue', 10, gx < vx)
end

-- The garden lies in the night, and the polygon that the viewer sees shows it in the light of its lantern, among the hedges.
function FieldOfView:renderPolygon()
    self.lawn:paint(kBounds[1], kBounds[2], kBounds[3], kBounds[4], 0, '#FF3E5478')
    if self.polygon and #self.polygon > 2 then
        graphics2d.pushMask(self.light, {layer = 1})
        self.lawn:paint(kBounds[1], kBounds[2], kBounds[3], kBounds[4], 0, '#FFFFF2C8')
        graphics2d.popMask()
        graphics2d.drawStroke(FieldOfView.flat(self.polygon), {width = 3, color = '#B0FFE9A0', closed = true, join = 'round', layer = 2})
    end
    self.hedges:draw(3, kHedgeLook)
    Art.frame(kBounds, 10)
    if self.eye then
        Art.shadow(self.eye[1], self.eye[2] + 12, 40, 7)
        self.art:character(self.eye[1], self.eye[2] + 14, 88, 'blue', 8)
    end
end

function FieldOfView.flat(points)
    local flat = {}
    for _, point in ipairs(points) do
        flat[#flat + 1] = point.x
        flat[#flat + 1] = point.y
    end
    return flat
end

function FieldOfView:draw(area)
    if self.mode == 'grid' then
        self:renderGrid()
    else
        self:renderPolygon()
    end
end

return FieldOfView
