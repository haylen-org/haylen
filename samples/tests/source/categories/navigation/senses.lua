-- Guards with the sight and hearing of 2D physics: each one sees the thief in its cone past the walls, hears it run, searches where it lost the thief and goes back to its watch once it forgets.
local ai = require('haylen.ai')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local physics2d = require('haylen.physics2d')
local profiler = require('haylen.debug')
local scene = require('haylen.scene')

local AlgorithmTest = require('categories.algorithms.algorithm-test')

local Senses = haylen.class('Senses', AlgorithmTest)

Senses.code = [[
local memory = ai.newPerception({forgetAfter = 4})
local sight = physics2d.newSight(guard, {perception = memory, angle = math.rad(80), range = 320, mask = kThief})
local hearing = physics2d.newHearing(guard, {perception = memory, range = 420, occlusion = 0.6})
memory:on('perceived', function(record) chase(record.position) end, {owner = scene})
memory:on('lost', function(record) search(record.position) end, {owner = scene})
world:reportNoise(thief.position, {range = 260, source = thief})]]

local kWalls = 1
local kThief = 2
local kRunSpeed = 360
local kWalkSpeed = 140
local kWallBoxes = {{-200, -200, 30, 300}, {150, 40, 320, 30}, {-520, 160, 260, 30}, {420, -260, 30, 220}}
local kGuards = {{-600, -300, 0.4}, {600, 300, math.pi + 0.4}, {0, 330, -math.pi / 2}}
local kColors = {watch = '#FF7BC74D', alert = '#FFE8453C', search = '#FFFFC93C'}

function Senses:enter()
    self:frame{
        hint = 'Lead the thief with the pointer. It walks when the pointer is near and runs, making noise, when the pointer is far. A guard turns red when it sees or hears the thief, searches in yellow where it lost the thief and goes back to its watch in green once it forgets.',
        code = Senses.code,
    }
    self.world = physics2d.world(scene.world(self), {gravity = {0, 0}})
    for _, box in ipairs(kWallBoxes) do
        self.world:addBody({type = 'static', shape = physics2d.newBox({box[3], box[4]}), category = kWalls, position = {box[1] + box[3] / 2, box[2] + box[4] / 2}})
    end
    self.thief = self.world:addBody({type = 'kinematic', shape = physics2d.newCircle(16), category = kThief, position = {0, 0}})
    local guardShape = physics2d.newCircle(20)
    self.time = 0
    self.guards = {}
    for index, place in ipairs(kGuards) do
        local body = self.world:addBody({type = 'kinematic', shape = guardShape, category = kWalls, position = {place[1], place[2]}, rotation = place[3]})
        local guard = {body = body, watch = place[3], state = 'watch', phase = index}
        guard.memory = ai.newPerception({forgetAfter = 4})
        guard.sight = physics2d.newSight(body, {perception = guard.memory, angle = math.rad(80), range = 320, mask = kThief, occluders = kWalls})
        guard.hearing = physics2d.newHearing(body, {perception = guard.memory, range = 420, occlusion = 0.6, occluders = kWalls})
        guard.memory:on('perceived', function(record)
            guard.state, guard.target = 'alert', record.position
        end, {owner = self})
        guard.memory:on('lost', function(record)
            guard.state, guard.target = 'search', record.position
        end, {owner = self})
        guard.memory:on('forgotten', function()
            guard.state, guard.target = 'watch', nil
        end, {owner = self})
        self.guards[index] = guard
    end
end

-- A guard on watch sweeps its view around its post, and an alert or searching guard faces where it last perceived the thief.
function Senses:turn(guard, dt)
    local body = guard.body
    local facing = guard.watch + math.sin(self.time * 0.8 + guard.phase) * 0.9
    if guard.target then
        local record = guard.memory:strongest()
        local target = record and record.position or guard.target
        facing = math.atan(target.y - body.y, target.x - body.x)
    end
    body:setTransform(body.position, facing)
end

function Senses:update(dt)
    Senses.super.update(self, dt)
    self.time = self.time + dt
    local thief = self.thief
    local goalX, goalY = self:aim(thief.x, thief.y)
    local dx, dy = goalX - thief.x, goalY - thief.y
    local distance = math.sqrt(dx * dx + dy * dy)
    local running = distance > 220
    local step = math.min(distance, (running and kRunSpeed or kWalkSpeed) * dt)
    if distance > 0.5 then
        thief:setTransform({thief.x + dx / distance * step, thief.y + dy / distance * step}, 0)
    end
    if running then
        self.world:reportNoise(thief.position, {range = 260, source = thief})
    end

    for _, guard in ipairs(self.guards) do
        self:turn(guard, dt)
    end
    profiler.beginScope('senses')
    self.world:step(dt)
    profiler.endScope()

    local alert, searching = 0, 0
    for _, guard in ipairs(self.guards) do
        alert = alert + (guard.state == 'alert' and 1 or 0)
        searching = searching + (guard.state == 'search' and 1 or 0)
    end
    self:status(string.format('The thief %s. %d guards alert, %d searching, stepped with their senses in %s.', running and 'runs and makes noise' or 'walks quietly', alert, searching, AlgorithmTest.milliseconds(self:timing('senses'))))
end

-- The floor, the walls, the cones of the guards from the drawing of their sights, the last place each guard perceived the thief and the thief.
function Senses:draw(area)
    graphics2d.drawShape({-790, -450, 1580, 900}, {radius = 18, color = '#FF2E3A52', layer = -2})
    for _, box in ipairs(kWallBoxes) do
        graphics2d.drawShape(box, {radius = 6, color = '#FF7C86A3', borderWidth = 4, borderColor = '#FF1E1B33', layer = 1})
    end
    for _, guard in ipairs(self.guards) do
        guard.sight:debugDraw({layer = 2})
        if guard.target then
            graphics2d.drawRing(guard.target.x, guard.target.y, 18, 3, kColors[guard.state], {layer = 3})
        end
        graphics2d.drawCircle(guard.body.x, guard.body.y, 23, '#FF1E1B33', {layer = 4})
        graphics2d.drawCircle(guard.body.x, guard.body.y, 20, kColors[guard.state], {layer = 4})
    end
    graphics2d.drawCircle(self.thief.x, self.thief.y, 19, '#FF1E1B33', {layer = 4})
    graphics2d.drawCircle(self.thief.x, self.thief.y, 16, '#FF2F86F6', {layer = 4})
end

return Senses
