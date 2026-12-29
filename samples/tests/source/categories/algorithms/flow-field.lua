-- A flow field that carries hundreds of boats around islands to one lighthouse: a single field computed on a worker thread holds the current of every cell of the sea, and each boat reads only the current of its own cell.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local navigation2d = require('haylen.navigation2d')
local ui = require('haylen.ui')

local AlgorithmTest = require('categories.algorithms.algorithm-test')
local Art = require('categories.algorithms.art')
local Board = require('categories.algorithms.board')
local Cover = require('categories.algorithms.cover')
local picture = require('categories.algorithms.picture')
local Props = require('categories.algorithms.props')

local FlowField = haylen.class('FlowField', AlgorithmTest)

FlowField.code = [[
async.spawn(function()
    field = grid:flowFieldAsync({{32, 17}}):await()  -- Computed on a worker thread.
end)
local current = field:direction({boat.x // 24, boat.y // 24})  -- Each boat reads only its cell.
boat.x, boat.y = boat.x + current.x * 110 * dt, boat.y + current.y * 110 * dt]]

local kColumns, kRows, kCell = 64, 34, 24
-- The arrow of the effects atlas points up, so it turns a quarter turn more than the angle of its step.
FlowField.arrowTurn = math.pi / 2
local kBoats, kBoatSize = 320, 54
local kSpeed = 110
-- A boat turns toward the current of its cell by this share of the difference in a second, and reaches the lighthouse within this distance.
local kTurn, kReach = 5, 34
-- Trees grow on this share of the cells whose whole neighborhood is land.
local kTrees = {'tree', 'pine', 'tree', 'flowers', 'rock'}
local kTreeChance, kTreeHeights = 0.16, {tree = 74, pine = 78, flowers = 34, rock = 36}

function FlowField:enter()
    self:frame{
        hint = 'Move the pointer, or tap, to put the lighthouse on that cell of the sea. Every goal computes one field on a worker thread, whose currents carry all the boats there, while they keep sailing on the old one. A boat that arrives sets out again from somewhere else. R or the X button raises new islands.',
        code = FlowField.code,
        controls = {
            ui.checkbox{id = 'arrows', text = 'Show the currents', checked = true, onChange = function(event) self.showArrows = event.checked end},
            ui.checkbox{id = 'distance', text = 'Show the distances', onChange = function(event) self.showDistance = event.checked end},
            ui.button{id = 'scatter', text = 'Scatter the boats', onClick = function() self:scatter() end},
            ui.button{id = 'walls', text = 'New islands', onClick = function() self:build() end},
        },
        focus = 'arrows',
    }
    self.showArrows = true
    self.random = m.random(53)
    self.board = Board(kColumns, kRows, kCell)
    self.props = Props()
    self.sea, self.beach, self.grass = Cover('water'), Cover('sand'), Cover('lawn')
    self.boat = assets.texture('interface/images/boat-top.png', {filter = 'linear', mipmaps = true})
    self.effects = assets.load('particles-2d/library/textures/effects.json', 'spriteAtlas2d', {filter = 'linear'})
    self.arrows = graphics2d.newSpriteBatch(self.effects.texture)
    self:build()
end

function FlowField:build()
    self.grid = navigation2d.newGrid(kColumns, kRows)
    local noise = m.noise2d(self.random:integer(1, 999))
    self.blocked = {}
    for row = 0, kRows - 1 do
        for column = 0, kColumns - 1 do
            local land = noise:fractal(column / 13, row / 13, {octaves = 2}) > 0.24
            self.blocked[row * kColumns + column] = land
            self.grid:setWalkable({column, row}, not land)
        end
    end
    self:raise()
    self.arrows:clear()
    self.field, self.goal, self.wanted = nil, nil, {kColumns // 2, kRows // 2}
    self:scatter()
end

-- Whether a cell is land, as everything outside the board is sea.
function FlowField:isLand(column, row)
    return self.board:contains(column, row) and self.blocked[row * kColumns + column]
end

-- Gives the islands their beaches and their grass, whose edge lies inside the beach, and plants trees where land lies all around.
function FlowField:raise()
    self.beach:clear()
    self.grass:clear()
    local shore = Cover.outline(self.board, function(column, row) return self:isLand(column, row) end)
    self.beach:addOutlines(shore)
    self.grass:addOutlines(m.polygon.offset(shore, -kCell * 0.42))
    self.trees = {}
    for row = 1, kRows - 2 do
        for column = 1, kColumns - 2 do
            local inland = true
            for _, step in ipairs({{0, 0}, {-1, 0}, {1, 0}, {0, -1}, {0, 1}}) do
                inland = inland and self:isLand(column + step[1], row + step[2])
            end
            if inland and self.random:chance(kTreeChance) then
                local x, y = self.board:center(column, row)
                self.trees[#self.trees + 1] = {x = x, y = y, name = kTrees[self.random:integer(1, #kTrees)]}
            end
        end
    end
end

-- Puts a boat on a random cell of the sea.
function FlowField:launch(boat)
    local column, row
    repeat
        column, row = self.random:integer(0, kColumns - 1), self.random:integer(0, kRows - 1)
    until not self:isLand(column, row)
    boat.x, boat.y = self.board:center(column, row)
    boat.vx, boat.vy = 0, 0
    boat.age = 0
end

function FlowField:scatter()
    self.boats, self.sprites, self.arrived = {}, {}, 0
    for index = 1, kBoats do
        self.boats[index] = {}
        self:launch(self.boats[index])
        self.sprites[index] = {width = kBoatSize, height = kBoatSize, color = '#FFFFFFFF'}
    end
end

-- Starts a field for the wanted goal unless one is running, and swaps it in once the worker finishes.
function FlowField:request()
    if self.pending or self.wanted == nil or (self.goal and self.goal[1] == self.wanted[1] and self.goal[2] == self.wanted[2]) then
        return
    end
    local grid, goal, started = self.grid, self.wanted, haylen.elapsed()
    self.pending = true
    haylen.spawn(function()
        local field = grid:flowFieldAsync({goal}):await()
        self.pending = false
        if field == nil or grid ~= self.grid then
            return
        end
        self.field, self.goal = field, goal
        self.latency = (haylen.elapsed() - started) * 1000
        self:pointArrows()
    end, {owner = self})
end

function FlowField:update(dt)
    FlowField.super.update(self, dt)
    if input.pressed('reset') then
        self:build()
    end
    local column, row = self.board:cellAt(self.pointer.worldX, self.pointer.worldY)
    if column and not self.blocked[row * kColumns + column] then
        self.wanted = {column, row}
    end
    self:request()
    self:move(dt)
    self:status(string.format('%d boats read one field of %d cells, %d have arrived, and the last field %s.', #self.boats, kColumns * kRows, self.arrived, self.goal and string.format('toward the cell %d, %d took %s', self.goal[1], self.goal[2], self.latency and string.format('%.0f ms', self.latency) or 'a moment') or 'is still on its way'))
end

-- Every boat reads the current of its cell, turns toward it and slides along the shores it touches. One that reaches the lighthouse sets out again from another cell.
function FlowField:move(dt)
    local field = self.field
    if field == nil then
        return
    end
    local board = self.board
    local turn = math.min(1, kTurn * dt)
    local goalX, goalY = board:center(self.goal[1], self.goal[2])
    for _, boat in ipairs(self.boats) do
        local column, row = board:cellAt(boat.x, boat.y)
        local current = field:direction({column, row})
        boat.vx, boat.vy = m.lerp(boat.vx, current.x * kSpeed, turn), m.lerp(boat.vy, current.y * kSpeed, turn)
        local x, y = boat.x + boat.vx * dt, boat.y + boat.vy * dt
        if self:isOpen(x, boat.y) then
            boat.x = x
        end
        if self:isOpen(boat.x, y) then
            boat.y = y
        end

        boat.age = boat.age + dt
        if math.abs(boat.x - goalX) < kReach and math.abs(boat.y - goalY) < kReach then
            self.arrived = self.arrived + 1
            self:launch(boat)
        end
    end
end

-- Whether a point lies on the sea of the board.
function FlowField:isOpen(x, y)
    local column, row = self.board:cellAt(x, y)
    return column ~= nil and not self:isLand(column, row)
end

-- The arrows of a field are one sprite per open cell, turned to the step of the cell, in a batch made once for every new field.
function FlowField:pointArrows()
    local field, board, source = self.field, self.board, self.effects:source('arrow')
    self.arrows:clear()
    for row = 0, kRows - 1 do
        for column = 0, kColumns - 1 do
            local direction = field:direction({column, row})
            if not direction:isZero() then
                local x, y = board:center(column, row)
                self.arrows:add({x = x, y = y, width = kCell * 0.7, height = kCell * 0.7, rotation = math.atan(direction.y, direction.x) + FlowField.arrowTurn, source = source, color = '#B8EAFBFF'})
            end
        end
    end
end

-- Paints every cell of the sea by how far the lighthouse lies along the currents.
function FlowField:drawDistances()
    local field, board = self.field, self.board
    for row = 0, kRows - 1 do
        for column = 0, kColumns - 1 do
            local distance = field:distance({column, row})
            if distance < math.huge then
                graphics2d.drawRect(board:cellRect(column, row), picture.heat(distance / 60), {layer = 1})
            end
        end
    end
end

-- The bows of the boats point up in their image, so each one turns a quarter turn more than its course, and it fades in where it sets out.
function FlowField:drawBoats()
    for index, boat in ipairs(self.boats) do
        local sprite = self.sprites[index]
        sprite.x, sprite.y = boat.x, boat.y
        sprite.rotation = math.atan(boat.vy, boat.vx) + math.pi / 2
        if boat.age < 0.5 then
            sprite.color = m.color(1, 1, 1, boat.age * 2)
            boat.clear = false
        elseif not boat.clear then
            sprite.color = m.color(1, 1, 1, 1)
            boat.clear = true
        end
    end
    graphics2d.drawBatch(self.boat, self.sprites, {layer = 9})
end

function FlowField:draw(area)
    local board = self.board
    local field = self.field
    self.sea:paint(board.left, board.top, board.width, board.height, 0)
    if field and self.showDistance then
        self:drawDistances()
    end
    if field and self.showArrows then
        self.arrows:draw({layer = 2})
    end
    self.beach:draw(3, {lineWidth = 7, line = '#70D8F6FF'})
    self.grass:draw(6, {lineWidth = 2, line = '#FF4F9A3A'})
    self:drawBoats()
    for _, tree in ipairs(self.trees) do
        self.props:draw(tree.name, tree.x, tree.y + 8, kTreeHeights[tree.name], 10)
    end
    if self.goal then
        local x, y = board:center(self.goal[1], self.goal[2])
        self.props:draw('lighthouse', x, y + 16, 132, 12)
    end
    Art.frame({board.left, board.top, board.width, board.height}, 14)
end

return FlowField
