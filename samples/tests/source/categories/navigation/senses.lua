-- Guards with the sight and hearing of 2D physics in a museum at night: each one sees the thief in the light of its lantern past the walls and the exhibits, hears it run, searches where it lost the thief and goes back to its watch once it forgets.
local ai = require('haylen.ai')
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')
local physics2d = require('haylen.physics2d')
local profiler = require('haylen.debug')
local scene = require('haylen.scene')
local spatial2d = require('haylen.spatial2d')

local AlgorithmTest = require('categories.algorithms.algorithm-test')
local Art = require('categories.algorithms.art')
local Cover = require('categories.algorithms.cover')
local Props = require('categories.algorithms.props')

local Senses = haylen.class('Senses', AlgorithmTest)

Senses.code = [[
local memory = ai.newPerception({forgetAfter = 4})
local sight = guard:addSight({perception = memory, angle = math.rad(80), range = 320, mask = kThief})
local hearing = guard:addHearing({perception = memory, range = 420, occlusion = 0.6})
memory:on('perceived', function(record) chase(record.position) end, {owner = scene})
memory:on('lost', function(record) search(record.position) end, {owner = scene})
world:reportNoise(thief.position, {range = 260, source = thief})]]

local kWalls = 1
local kThief = 2
local kRunSpeed = 360
local kWalkSpeed = 140
local kWallBoxes = {{-200, -200, 30, 300}, {150, 40, 320, 30}, {-520, 160, 260, 30}, {420, -260, 30, 220}}
local kGuards = {{-600, -300, 0.4}, {600, 300, math.pi + 0.4}, {0, 330, -math.pi / 2}}
-- The exhibits stand on pedestals this wide, which block the sight as the walls do, each with its place and its cell of 128 pixels in the icons.
local kPedestal = 64
local kExhibits = {{-500, -120, 0, 0}, {290, -190, 256, 0}, {250, 250, 0, 256}, {650, -150, 384, 0}, {-600, 320, 256, 128}}
local kMuseum = {-776, -412, 1552, 824}
local kSight = {angle = math.rad(80), range = 320}
-- The guards and the thief stand this tall, and the thief keeps this far from the walls.
local kHeight, kThiefRadius = 104, 18
local kThiefColors = {red = '#FF8A5AD8', green = '#FFD8C0F8', blue = '#FF4B3A8A', yellow = '#FF3A2A4A'}
-- The light of a lantern on the floor, the color of the label and the word for each state of a guard.
local kStates = {
    watch = {light = '#FFFFF0C0', color = '#FFE8EAF2', text = 'On watch'},
    alert = {light = '#FFFF9A88', color = '#FFFF8A84', text = 'Alert'},
    search = {light = '#FFFFD060', color = '#FFFFC93C', text = 'Searching'},
}
-- The round of the thief until a pointer leads it: the places it passes, and whether it runs to each one.
local kRound = {{60, -250}, {560, -330}, {560, -8, true}, {40, 0}, {-60, 230}, {-400, 262, true}, {-660, 120}, {-330, 20}, {-330, -300, true}}

function Senses:enter()
    self:frame{
        hint = 'Lead the thief through the museum with the pointer. It walks when the pointer is near and runs, making noise, when the pointer is far. The light of a guard turns red when he sees or hears the thief and yellow while he searches where he lost the thief, and he goes back to his watch once he forgets.',
        code = Senses.code,
    }
    self:build()
    self.world = physics2d.world(scene.world(self), {gravity = {0, 0}})
    for _, box in ipairs(self.blocks) do
        self.world:addBody({type = 'static', shape = physics2d.newBox({box[3], box[4]}), category = kWalls, position = {box[1] + box[3] / 2, box[2] + box[4] / 2}})
    end
    self.thief = self.world:addBody({type = 'kinematic', shape = physics2d.newCircle(16), category = kThief, position = {kRound[#kRound][1], kRound[#kRound][2]}})
    self.leg, self.led = 1, false
    self.noise = 0
    local guardShape = physics2d.newCircle(20)
    self.time = 0
    self.guards = {}
    for index, place in ipairs(kGuards) do
        local body = self.world:addBody({type = 'kinematic', shape = guardShape, category = kWalls, position = {place[1], place[2]}, rotation = place[3]})
        local guard = {body = body, watch = place[3], state = 'watch', phase = index}
        guard.memory = ai.newPerception({forgetAfter = 4})
        guard.sight = body:addSight({perception = guard.memory, angle = kSight.angle, range = kSight.range, mask = kThief, occluders = kWalls})
        guard.hearing = body:addHearing({perception = guard.memory, range = 420, occlusion = 0.6, occluders = kWalls})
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

-- Lays the floor, the walls and the pedestals of the museum. The list `blocks` holds the rectangles of all that blocks the way and the sight, and `sides` their sides, which cut the light of the lanterns.
function Senses:build()
    self.art, self.props = Art(), Props()
    self.icons = assets.texture('events/icons.png', {filter = 'linear', mipmaps = true})
    self.floor, self.walls, self.lights = Cover('stone'), Cover('rock'), Cover('stone')
    self.blocks, self.sides = {}, {}
    for _, box in ipairs(kWallBoxes) do
        self.blocks[#self.blocks + 1] = box
    end
    for _, exhibit in ipairs(kExhibits) do
        self.blocks[#self.blocks + 1] = {exhibit[1] - kPedestal / 2, exhibit[2] - kPedestal / 2, kPedestal, kPedestal}
    end
    for _, box in ipairs(self.blocks) do
        local corners = Senses.corners(box)
        self.walls:addOutlines(Cover.rounded(box, 6))
        for index = 1, 4 do
            self.sides[#self.sides + 1] = {corners[index], corners[index % 4 + 1]}
        end
    end
end

function Senses.corners(box)
    local x, y, width, height = box[1], box[2], box[3], box[4]
    return {{x, y}, {x + width, y}, {x + width, y + height}, {x, y + height}}
end

-- Returns the outlines of the floor that a guard sees: the sector of its sight, cut by the walls and the pedestals.
function Senses:sector(guard)
    local body = guard.body
    local facing = guard.facing or guard.watch
    local sector = {{body.x, body.y}}
    for step = 0, 20 do
        local angle = facing + kSight.angle * (step / 20 - 0.5)
        sector[#sector + 1] = {body.x + math.cos(angle) * kSight.range, body.y + math.sin(angle) * kSight.range}
    end
    return m.polygon.intersect(sector, spatial2d.visibilityPolygon({body.x, body.y}, self.sides, kMuseum))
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
    guard.facing = facing
    body:setTransform(body.position, facing)
end

function Senses:update(dt)
    Senses.super.update(self, dt)
    self.time = self.time + dt
    local running = self:moveThief(dt)
    self.noise = running and (self.noise + dt * 1.6) % 1 or 0
    if running then
        self.world:reportNoise(self.thief.position, {range = 260, source = self.thief})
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

-- Moves the thief toward the pointer, or on its round until a pointer comes, and returns whether it runs. The thief slides along what it touches.
function Senses:moveThief(dt)
    local thief, stop = self.thief, kRound[self.leg]
    local goalX, goalY = self:aim(nil, nil)
    self.led = self.led or goalX ~= nil
    if not self.led then
        goalX, goalY = stop[1], stop[2]
    end
    local offset = m.vec2((goalX or thief.x) - thief.x, (goalY or thief.y) - thief.y)
    local distance = offset:length()
    local running = distance > 220
    if not self.led then
        running = stop[3] or false
        if distance < 6 then
            self.leg = self.leg % #kRound + 1
        end
    end
    self.walks = distance > 0.5
    if self.walks then
        local step = offset / distance * math.min(distance, (running and kRunSpeed or kWalkSpeed) * dt)
        local x = self:isFree(thief.x + step.x, thief.y) and thief.x + step.x or thief.x
        local y = self:isFree(x, thief.y + step.y) and thief.y + step.y or thief.y
        thief:setTransform({x, y}, 0)
        if math.abs(step.x) > 0.2 then
            self.left = step.x < 0
        end
    end
    return running
end

-- Whether the thief finds room at a point of the museum.
function Senses:isFree(x, y)
    local room = m.rect2d(kMuseum):expanded(-kThiefRadius)
    if not room:contains({x, y}) then
        return false
    end
    for _, box in ipairs(self.blocks) do
        if m.rect2d(box):expanded(kThiefRadius):contains({x, y}) then
            return false
        end
    end
    return true
end

-- The museum lies in the night, and the lantern of every guard lights the floor that he sees, in the color of his state.
function Senses:draw(area)
    self.floor:paint(kMuseum[1], kMuseum[2], kMuseum[3], kMuseum[4], -10, '#FF50527A')
    Art.frame(kMuseum, 3000)
    for index, guard in ipairs(self.guards) do
        self.lights:clear()
        self.lights:addOutlines(self:sector(guard))
        self.lights:draw(-9 + index * 3, {color = kStates[guard.state].light, lineWidth = 2, line = '#80FFF6D0'})
    end
    self.walls:draw(4, {height = 14, side = '#FF55507A', lineWidth = 3, line = Art.outline, shadow = 12, color = '#FFC4C0E0'})
    for _, exhibit in ipairs(kExhibits) do
        local x, y = exhibit[1], exhibit[2]
        graphics2d.drawShape({x - 25, y - 25, 50, 50}, {radius = 8, color = '#FFB8323C', borderWidth = 3, borderColor = '#FFFFC93C', layer = 8})
        graphics2d.draw(self.icons, x, y + 14, {source = {exhibit[3], exhibit[4], 128, 128}, width = 76, height = 76, pivotY = 1, layer = Art.depth(y + 20)})
    end
    self:drawPeople()
end

-- Draws the guards with what they do, the last place where each one perceived the thief, and the thief with the rings of the noise of a run.
function Senses:drawPeople()
    for _, guard in ipairs(self.guards) do
        local x, y, state = guard.body.x, guard.body.y, kStates[guard.state]
        Art.shadow(x, y + 14, 52, Art.depth(y) - 1)
        self.props:draw('guard', x, y + 20, kHeight, Art.depth(y), math.cos(guard.facing or guard.watch) < 0)
        self.art:label(state.text, x, y + 42, 22, state.color, 3010)
        if guard.target then
            graphics2d.drawRing(guard.target.x, guard.target.y, 26, 5, state.color, {layer = 9})
            graphics2d.drawText(nil, '?', guard.target.x, guard.target.y, {size = 34, color = state.color, anchor = {0.5, 0.5}, layer = 9})
        end
    end

    local thief = self.thief
    if self.noise > 0 then
        for ring = 0, 1 do
            local share = (self.noise + ring / 2) % 1
            graphics2d.drawRing(thief.x, thief.y, 30 + share * 230, 4, m.color(1, 1, 1, 0.7 * (1 - share)), {layer = 10})
        end
    end
    local hop = self.walks and math.abs(math.sin(self.time * 11)) * 6 or 0
    Art.shadow(thief.x, thief.y + 14, 46, Art.depth(thief.y) - 1)
    self.art:character(thief.x, thief.y + 18 - hop, kHeight, kThiefColors, Art.depth(thief.y), self.left)
    self.art:label('Thief', thief.x, thief.y + 42, 22, '#FFE0C8FF', 3010)
end

return Senses
