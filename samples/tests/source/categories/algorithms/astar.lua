-- A*, weighted A* and jump point search through the same garden, side by side: a runner follows the path of each one between hedges, mud and both ends that the player paints, and a bar shows how much of the garden the search looked at.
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
local Runner = require('categories.algorithms.runner')

local AStar = haylen.class('AStar', AlgorithmTest)

AStar.code = [[
local grid = navigation2d.newGrid(20, 25)
grid:setWalkable({4, 7}, false)  -- A hedge.
grid:setCost({5, 7}, 5)  -- Mud that costs 5.
local path, cost = grid:findPath({1, 1}, {18, 23}, {heuristic = 'octile', diagonal = true})
print(#path, cost, grid.expandedCount)  -- The cells that the search looked at.
local quick = grid:findPath({1, 1}, {18, 23}, {weight = 2})  -- Weighted A*.
local jumped = grid:findPath({1, 1}, {18, 23}, {jumpPoint = true})  -- Needs grid.uniformCost.]]

local kColumns, kRows, kCell = 20, 25, 25
local kMudCost = 5
local kPanels = {
    {name = 'A*', scope = 'aStar', x = -536},
    {name = 'Weighted A*', scope = 'weighted', x = 0},
    {name = 'Jump point search', scope = 'jumpPoint', x = 536},
}
-- The gardens stand a little above the middle, which leaves the room of the bars and the numbers under them.
local kGardenY = -18
-- The hedges grow in rows of these lengths until they cover this share of the garden.
local kHedge = {shortest = 2, longest = 6, share = 0.26}
-- The first garden shows weighted A* taking a longer way after it looked at far fewer cells.
local kSeed = 347
-- The runners stand this tall and cross this many world units a second.
local kRunnerHeight, kRunnerSpeed = 62, 190

function AStar:enter()
    self:frame{
        hint = 'Paint on any of the three gardens with the selected brush, and R or the X button plants new hedges. Every search runs again at once and shows its path, its cost and how many cells it looked at to find it. The gardens are one grid, and mud slows the runners down.',
        code = AStar.code,
        controls = {
            ui.radioGroup{id = 'brush', items = {{id = 'wall', text = 'Plant hedges'}, {id = 'mud', text = 'Paint mud that costs 5'}, {id = 'floor', text = 'Erase'}, {id = 'start', text = 'Move the start'}, {id = 'goal', text = 'Move the goal'}}, selected = 'wall', onChange = function(event) self.brush = event.selected end},
            ui.formField{label = 'Heuristic', ui.combo{id = 'heuristic', items = {{id = 'octile', text = 'Octile'}, {id = 'manhattan', text = 'Manhattan'}, {id = 'euclidean', text = 'Euclidean'}, {id = 'chebyshev', text = 'Chebyshev'}}, selected = 'octile', onChange = function(event) self:setOption('heuristic', event.selected) end}},
            ui.formField{label = 'Weight of weighted A*', ui.slider{id = 'weight', value = 2, min = 1, max = 5, step = 0.25, showValue = true, onChange = function(event) self:setOption('weight', event.value) end}},
            ui.checkbox{id = 'diagonal', text = 'Diagonal steps', checked = true, onChange = function(event) self:setOption('diagonal', event.checked) end},
            ui.row{gap = 12, alignItems = 'stretch', ui.button{id = 'random', text = 'New hedges', grow = 1, onClick = function() self:randomize() end}, ui.button{id = 'clear', text = 'Clear', grow = 1, onClick = function() self:clear() end}},
        },
        focus = 'brush',
    }
    self.brush = 'wall'
    self.options = {heuristic = 'octile', weight = 2, diagonal = true}
    self.random = m.random(kSeed)
    self.art = Art()
    self.lawn, self.hedges, self.mud = Cover('lawn'), Cover('hedge'), Cover('soil')
    self.grid = navigation2d.newGrid(kColumns, kRows)
    self.cells = {}
    self.start, self.goal = {1, 1}, {kColumns - 2, kRows - 2}
    self.panels = {}
    for index, panel in ipairs(kPanels) do
        self.panels[index] = {name = panel.name, scope = panel.scope, x = panel.x, board = Board(kColumns, kRows, kCell, panel.x, kGardenY), runner = Runner(self.art, kRunnerHeight, kRunnerSpeed)}
    end
    self:randomize()
end

function AStar:setOption(name, value)
    self.options[name] = value
    self.dirty = true
end

-- Whether a cell holds the start or the goal, which nothing covers.
function AStar:isEnd(column, row)
    return (column == self.start[1] and row == self.start[2]) or (column == self.goal[1] and row == self.goal[2])
end

function AStar:paint(column, row, kind)
    if self:isEnd(column, row) then
        return
    end
    self.cells[row * kColumns + column] = kind
    self.grid:setWalkable({column, row}, kind ~= 'wall')
    self.grid:setCost({column, row}, kind == 'mud' and kMudCost or 1)
    self.dirty = true
end

-- Plants straight hedges, each a row of cells along one of the axes, until they cover their share of the garden.
function AStar:randomize()
    self:clear()
    local random = self.random
    local planted = 0
    while planted < kHedge.share * kColumns * kRows do
        local column, row = random:integer(0, kColumns - 1), random:integer(0, kRows - 1)
        local across = random:chance(0.5)
        for _ = 1, random:integer(kHedge.shortest, kHedge.longest) do
            if column < kColumns and row < kRows and self.cells[row * kColumns + column] ~= 'wall' and not self:isEnd(column, row) then
                self:paint(column, row, 'wall')
                planted = planted + 1
            end
            column, row = column + (across and 1 or 0), row + (across and 0 or 1)
        end
    end
end

function AStar:clear()
    for row = 0, kRows - 1 do
        for column = 0, kColumns - 1 do
            self:paint(column, row, 'floor')
        end
    end
end

-- Runs one search and returns its path with its cost and the cells it looked at.
function AStar:findPath(options)
    local path, cost = self.grid:findPath(self.start, self.goal, options)
    return {path = path, cost = cost, looked = self.grid.expandedCount}
end

-- Runs the three searches in their own profiler scopes, so each panel shows its own time.
function AStar:search()
    local options = self.options
    local searches = {
        {heuristic = options.heuristic, diagonal = options.diagonal},
        {heuristic = options.heuristic, diagonal = options.diagonal, weight = options.weight},
        {diagonal = options.diagonal, jumpPoint = true},
    }
    for index, panel in ipairs(self.panels) do
        if searches[index].jumpPoint and not self.grid.uniformCost then
            panel.result = {looked = 0, note = 'It needs cells that all cost 1, so erase the mud'}
        else
            profiler.beginScope(panel.scope)
            panel.result = self:findPath(searches[index])
            profiler.endScope()
        end
        panel.trail = panel.board:points(panel.result.path or {self.start})
        panel.runner:follow(panel.trail)
    end
    self:plant()
end

-- Lays the hedges and the mud of the grid on the three gardens, and counts the cells a runner can stand on.
function AStar:plant()
    self.hedges:clear()
    self.mud:clear()
    for _, panel in ipairs(self.panels) do
        self.hedges:addCells(panel.board, function(column, row) return self.cells[row * kColumns + column] == 'wall' end)
        self.mud:addCells(panel.board, function(column, row) return self.cells[row * kColumns + column] == 'mud' end)
    end
    self.open = 0
    for index = 0, kColumns * kRows - 1 do
        self.open = self.open + (self.cells[index] == 'wall' and 0 or 1)
    end
end

-- Whether a runner stands in mud, which slows it down by its cost.
function AStar:inMud(panel)
    local column, row = panel.board:cellAt(panel.runner.x, panel.runner.y)
    return self.cells[row * kColumns + column] == 'mud'
end

function AStar:update(dt)
    AStar.super.update(self, dt)
    if input.pressed('reset') then
        self:randomize()
    end
    for _, panel in ipairs(self.panels) do
        panel.board:stroke(self.pointer, function(column, row)
            if self.brush == 'start' or self.brush == 'goal' then
                self:paint(column, row, 'floor')
                self[self.brush] = {column, row}
                self.dirty = true
            else
                self:paint(column, row, self.brush)
            end
        end)
    end
    if self.dirty then
        self.dirty = false
        self:search()
    end
    local times = {}
    for _, panel in ipairs(self.panels) do
        panel.runner:update(dt, self:inMud(panel) and 1 / kMudCost or 1)
        panel.milliseconds = self:timing(panel.scope)
        times[#times + 1] = string.format('%s in %s', panel.name, AlgorithmTest.milliseconds(panel.result.path and panel.milliseconds or 0))
    end
    self:status('The searches took ' .. table.concat(times, ', ', 1, #times - 1) .. ' and ' .. times[#times] .. '.')
end

-- Draws the bar that fills with the share of the open cells that a search looked at, over its numbers.
function AStar:drawNumbers(panel)
    local board, result = panel.board, panel.result
    local top = board.top + board.height + 34
    local share = math.min(1, result.looked / self.open)
    graphics2d.drawShape({board.left, top, board.width, 18}, {radius = 9, color = '#FF2C3147'})
    if share > 0 then
        graphics2d.drawShape({board.left, top, math.max(18, board.width * share), 18}, {radius = 9, color = '#FF6FB7FF'})
    end
    local looked = result.note or string.format('Looked at %d of %d cells', result.looked, self.open)
    local walked = result.path and string.format('%d steps at a cost of %.1f', #result.path - 1, result.cost) or (result.note and '' or 'No path between the flags')
    graphics2d.drawText(nil, looked, panel.x, top + 28, {size = 27, color = '#FFBFE0FF', anchor = {0.5, 0}})
    graphics2d.drawText(nil, walked, panel.x, top + 62, {size = 25, color = '#FFE8EAF2', anchor = {0.5, 0}})
end

function AStar:draw(area)
    for _, panel in ipairs(self.panels) do
        local board = panel.board
        self.lawn:paint(board.left, board.top, board.width, board.height, 0)
        Art.frame(board:bounds(), 40)
        Art.trail(panel.trail, 6, 4)

        local sx, sy = board:center(self.start[1], self.start[2])
        local gx, gy = board:center(self.goal[1], self.goal[2])
        self.art:start(sx, sy + kCell * 0.4, 46, 20)
        self.art:goal(gx + 6, gy + kCell * 0.4, 50, 28)
        panel.runner:draw(24)
        graphics2d.drawText(nil, panel.name, panel.x, board.top - 26, {size = 34, anchor = {0.5, 1}})
        self:drawNumbers(panel)
    end
    self.mud:draw(1, {lineWidth = 3, line = '#FF4A2412'})
    self.hedges:draw(10, {height = 7, side = '#FF2C6B33', lineWidth = 3, line = Art.outline, shadow = 6})
end

return AStar
