-- A bird and a fish in a navigation volume seen from the side: the bird flies over the ridge and around the floating rock and never dives into the pond, and the fish swims only in the water, with the cells of the volume on request.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')
local profiler = require('haylen.debug')
local ui = require('haylen.ui')

local AlgorithmTest = require('categories.algorithms.algorithm-test')

local Flight = haylen.class('Flight', AlgorithmTest)

Flight.code = [[
local world = navigation3d.newGeometry()
world:addBox(m.obb({6, 15, 0}, nil, {2, 15, 3}))
world:addVolume(pond, 0, 10, {area = 'water'})
local space = navigation3d.buildVolume(world, {cellSize = 0.5, agentRadius = 0.5, bounds = bounds})
local bird = space:newFilter({excluded = {'water'}})
local path = space:findPath(from, to, {filter = bird})]]

-- The world in meters, which the side view draws at 20 pixels a meter with the ground at the middle of the bottom edge.
local kScale = 20
local kGround = 400
local kBoxes = {
    {center = {0, -0.5, 0}, half = {40, 0.5, 3}},
    {center = {-35, 7, 0}, half = {1, 7, 3}},
    {center = {-7, 7, 0}, half = {1, 7, 3}},
    {center = {6, 15, 0}, half = {2, 15, 3}},
    {center = {21, 20, 0}, half = {5, 2, 3}},
}
local kPond = {-34, -8, 10}
local kBounds = {{-38, 0, -1.5}, {38, 36, 1.5}}

local function toScreen(point)
    return point.x * kScale, kGround - point.y * kScale
end

local function toWorld(x, y)
    return m.vec3(x / kScale, (kGround - y) / kScale, 0)
end

function Flight:enter()
    self:frame{
        hint = 'Point where the bird and the fish go. The bird keeps out of the pond and the fish keeps in it, so the fish swims only to goals in or near the water.',
        code = Flight.code,
        controls = {
            ui.checkbox{id = 'cells', text = 'Show the cells', checked = false, onChange = function(event) self.showCells = event.checked end},
            ui.checkbox{id = 'smooth', text = 'Smooth paths', checked = true, onChange = function(event)
                self.smooth = event.checked
                self:plan(self.goal)
            end},
        },
        focus = 'cells',
    }
    self.showCells = false
    self.smooth = true
    local geometry = navigation3d.newGeometry()
    for _, box in ipairs(kBoxes) do
        geometry:addBox(m.obb(box.center, nil, box.half))
    end
    geometry:addVolume({m.vec3(kPond[1], 0, -3), m.vec3(kPond[1], 0, 3), m.vec3(kPond[2], 0, 3), m.vec3(kPond[2], 0, -3)}, 0, kPond[3], {area = 'water'})
    profiler.beginScope('bake')
    self.space = navigation3d.buildVolume(geometry, {cellSize = 0.5, agentRadius = 0.5, bounds = m.box(kBounds[1], kBounds[2])})
    profiler.endScope()
    self.birdFilter = self.space:newFilter({excluded = {'water'}})
    self.fishFilter = self.space:newFilter({excluded = {'open'}})
    self.bird = {position = m.vec3(-26, 24, 0), path = nil, corner = 1, speed = 9, color = '#FFFFC93C'}
    self.fish = {position = m.vec3(-24, 4, 0), path = nil, corner = 1, speed = 5, color = '#FFFF8A5C'}
    self.cells = self.space:cells()
    self:plan(m.vec3(30, 6, 0))
end

-- Both agents search the volume for the goal, each with the filter of its element.
function Flight:plan(goal)
    self.goal = goal
    profiler.beginScope('paths')
    for _, agent in ipairs({self.bird, self.fish}) do
        local filter = agent == self.bird and self.birdFilter or self.fishFilter
        agent.path = self.space:findPath(agent.position, goal, {filter = filter, smooth = self.smooth, searchExtents = {3, 3, 3}})
        agent.corner = 1
    end
    profiler.endScope()
end

function Flight:move(agent, dt)
    local path = agent.path
    if path == nil or agent.corner > #path.points then
        return
    end
    local target = path.points[agent.corner]
    local offset = target - agent.position
    local distance = offset:length()
    local step = agent.speed * dt
    if distance <= step then
        agent.position = target
        agent.corner = agent.corner + 1
        return
    end
    agent.position = agent.position + offset / distance * step
end

function Flight:update(dt)
    Flight.super.update(self, dt)
    if self.pointer.pressed then
        self:plan(toWorld(self.pointer.worldX, self.pointer.worldY))
    end
    self:move(self.bird, dt)
    self:move(self.fish, dt)

    local bird, fish = self.bird.path, self.fish.path
    local birdText = bird and string.format('The bird flies %.1f m over %d corners', bird.length, #bird.points) or 'The goal is out of reach of the bird'
    local fishText = fish and string.format('the fish swims %.1f m%s', fish.length, fish.partial and ' and stops at the water closest to the goal' or '') or 'the fish finds no water near the goal'
    self:status(string.format('%s, %s. %d cells, baked in %s, paths in %s.', birdText, fishText, self.space.cellCount, AlgorithmTest.milliseconds(self:timing('bake')), AlgorithmTest.milliseconds(self:timing('paths'))))
end

-- The sky, the rock and the pond, the cells of the volume as faint squares, then the paths and the agents.
function Flight:draw(area)
    graphics2d.drawShape({-790, -450, 1580, 900}, {radius = 18, color = '#FF9ED8F0', layer = -2})
    local pondLeft, pondTop = toScreen(m.vec3(kPond[1], kPond[3], 0))
    local pondRight, pondBottom = toScreen(m.vec3(kPond[2], 0, 0))
    graphics2d.drawShape({pondLeft, pondTop, pondRight - pondLeft, pondBottom - pondTop}, {color = '#C02FB3C4', layer = 1})
    for _, box in ipairs(kBoxes) do
        local left, top = toScreen(m.vec3(box.center[1] - box.half[1], box.center[2] + box.half[2], 0))
        graphics2d.drawShape({left, top, box.half[1] * 2 * kScale, box.half[2] * 2 * kScale}, {radius = 6, color = '#FF7C86A3', borderWidth = 4, borderColor = '#FF1E1B33', layer = 2})
    end

    if self.showCells then
        local cells = self.cells
        for index = 0, #cells // 7 - 1 do
            local base = index * 7
            local left, top = cells[base + 1] * kScale, kGround - cells[base + 5] * kScale
            local right, bottom = cells[base + 4] * kScale, kGround - cells[base + 2] * kScale
            graphics2d.drawRectOutline({left, top, right - left, bottom - top}, 1, cells[base + 7] == 2 and '#802F86F6' or '#60FFFFFF', {layer = 3})
        end
    end

    for _, agent in ipairs({self.bird, self.fish}) do
        if agent.path then
            local points = {}
            local x, y = toScreen(agent.position)
            points[1], points[2] = x, y
            for corner = agent.corner, #agent.path.points do
                x, y = toScreen(agent.path.points[corner])
                points[#points + 1], points[#points + 2] = x, y
            end
            if #points >= 4 then
                graphics2d.drawStroke(points, {width = 4, color = agent.color, join = 'round', cap = 'round', dashes = {14, 8}, layer = 4})
            end
        end
        local x, y = toScreen(agent.position)
        graphics2d.drawCircle(x, y, 13, '#FF1E1B33', {layer = 5})
        graphics2d.drawCircle(x, y, 10, agent.color, {layer = 5})
    end
    local goalX, goalY = toScreen(self.goal)
    graphics2d.drawRing(goalX, goalY, 14, 4, '#FF1E1B33', {layer = 5})
end

return Flight
