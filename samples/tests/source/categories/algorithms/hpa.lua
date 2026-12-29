-- Hierarchical path finding across a kingdom of 256 by 256 cells next to A* and jump point search, with a traveler on the path of each one, lakes and rivers that block the way, water that the player digs and only the touched clusters rebuilt.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local navigation2d = require('haylen.navigation2d')
local profiler = require('haylen.debug')
local ui = require('haylen.ui')

local AlgorithmTest = require('categories.algorithms.algorithm-test')
local Art = require('categories.algorithms.art')
local Board = require('categories.algorithms.board')
local Cover = require('categories.algorithms.cover')
local Props = require('categories.algorithms.props')
local Runner = require('categories.algorithms.runner')

local Hpa = haylen.class('Hpa', AlgorithmTest)

Hpa.code = [[
local router = grid:hierarchicalPathfinder({clusterSize = 16})
local path, cost = router:findPath({12, 24}, {243, 247})
grid:setWalkable({120, 40}, false)  -- Water.
router:update({120, 40})  -- Rebuilds only the cluster of the changed cell.]]

local kSize = 256
local kCell = 3.05
local kClusterSize = 16
local kMapX = -372
-- The paths nest: each search draws thinner over the one before, so a stretch they share shows all three colors and a stretch where they part shows each alone. A traveler of the same color walks each one.
local kSearches = {
    {name = 'HPA*', scope = 'hpa', color = '#FFFFC93C', width = 17, team = 'gold'},
    {name = 'A*', scope = 'aStar', color = '#FF1F6FE0', width = 10, team = 'blue'},
    {name = 'Jump point search', scope = 'jumpPoint', color = '#FFFF5A52', width = 4, team = 'red'},
}
local kTravelerHeight, kTravelerSpeed = 74, 150
-- The travelers set out this many seconds apart, so each one shows.
local kApart = 0.7
-- The rivers run along the blocks of the map, this many cells wide, with bridges over them.
local kBlock, kRiver = 64, 3
-- Trees grow only where this many cells around them are land.
local kTrees, kTreeRoom, kTreeHeight = 34, 6, 46
local kLegend = {x = 72, y = -400, width = 690, height = 800}

function Hpa:enter()
    self:frame{
        hint = 'Tap or click to move the goal, or dig water with its brush. Releasing a stroke rebuilds only the clusters it touched. R or the X button makes a new map.',
        code = Hpa.code,
        controls = {
            ui.radioGroup{id = 'brush', items = {{id = 'goal', text = 'Move the goal'}, {id = 'start', text = 'Move the start'}, {id = 'wall', text = 'Dig water'}}, selected = 'goal', onChange = function(event) self.brush = event.selected end},
            ui.checkbox{id = 'clusters', text = 'Show the clusters', checked = true, onChange = function(event) self.showClusters = event.checked end},
            ui.button{id = 'reset', text = 'New map', onClick = function() self:build() end},
        },
        focus = 'brush',
    }
    self.brush, self.showClusters = 'goal', true
    self.random = m.random(61)
    self.art = Art()
    self.props = Props()
    self.lawn, self.water = Cover('lawn'), Cover('water')
    self.board = Board(kSize, kSize, kCell, kMapX, 0)
    self.travelers = {}
    for index, search in ipairs(kSearches) do
        self.travelers[index] = Runner(self.art, kTravelerHeight, kTravelerSpeed, search.team)
    end
    self:build()
end

-- Whether a cell lies on a river, which runs along the middle of every block and leaves two bridges in it.
function Hpa.river(column, row)
    local across, down = (column - kBlock // 2) % kBlock < kRiver, (row - kBlock // 2) % kBlock < kRiver
    return across and not Hpa.bridge(row) or down and not Hpa.bridge(column)
end

function Hpa.bridge(along)
    local offset = along % kBlock
    return offset >= 12 and offset < 18 or offset >= 44 and offset < 50
end

-- Lakes where the noise rises and rivers between the blocks, so paths wind across the whole map from bridge to bridge.
function Hpa:build()
    self.grid = navigation2d.newGrid(kSize, kSize)
    self.walls = {}
    self.stroke, self.painted = nil, {}
    local noise = m.noise2d(self.random:integer(1, 9999))
    for row = 0, kSize - 1 do
        for column = 0, kSize - 1 do
            self:setWall(column, row, noise:fractal(column / 34, row / 34, {octaves = 2}) > 0.3 or Hpa.river(column, row))
        end
    end
    self.start, self.goal = self:open(12, 24), self:open(kSize - 13, kSize - 9)
    profiler.beginScope('hpaBuild')
    self.router = self.grid:hierarchicalPathfinder({clusterSize = kClusterSize})
    profiler.endScope()
    self:repaint()
    self:search()
end

function Hpa:holdsFlag(column, row)
    return column == self.start[1] and row == self.start[2] or column == self.goal[1] and row == self.goal[2]
end

function Hpa:setWall(column, row, wall)
    self.walls[row * kSize + column] = wall or nil
    self.grid:setWalkable({column, row}, not wall)
end

-- Returns the nearest walkable cell along the diagonal from a corner.
function Hpa:open(column, row)
    while self.walls[row * kSize + column] do
        column, row = column + (column < kSize / 2 and 1 or -1), row + (row < kSize / 2 and 1 or -1)
    end
    return {column, row}
end

-- Lays the water of the map and plants the trees where land lies all around, the same ones on every map with the same water.
function Hpa:repaint()
    self.water:clear()
    self.water:addCells(self.board, function(column, row) return self.walls[row * kSize + column] end)
    self.trees = {}
    local random = m.random(7)
    for _ = 1, 400 do
        local column, row = random:integer(kTreeRoom, kSize - 1 - kTreeRoom), random:integer(kTreeRoom, kSize - 1 - kTreeRoom)
        if #self.trees < kTrees and self:isDry(column, row, kTreeRoom) then
            local x, y = self.board:center(column, row)
            self.trees[#self.trees + 1] = {x = x, y = y, name = random:chance(0.5) and 'tree' or 'pine'}
        end
    end
    table.sort(self.trees, function(a, b) return a.y < b.y end)
end

-- Whether every second cell within `room` cells of a cell is land.
function Hpa:isDry(column, row, room)
    for y = row - room, row + room, 2 do
        for x = column - room, column + room, 2 do
            if self.walls[y * kSize + x] then
                return false
            end
        end
    end
    return true
end

function Hpa:search()
    local sx, sy, gx, gy = self.start[1], self.start[2], self.goal[1], self.goal[2]
    local results = {}
    profiler.beginScope('hpa')
    results[1] = {self.router:findPath({sx, sy}, {gx, gy})}
    profiler.endScope()
    profiler.beginScope('aStar')
    results[2] = {self.grid:findPath({sx, sy}, {gx, gy})}
    profiler.endScope()
    profiler.beginScope('jumpPoint')
    results[3] = {self.grid:findPath({sx, sy}, {gx, gy}, {jumpPoint = true})}
    profiler.endScope()
    self.searches = {}
    for index, result in ipairs(results) do
        self.searches[index] = {path = result[1], cost = result[2]}
        self.travelers[index]:follow(self.board:points(result[1] or {self.start}), (index - 1) * kApart)
    end
end

-- A stroke digs water at once, and its release rebuilds the clusters around the cells it changed.
function Hpa:paint()
    local pointer = self.pointer
    self.board:stroke(pointer, function(column, row)
        for y = row, math.min(row + 1, kSize - 1) do
            for x = column, math.min(column + 1, kSize - 1) do
                if not self.walls[y * kSize + x] and not self:holdsFlag(x, y) then
                    self:setWall(x, y, true)
                    self.painted[#self.painted + 1] = self.board:cellRect(x, y)
                end
            end
        end
        local box = self.stroke or {column, row, column + 1, row + 1}
        self.stroke = {math.min(box[1], column), math.min(box[2], row), math.max(box[3], column + 1), math.max(box[4], row + 1)}
    end)
    if pointer.released and self.stroke then
        local box = self.stroke
        self.stroke, self.painted = nil, {}
        profiler.beginScope('hpaUpdate')
        self.router:update({box[1], box[2]}, {math.min(box[3], kSize - 1), math.min(box[4], kSize - 1)})
        profiler.endScope()
        self:repaint()
        self:search()
    end
end

function Hpa:update(dt)
    Hpa.super.update(self, dt)
    if input.pressed('reset') then
        self:build()
    end
    if self.brush == 'wall' then
        self:paint()
    elseif self.pointer.pressed then
        local column, row = self.board:cellAt(self.pointer.worldX, self.pointer.worldY)
        if column and not self.walls[row * kSize + column] then
            self[self.brush] = {column, row}
            self:search()
        end
    end
    for index, search in ipairs(kSearches) do
        self.searches[index].milliseconds = self:timing(search.scope)
        self.travelers[index]:update(dt)
    end
    self:status(string.format('The clusters have %d entrances, built in %s, and the last stroke rebuilt them in %s.', self.router.nodeCount, AlgorithmTest.milliseconds(self:timing('hpaBuild')), AlgorithmTest.milliseconds(self:timing('hpaUpdate'))))
end

function Hpa:draw(area)
    local board = self.board
    self.lawn:paint(board.left, board.top, board.width, board.height, 0)
    Art.frame({board.left, board.top, board.width, board.height}, 30)
    self.water:draw(1, {lineWidth = 3, line = '#FFF3D58D'})
    -- The water of a stroke shows as plain cells until its release fills it in.
    for _, cell in ipairs(self.painted) do
        graphics2d.drawRect(cell, '#FF2FB3C4', {layer = 3})
    end
    if self.showClusters then
        for index = kClusterSize, kSize - 1, kClusterSize do
            local offset = index * kCell
            graphics2d.drawLine(board.left + offset, board.top, board.left + offset, board.top + board.height, 2, '#50103018', {layer = 4})
            graphics2d.drawLine(board.left, board.top + offset, board.left + board.width, board.top + offset, 2, '#50103018', {layer = 4})
        end
    end
    for _, tree in ipairs(self.trees) do
        self.props:draw(tree.name, tree.x, tree.y, kTreeHeight, 5)
    end
    self:drawPaths()
    self:drawLegend()
end

-- The paths lie on one dark band, which sets them apart from the land, with the travelers above them.
function Hpa:drawPaths()
    local board = self.board
    board:drawPath(self.searches[1].path, kSearches[1].width + 7, Art.outline, {layer = 6})
    for index, search in ipairs(kSearches) do
        board:drawPath(self.searches[index].path, search.width, search.color, {layer = 6 + index})
        self.travelers[index]:draw(20 + index * 2)
    end
    local sx, sy = board:center(self.start[1], self.start[2])
    local gx, gy = board:center(self.goal[1], self.goal[2])
    self.art:start(sx, sy + 6, 64, 14)
    self.art:goal(gx, gy + 6, 72, 28)
end

-- The legend sits on a card beside the map: the traveler and the line of each search, what it found and a bar of the time it took.
function Hpa:drawLegend()
    local card = kLegend
    graphics2d.drawShape({card.x, card.y, card.width, card.height}, {radius = 20, color = '#FF1E2433', borderWidth = 2, borderColor = '#FF343D55'})
    local left, right = card.x + 36, card.x + card.width - 36
    graphics2d.drawText(nil, 'Three searches, one kingdom', left, card.y + 32, {size = 36, layer = 1})
    graphics2d.drawText(nil, 'Where the travelers agree, the three colors nest.', left, card.y + 82, {size = 25, color = '#FFAAB4CC', layer = 1})
    local slowest = 0.05
    for _, result in ipairs(self.searches) do
        slowest = math.max(slowest, result.milliseconds or 0)
    end
    for index, search in ipairs(kSearches) do
        local result = self.searches[index]
        local y = card.y + 158 + (index - 1) * 194
        local time = result.milliseconds or 0
        self.art:character(left + 44, y + 132, 138, search.team, 2)
        graphics2d.drawText(nil, search.name, left + 116, y, {size = 32, layer = 1})
        graphics2d.drawText(nil, result.path and string.format('%d cells, a cost of %.0f', #result.path, result.cost) or 'No path between the flags', left + 116, y + 46, {size = 26, color = '#FFAAB4CC', layer = 1})
        local width = right - left - 116
        graphics2d.drawShape({left + 116, y + 92, width, 34}, {radius = 17, color = '#FF2C3147', layer = 1})
        graphics2d.drawShape({left + 116, y + 92, math.max(34, width * time / slowest), 34}, {radius = 17, color = search.color, layer = 2})
        self.art:label(AlgorithmTest.milliseconds(time), left + 116 + width / 2, y + 109, 22, '#FFFFFFFF', 3)
    end
    graphics2d.drawText(nil, string.format('HPA* plans over %d clusters of %d by %d cells first.', (kSize // kClusterSize) * (kSize // kClusterSize), kClusterSize, kClusterSize), left, card.y + card.height - 58, {size = 24, color = '#FFAAB4CC', maxWidth = card.width - 72, layer = 1})
end

return Hpa
