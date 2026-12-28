-- Perfect mazes of hedges from three algorithms, made on a worker thread and solved with A* on a navigation grid of the same tiles, whose one way a runner takes to the flag.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local navigation2d = require('haylen.navigation2d')
local procedural2d = require('haylen.procedural2d')
local ui = require('haylen.ui')

local AlgorithmTest = require('categories.algorithms.algorithm-test')
local Art = require('categories.algorithms.art')
local Board = require('categories.algorithms.board')
local Cover = require('categories.algorithms.cover')
local Runner = require('categories.algorithms.runner')

local Mazes = haylen.class('Mazes', AlgorithmTest)

Mazes.code = [[
local maze = procedural2d.mazeAsync({width = 31, height = 17, algorithm = '%s', seed = 1}):await()
local tiles = maze:toGrid()  -- Cell x, y sits on tile 2x + 1, 2y + 1.
local deadEnd = maze:openings(3, 4) == procedural2d.north  -- It opens to the north alone.
local path = grid:findPath({1, 1}, {61, 33}, {diagonal = false})  -- A grid walkable where the tiles are 0.]]

local kWidth, kHeight = 31, 17
local kColumns, kRows, kCell = kWidth * 2 + 1, kHeight * 2 + 1, 23
local kRunnerHeight, kRunnerSpeed = 58, 520

function Mazes:enter()
    self:frame{
        hint = 'The backtracker makes long winding corridors, while Prim and Kruskal make many short dead ends. Exactly one path joins the pin and the flag, and the runner takes it. R or the X button takes a new seed.',
        code = string.format(Mazes.code, 'backtracker'),
        controls = {
            ui.radioGroup{id = 'algorithm', items = {{id = 'backtracker', text = 'Recursive backtracker'}, {id = 'prim', text = 'Prim'}, {id = 'kruskal', text = 'Kruskal'}}, selected = 'backtracker', onChange = function(event)
                self.algorithm = event.value
                self:setCode(string.format(Mazes.code, event.value))
                self:generate()
            end},
            ui.checkbox{id = 'solve', text = 'Show the solution', checked = true, onChange = function(event) self.solve = event.checked end},
            ui.button{id = 'seed', text = 'New seed', onClick = function()
                self.seed = self.seed + 1
                self:generate()
            end},
        },
        focus = 'algorithm',
    }
    self.algorithm, self.solve, self.seed = 'backtracker', true, 1
    self.board = Board(kColumns, kRows, kCell)
    self.art = Art()
    self.ground, self.hedges = Cover('soil'), Cover('hedge')
    self.runner = Runner(self.art, kRunnerHeight, kRunnerSpeed)
    self:generate()
end

function Mazes:generate()
    self.request = (self.request or 0) + 1
    local request, started = self.request, haylen.elapsed()
    local options = {width = kWidth, height = kHeight, algorithm = self.algorithm, seed = self.seed}
    haylen.spawn(function()
        local maze = procedural2d.mazeAsync(options):await()
        if maze == nil or request ~= self.request then
            return
        end
        self.latency = (haylen.elapsed() - started) * 1000
        self:show(maze)
    end, {owner = self})
end

-- Grows the hedges of the tiles of the maze and solves it with A* on a navigation grid of the same tiles.
function Mazes:show(maze)
    local tiles = maze:toGrid()
    local grid = navigation2d.newGrid(kColumns, kRows)
    for row = 0, kRows - 1 do
        for column = 0, kColumns - 1 do
            grid:setWalkable({column, row}, tiles:get(column, row) == 0)
        end
    end
    self.path = grid:findPath({1, 1}, {kColumns - 2, kRows - 2}, {diagonal = false})
    self.trail = self.board:points(self.path)
    self.runner:follow(self.trail)
    self.hedges:clear()
    self.hedges:addCells(self.board, function(column, row) return tiles:get(column, row) == 1 end)
    self.deadEnds = 0
    for y = 0, kHeight - 1 do
        for x = 0, kWidth - 1 do
            local openings = maze:openings(x, y)
            if openings == procedural2d.north or openings == procedural2d.east or openings == procedural2d.south or openings == procedural2d.west then
                self.deadEnds = self.deadEnds + 1
            end
        end
    end
    self.passages = maze.passageCount
end

function Mazes:update(dt)
    Mazes.super.update(self, dt)
    if input.pressed('reset') then
        self.seed = self.seed + 1
        self:generate()
    end
    if self.path then
        self.runner:update(dt)
    end
    self:status(string.format('The maze of %d by %d cells has %d passages and %d dead ends, and its solution of %d tiles was ready in %.0f ms.', kWidth, kHeight, self.passages or 0, self.deadEnds or 0, self.path and #self.path or 0, self.latency or 0))
end

function Mazes:draw(area)
    if self.path == nil then
        return
    end
    local board = self.board
    self.ground:paint(board.left, board.top, board.width, board.height, 0, '#FFF4E4DC')
    self.hedges:draw(1, {height = 6, side = '#FF2C6B33', lineWidth = 2, line = Art.outline, shadow = 4})
    Art.frame(board:bounds(), 30)
    if self.solve then
        Art.trail(self.trail, 6, 4)
    end
    local sx, sy = board:center(1, 1)
    local gx, gy = board:center(kColumns - 2, kRows - 2)
    self.art:start(sx, sy + kCell * 0.4, 56, 10)
    self.art:goal(gx - 4, gy + kCell * 0.4, 62, 26)
    self.runner:draw(20)
end

return Mazes
