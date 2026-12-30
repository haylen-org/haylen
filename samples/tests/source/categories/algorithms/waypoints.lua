-- A waypoint graph: A* between two points, Dijkstra costs from the start to every point, heavy points that paths avoid, doors that close and one-way roads.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local navigation2d = require('haylen.navigation2d')
local ui = require('haylen.ui')

local AlgorithmTest = require('categories.algorithms.algorithm-test')
local Art = require('categories.algorithms.art')
local Cover = require('categories.algorithms.cover')
local Props = require('categories.algorithms.props')
local Runner = require('categories.algorithms.runner')

local Waypoints = haylen.class('Waypoints', AlgorithmTest)

Waypoints.code = [[
local graph = navigation2d.newGraph()
graph:addPoint(3, {180, 180}, 4)  -- Mud at 180, 180, which weighs 4.
graph:connect(2, 3, {bidirectional = false})  -- The road from 2 to 3 is one way.
graph:setEnabled(2, false)  -- A closed gate blocks every path through it.
local route, cost = graph:findPath(1, 3)
local costs = graph:distances(1)  -- The cost of reaching every point from point 1.]]

local kColumns, kRows = 8, 5
local kSpacing = {188, 158}
local kHeavy = 4
local kPickDistance = 50
-- New roads start with a closed door and two heavy points, given as their column and row, so both show from the start.
local kDoors = {{3, 2}}
local kHeavyPoints = {{5, 1}, {1, 3}}
-- The houses and the trees stand between the roads, this far from every one of them.
local kHouses = {'cabin', 'tavern', 'cottage', 'field', 'fountain', 'well'}
local kGreens = {'tree', 'pine', 'flowers', 'tree', 'mushrooms', 'pine', 'stump'}
local kHeights = {cabin = 104, tavern = 104, cottage = 92, field = 96, fountain = 92, well = 74, tree = 92, pine = 92, flowers = 44, mushrooms = 38, stump = 40}
local kHouseRoom, kGreenRoom = 62, 36
local kRunnerHeight, kRunnerSpeed = 74, 230

function Waypoints:enter()
    self:frame{
        hint = 'Tap or click a point with the selected brush. A closed gate blocks every path, a muddy crossing costs four times its distance, and arrows mark one-way roads. R or the X button builds new roads.',
        code = Waypoints.code,
        controls = {
            ui.radioGroup{id = 'brush', items = {{id = 'start', text = 'Move the start'}, {id = 'goal', text = 'Move the goal'}, {id = 'door', text = 'Close or open a gate'}, {id = 'weight', text = 'Make a crossing muddy'}}, selected = 'goal', onChange = function(event) self.brush = event.selected end},
            ui.checkbox{id = 'costs', text = 'Show the costs', checked = true, onChange = function(event) self.showCosts = event.checked end},
            ui.label{text = 'The numbers are the costs of the way from the start to each crossing, which Dijkstra finds for all of them at once.', color = 'textMuted', font = 'caption'},
            ui.button{id = 'reset', text = 'New roads', onClick = function() self:build() end},
        },
        focus = 'brush',
    }
    self.brush, self.showCosts = 'goal', true
    self.random = m.random(47)
    self.art, self.props = Art(), Props()
    self.lawn, self.mud = Cover('lawn'), Cover('soil')
    self.runner = Runner(self.art, kRunnerHeight, kRunnerSpeed)
    self:build()
end

function Waypoints:build()
    self.graph = navigation2d.newGraph()
    self.roads = {}
    local function id(column, row)
        return row * kColumns + column + 1
    end
    for row = 0, kRows - 1 do
        for column = 0, kColumns - 1 do
            local x = (column - (kColumns - 1) / 2) * kSpacing[1] + self.random:range(-40, 40)
            local y = (row - (kRows - 1) / 2) * kSpacing[2] + self.random:range(-34, 34)
            self.graph:addPoint(id(column, row), {x, y})
        end
    end
    local function road(from, to, oneWay)
        self.graph:connect(from, to, {bidirectional = not oneWay})
        self.roads[#self.roads + 1] = {from = from, to = to, oneWay = oneWay}
    end
    for row = 0, kRows - 1 do
        for column = 0, kColumns - 1 do
            if column < kColumns - 1 and self.random:chance(0.85) then
                road(id(column, row), id(column + 1, row), self.random:chance(0.12))
            end
            if row < kRows - 1 and self.random:chance(0.75) then
                road(id(column, row), id(column, row + 1), self.random:chance(0.12))
            end
            if column < kColumns - 1 and row < kRows - 1 and self.random:chance(0.25) then
                road(id(column, row), id(column + 1, row + 1))
            end
        end
    end
    for _, door in ipairs(kDoors) do
        self.graph:setEnabled(id(door[1], door[2]), false)
    end
    for _, heavy in ipairs(kHeavyPoints) do
        self.graph:setWeight(id(heavy[1], heavy[2]), kHeavy)
    end
    self.start, self.goal = 1, kColumns * kRows
    self.gates = {}
    self:settle()
    self:search()
end

-- Returns how far a place lies from the nearest road or crossing.
function Waypoints:room(x, y)
    local place, room = m.vec2(x, y), math.huge
    for _, road in ipairs(self.roads) do
        local from, to = self.graph:position(road.from), self.graph:position(road.to)
        local along = to - from
        local share = m.clamp((place - from):dot(along) / along:dot(along), 0, 1)
        room = math.min(room, place:distance(from + along * share))
    end
    for _, point in ipairs(self.graph:points()) do
        room = math.min(room, place:distance(self.graph:position(point)))
    end
    return room
end

-- Builds the houses where the roads leave room for them and plants the trees and the flowers in what is left, each kept clear of the ones before it.
function Waypoints:settle()
    self.scenery = {}
    for _, group in ipairs({{names = kHouses, room = kHouseRoom, apart = 190, count = 12}, {names = kGreens, room = kGreenRoom, apart = 86, count = 44}}) do
        local placed = 0
        for try = 0, 700 do
            local x, y = self.random:range(-760, 760), self.random:range(-350, 420)
            local name = group.names[placed % #group.names + 1]
            local free = placed < group.count and self:room(x, y - 10) > group.room and self:room(x, y - kHeights[name] * 0.7) > group.room * 0.8
            for _, prop in ipairs(free and self.scenery or {}) do
                free = free and m.vec2(x, y):distance({prop.x, prop.y}) > math.min(group.apart, prop.apart + 20)
            end
            if free then
                self.scenery[#self.scenery + 1] = {name = name, x = x, y = y, apart = group.apart}
                placed = placed + 1
            end
        end
    end
    table.sort(self.scenery, function(a, b) return a.y < b.y end)
end

function Waypoints:search()
    self.route, self.cost = self.graph:findPath(self.start, self.goal)
    self.distances = self.graph:distances(self.start)
    self.trail = {}
    for _, point in ipairs(self.route or {self.start}) do
        local position = self.graph:position(point)
        self.trail[#self.trail + 1] = position.x
        self.trail[#self.trail + 1] = position.y
    end
    self.runner:follow(self.trail)

    -- The mud is a puddle with a wavy edge around every heavy crossing.
    self.mud:clear()
    for _, point in ipairs(self.graph:points()) do
        if self.graph:weight(point) > 1 then
            self.mud:addOutlines({Waypoints.puddle(self.graph:position(point), 46, 34)})
        end
    end
end

function Waypoints.puddle(center, width, height)
    local outline = {}
    for index = 0, 47 do
        local angle = index / 48 * m.tau
        local reach = 1 + 0.1 * math.sin(angle * 5) + 0.06 * math.sin(angle * 3 + 1)
        outline[#outline + 1] = center + m.vec2(math.cos(angle) * width, math.sin(angle) * height) * reach
    end
    return outline
end

function Waypoints:apply(point)
    if self.brush == 'door' then
        self.graph:setEnabled(point, not self.graph:enabled(point))
        self.gates[point] = true
    elseif self.brush == 'weight' then
        self.graph:setWeight(point, self.graph:weight(point) > 1 and 1 or kHeavy)
    else
        self[self.brush] = point
    end
    self:search()
end

function Waypoints:update(dt)
    Waypoints.super.update(self, dt)
    if input.pressed('reset') then
        self:build()
    end
    local pointer = self.pointer
    if pointer.pressed then
        local point = self.graph:closestPoint({pointer.worldX, pointer.worldY}, {includeDisabled = true})
        if point and self.graph:position(point):distance({pointer.worldX, pointer.worldY}) < kPickDistance then
            self:apply(point)
        end
    end
    self.runner:update(dt)
    local reachable = 0
    for _ in pairs(self.distances) do
        reachable = reachable + 1
    end
    self:status(string.format('Of the %d crossings, %d are reachable from the start, %s.', self.graph.size, reachable, self.route and string.format('and the way over %d crossings costs %.0f', #self.route, self.cost) or 'and the way to the goal is blocked'))
end

-- Draws every road as a band of earth, in passes, so the crossings join without lines.
function Waypoints:drawRoads()
    for index, look in ipairs({{42, '#FF8A5A2B'}, {34, '#FFE3B878'}}) do
        for _, road in ipairs(self.roads) do
            local a, b = self.graph:position(road.from), self.graph:position(road.to)
            graphics2d.drawStroke({a.x, a.y, b.x, b.y}, {width = look[1], color = look[2], cap = 'round', layer = index})
        end
    end
    for _, road in ipairs(self.roads) do
        if road.oneWay then
            local a, b = self.graph:position(road.from), self.graph:position(road.to)
            local middle, direction = (a + b) / 2, (b - a):normalized()
            local side = direction:perpendicular() * 15
            local tail, tip = middle - direction * 26, middle + direction * 24
            graphics2d.drawStroke({tail.x, tail.y, middle.x, middle.y}, {width = 9, color = '#FF6B3F1D', layer = 6})
            graphics2d.drawPolygon({tip, middle - direction * 4 + side, middle - direction * 4 - side}, '#FF6B3F1D', {layer = 6})
        end
    end
end

-- Draws the gate of a crossing that a person closed, or its two open wings.
function Waypoints:drawGate(position, closed)
    Art.shadow(position.x, position.y + 24, 116, 11)
    if closed then
        self.props:draw('gate-closed', position.x, position.y + 30, 92, 12)
    else
        self.props:draw('gate-left', position.x - 40, position.y + 30, 92, 12)
        self.props:draw('gate-right', position.x + 40, position.y + 30, 92, 12)
    end
end

function Waypoints:draw(area)
    local graph = self.graph
    self.lawn:spread(0)
    self:drawRoads()
    self.mud:draw(3, {lineWidth = 3, line = '#FF4A2412'})
    Art.trail(self.trail, 8, 8)

    for _, prop in ipairs(self.scenery) do
        local height = kHeights[prop.name]
        Art.shadow(prop.x, prop.y, self.props:width(prop.name, height) * 0.8, 10)
        self.props:draw(prop.name, prop.x, prop.y + 4, height, 10)
    end
    for _, point in ipairs(graph:points()) do
        local position = graph:position(point)
        local closed = not graph:enabled(point)
        if closed or self.gates[point] then
            self:drawGate(position, closed)
        end
        local cost = self.distances[point]
        if self.showCosts and cost and point ~= self.start and point ~= self.goal then
            self.art:label(string.format('%.0f', cost), position.x, position.y, 23, '#FFFFFFFF', 13)
        end
    end
    local start, goal = graph:position(self.start), graph:position(self.goal)
    self.art:start(start.x, start.y + 6, 64, 15)
    self.art:goal(goal.x, goal.y + 6, 72, 19)
    self.runner:draw(17)
end

return Waypoints
