-- Dungeons under the ground from binary space partitioning or random placement, made on a worker thread: rooms of stone joined by corridors of earth, each with something in it, a runner who crosses from the first room to the treasure and the links between the rooms.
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
local Props = require('categories.algorithms.props')
local Campfire = require('categories.particles-2d.campfire')
local Runner = require('categories.algorithms.runner')

local Dungeon = haylen.class('Dungeon', AlgorithmTest)

Dungeon.code = [[
local options = {method = '%s', width = 64, height = 34, minimumRoomSize = 5, maximumRoomSize = %d, minimumLeafSize = %d, maximumRooms = 18, seed = %d}
local dungeon = procedural2d.dungeonAsync(options):await()
local wall = dungeon.grid:get(10, 20) == 1  -- Floors are 0 and walls are 1.
local room = dungeon.rooms[1]  -- A table of x, y, width and height.
local link = dungeon.connections[1]  -- The positions of two rooms that a corridor joins.]]

local kColumns, kRows, kCell = 64, 34, 23.5
local kRunnerHeight, kRunnerSpeed = 74, 260
-- What stands in the rooms between the first one, with its fire, and the last one, with its treasure, and how tall each draws.
local kThings = {'barrel', 'crate', 'stump', 'mushrooms', 'well', 'crate', 'campfire', 'barrel', 'shrine'}
local kHeights = {barrel = 62, crate = 58, stump = 50, mushrooms = 52, well = 82, campfire = 50, shrine = 96, chest = 84}

function Dungeon:enter()
    self.options = {method = 'bsp', size = 8, seed = 1}
    self:frame{
        hint = 'Pick a method and room sizes. The lines join the rooms the corridors connect, so every room reaches every other one, and the runner crosses from the fire of the first room to the treasure of the last. R or the X button takes a new seed.',
        code = self:describe(),
        controls = {
            ui.formField{label = 'Rooms', ui.radioGroup{id = 'method', items = {{id = 'bsp', text = 'Binary space partitioning'}, {id = 'placement', text = 'Random placement'}}, selected = 'bsp', onChange = function(event) self:change('method', event.value) end}},
            ui.formField{label = 'Largest room side', ui.slider{id = 'size', value = 8, min = 6, max = 14, step = 1, showValue = true, decimals = 0, onChange = function(event) self:change('size', event.value) end}},
            ui.checkbox{id = 'links', text = 'Show the connections', checked = true, onChange = function(event) self.showLinks = event.checked end},
            ui.button{id = 'seed', text = 'New seed', onClick = function() self:change('seed', self.options.seed + 1) end},
        },
        focus = 'method',
    }
    self.showLinks = true
    self.board = Board(kColumns, kRows, kCell)
    self.art, self.props = Art(), Props()
    self.fires = {}
    self.rock, self.corridors, self.rooms = Cover('cave'), Cover('soil'), Cover('stone')
    self.runner = Runner(self.art, kRunnerHeight, kRunnerSpeed)
    self:generate()
end

function Dungeon:change(name, value)
    self.options[name] = value
    self:setCode(self:describe())
    self:generate()
end

-- The code of the card with the options that the person picked.
function Dungeon:describe()
    local options = self.options
    return string.format(Dungeon.code, options.method, math.tointeger(options.size), math.tointeger(options.size) + 2, options.seed)
end

function Dungeon:generate()
    local options = self.options
    self.request = (self.request or 0) + 1
    local request, started = self.request, haylen.elapsed()
    local description = {method = options.method, width = kColumns, height = kRows, minimumRoomSize = 5, maximumRoomSize = math.tointeger(options.size), minimumLeafSize = math.tointeger(options.size) + 2, maximumRooms = 18, seed = options.seed}
    haylen.spawn(function()
        local dungeon, failure = procedural2d.dungeonAsync(description):await()
        if request ~= self.request then
            return
        end
        self.failure = failure
        if dungeon then
            self.latency = (haylen.elapsed() - started) * 1000
            self.dungeon = dungeon
            self:paint(dungeon)
        end
    end, {owner = self})
end

function Dungeon:update(dt)
    Dungeon.super.update(self, dt)
    for _, fire in ipairs(self.fires) do
        fire:update(dt)
    end
    if input.pressed('reset') then
        self:change('seed', self.options.seed + 1)
    end
    local dungeon = self.dungeon
    if dungeon then
        self.runner:update(dt)
    end
    self:status(self.failure or string.format('%d rooms are joined by %d corridors, made in %.0f ms.', dungeon and #dungeon.rooms or 0, dungeon and #dungeon.connections or 0, self.latency or 0))
end

-- Digs the floors of the corridors and lays the stone of the rooms over them, then sends the runner from the first room to the last through the open cells.
function Dungeon:paint(dungeon)
    local grid = dungeon.grid
    self.corridors:clear()
    self.corridors:addCells(self.board, function(column, row) return grid:get(column, row) == 0 end)
    self.rooms:clear()
    self.furniture, self.fires = {}, {}
    for index, room in ipairs(dungeon.rooms) do
        local x, y = self.board.left + room.x * kCell, self.board.top + room.y * kCell
        self.rooms:addOutlines(Cover.rounded({x, y, room.width * kCell, room.height * kCell}, kCell * 0.3))
        local name = index == 1 and 'campfire' or index == #dungeon.rooms and 'chest' or kThings[index % #kThings + 1]
        self.furniture[index] = {name = name, x = x + room.width * kCell / 2, y = y + room.height * kCell / 2 + kHeights[name] * 0.4}
        if name == 'campfire' then
            local thing, fire = self.furniture[index], Campfire('embers', self.props:width(name, kHeights[name]))
            fire:kindle(thing.x, thing.y + kHeights[name] * (1 - self.props.kinds[name].foot), index)
            thing.fire, self.fires[#self.fires + 1] = fire, fire
        end
    end

    local ground = navigation2d.newGrid(kColumns, kRows)
    for row = 0, kRows - 1 do
        for column = 0, kColumns - 1 do
            ground:setWalkable({column, row}, grid:get(column, row) == 0)
        end
    end
    local path = ground:findPath(Dungeon.door(dungeon.rooms[1]), Dungeon.door(dungeon.rooms[#dungeon.rooms]), {diagonal = false})
    self.trail = self.board:points(path)
    self.runner:follow(self.trail)
end

-- Returns the cell of a room below its middle, clear of what stands in it.
function Dungeon.door(room)
    return {room.x + room.width // 2, room.y + room.height - 1}
end

function Dungeon:roomCenter(room)
    return self.board:center(room.x + room.width / 2 - 0.5, room.y + room.height / 2 - 0.5)
end

function Dungeon:draw(area)
    local board, dungeon = self.board, self.dungeon
    if dungeon == nil then
        return
    end
    self.rock:paint(board.left, board.top, board.width, board.height, 0, '#FF8A86A8')
    Art.frame(board:bounds(), 40)
    self.corridors:draw(1, {lineWidth = 7, line = '#FF1A1530', color = '#FFD8C4B8'})
    self.rooms:draw(5, {lineWidth = 9, line = '#FF1A1530', color = '#FFE8E4F4'})
    Art.trail(self.trail, 6, 9)
    if self.showLinks then
        for _, link in ipairs(dungeon.connections) do
            local x1, y1 = self:roomCenter(dungeon.rooms[link[1]])
            local x2, y2 = self:roomCenter(dungeon.rooms[link[2]])
            graphics2d.drawStroke({x1, y1, x2, y2}, {width = 9, color = '#A00A2A36', cap = 'round', layer = 10})
            graphics2d.drawStroke({x1, y1, x2, y2}, {width = 5, color = '#FF5FE6F5', cap = 'round', dashes = {14, 11}, layer = 11})
        end
    end

    -- The number of each room sits on a pill in its corner, clear of what stands in the middle.
    for index, room in ipairs(dungeon.rooms) do
        local thing = self.furniture[index]
        Art.shadow(thing.x, thing.y - 4, self.props:width(thing.name, kHeights[thing.name]) * 0.9, 12)
        self.props:draw(thing.name, thing.x, thing.y, kHeights[thing.name], 13)
        if thing.fire then
            thing.fire:drawFire(13)
        end
        self.art:label(tostring(index), board.left + room.x * kCell + 24, board.top + room.y * kCell + 22, 22, '#FFFFFFFF', 16)
    end
    self.runner:draw(14)
end

return Dungeon
