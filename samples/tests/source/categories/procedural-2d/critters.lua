-- Critters: bugs made from a seed and seen from above, each one of six painted bodies, of its own size and pace, with the six legs of an insect under its thorax and two antennae. Every leg is a chain of three segments that grows from under the thorax and keeps its foot planted until the gait moves it, the legs step in two tripods, the front and back legs of one side with the middle leg of the other, and the antennae reach ahead and sway. The bugs wander, keep apart and run from the pointer, and a press scares the ones near it.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local ui = require('haylen.ui')

local AlgorithmTest = require('categories.algorithms.algorithm-test')
local Cutout = require('categories.procedural-2d.cutout')
local Leg = require('categories.procedural-2d.leg')

local Critters = haylen.class('Critters', AlgorithmTest)

Critters.code = [[
local random = m.random(seed)  -- The same seed makes the same bugs.
local bug = {kind = kinds[random:integer(1, #kinds)], size = random:range(1.6, 2.3), heading = random:range(0, m.tau)}
leg.restX, leg.restY = hipX + sideX * 21 * size + forwardX * reach, hipY + sideY * 21 * size + forwardY * reach
Leg.gait(bug.legs, 10 * size, velocityX * 0.08, velocityY * 0.08)  -- Two tripods of legs take turns.
if m.vec2(bug.x, bug.y):distance(m.vec2(pointer.worldX, pointer.worldY)) < 220 then bug.fear = 1 end  -- A bug runs while it is afraid.]]

-- The painted bodies, each with its width at size 1, where the middle of its picture lies along the body, where its legs and its antennae grow and how far its legs spread.
Critters.kinds = {
    {body = 'ladybug', width = 42, along = -3, hips = 6, brow = 13, spread = 1},
    {body = 'ladybug-yellow', width = 42, along = -3, hips = 6, brow = 13, spread = 1},
    {body = 'beetle', width = 52, along = -2, hips = 5, brow = 13, spread = 1},
    {body = 'stag', width = 52, along = -2, hips = 3, brow = 11, spread = 1},
    {body = 'ant', width = 50, along = 0, hips = 6, brow = 18, spread = 0.82},
    {body = 'bee', width = 44, along = -2, hips = 5, brow = 14, spread = 0.9},
}
Critters.legPairs = 3
-- How a leg draws from the hip to the foot: its parts and their thickness at size 1.
Critters.segments = {{part = 'critter-thigh', thickness = 6}, {part = 'critter-shin', thickness = 5}, {part = 'critter-foot', thickness = 4}}
Critters.antenna = 17
Critters.limbs, Critters.feelers, Critters.shell = {layer = 2}, {pivotX = 0.06, layer = 2}, {layer = 3}
-- One copy of the seamless ground covers this many units.
Critters.groundSize = 900
Critters.shadow = '#4D2B2338'

function Critters:enter()
    self.cutout = Cutout('procedural-2d/critters.json')
    self.ground = assets.texture('procedural-2d/garden-ground.png', {filter = 'linear', wrap = 'repeat', mipmaps = true})
    self.seed = 4
    self.count = 14
    self.bounds = {-760, -400, 1520, 800}
    self:build()
    self:frame{
        code = Critters.code,
        hint = 'Bugs run from the pointer, and a click or a tap scares every bug near it. R or the X button makes new bugs.',
        controls = {
            ui.formField{label = 'Bugs', ui.slider{id = 'count', min = 4, max = 40, step = 1, value = self.count, showValue = true, decimals = 0, onChange = function(event)
                self.count = math.tointeger(event.value)
                self:build()
            end}},
            ui.button{id = 'bugs', text = 'New bugs', variant = 'primary', onClick = function()
                self.seed = self.seed + 1
                self:build()
            end},
        },
    }
end

-- Makes the bugs of the seed.
function Critters:build()
    local random = m.random(self.seed)
    self.bugs = {}
    for _ = 1, self.count do
        self.bugs[#self.bugs + 1] = Critters.make(random, self.bounds)
    end
    self.scares = 0
end

-- Makes one bug at a random place of the bounds.
function Critters.make(random, bounds)
    local bug = {x = random:range(bounds[1] + 60, bounds[1] + bounds[3] - 60), y = random:range(bounds[2] + 60, bounds[2] + bounds[4] - 60), heading = random:range(0, math.pi * 2)}
    bug.size = random:range(1.6, 2.3)
    bug.kind = Critters.kinds[random:integer(1, #Critters.kinds)]
    bug.cruise = random:range(30, 60) * bug.size
    bug.speed = bug.cruise
    bug.turn = random:range(0, 100)
    bug.fear = 0
    local size, spread = bug.size, bug.kind.spread
    bug.legs = {}
    -- The three pairs grow close together from under the thorax, the front pair reaching ahead and the back pair behind.
    for pair = 1, Critters.legPairs do
        for side = -1, 1, 2 do
            local leg = Leg({x = bug.x, y = bug.y, lengths = {9 * size * spread, 10 * size * spread, 8 * size * spread}, group = (pair + (side > 0 and 1 or 0)) % 2 + 1, stepTime = 0.09, lift = 3})
            leg.along, leg.side = (bug.kind.hips + (2 - pair) * 6) * size, side
            leg.reach = (2 - pair) * 18 * size
            bug.legs[#bug.legs + 1] = leg
        end
    end
    Critters.placeLegs(bug, 0, true)
    return bug
end

-- Sets the hip, the rest point and the pole of every leg from the body, and the lead of a step from the velocity.
function Critters.placeLegs(bug, dt, settle)
    local size = bug.size
    local spread = 21 * size * bug.kind.spread
    local fx, fy = math.cos(bug.heading), math.sin(bug.heading)
    local sx, sy = -fy, fx
    for _, leg in ipairs(bug.legs) do
        local side = leg.side
        leg.hipX, leg.hipY = bug.x + fx * leg.along + sx * side * 4 * size, bug.y + fy * leg.along + sy * side * 4 * size
        leg.restX, leg.restY = leg.hipX + sx * side * spread + fx * leg.reach * bug.kind.spread, leg.hipY + sy * side * spread + fy * leg.reach * bug.kind.spread
        leg.poleX, leg.poleY = leg.hipX + sx * side * spread * 0.86 + fx * leg.reach * 0.2, leg.hipY + sy * side * spread * 0.86 + fy * leg.reach * 0.2
        leg.liftX, leg.liftY = sx * side, sy * side
        if settle then
            leg:place(leg.restX, leg.restY)
        end
    end
end

-- Steers a bug: it wanders, turns away from its neighbors and the edges, and runs from the pointer while it is afraid.
function Critters:steer(bug, dt, pointer, time)
    local bounds = self.bounds
    local desired = bug.heading + math.sin(time * 0.7 + bug.turn) * 1.6 * dt
    local awayX, awayY = 0, 0
    for _, other in ipairs(self.bugs) do
        local dx, dy = bug.x - other.x, bug.y - other.y
        local distance = dx * dx + dy * dy
        local reach = 46 * (bug.size + other.size)
        if other ~= bug and distance < reach * reach and distance > 0 then
            awayX, awayY = awayX + dx / distance, awayY + dy / distance
        end
    end
    local px, py = bug.x - pointer.worldX, bug.y - pointer.worldY
    if px * px + py * py < 220 * 220 then
        bug.fear = 1
    end
    if bug.fear > 0 then
        awayX, awayY = awayX + px / (px * px + py * py + 1) * 40, awayY + py / (px * px + py * py + 1) * 40
    end
    local margin = 80
    if bug.x < bounds[1] + margin then awayX = awayX + 1 end
    if bug.x > bounds[1] + bounds[3] - margin then awayX = awayX - 1 end
    if bug.y < bounds[2] + margin then awayY = awayY + 1 end
    if bug.y > bounds[2] + bounds[4] - margin then awayY = awayY - 1 end
    if awayX ~= 0 or awayY ~= 0 then
        desired = math.atan(awayY, awayX)
    end
    local turn = m.wrapAngle(desired - bug.heading)
    bug.heading = bug.heading + m.clamp(turn, -6 * dt, 6 * dt)
    bug.fear = math.max(0, bug.fear - dt * 0.6)
    bug.speed = m.lerp(bug.speed, bug.fear > 0 and 280 * bug.size or bug.cruise, m.dampFactor(4, dt))
end

function Critters:update(dt)
    Critters.super.update(self, dt)
    if not self.stage then
        return
    end
    if input.pressed('reset') then
        self.seed = self.seed + 1
        self:build()
    end
    -- The bugs keep to the part of the ground the play area shows.
    local view = self.view
    local zoom = math.min(self.stage.width / view[1], self.stage.height / view[2])
    local halfWidth, halfHeight = self.stage.width / zoom / 2 - 40, self.stage.height / zoom / 2 - 40
    self.bounds = {-halfWidth, -halfHeight, halfWidth * 2, halfHeight * 2}
    local pointer = self.pointer
    local time = haylen.elapsed()
    if pointer.pressed then
        local scared = 0
        for _, bug in ipairs(self.bugs) do
            if (bug.x - pointer.worldX) ^ 2 + (bug.y - pointer.worldY) ^ 2 < 360 * 360 then
                bug.fear, scared = 1.5, scared + 1
            end
        end
        self.scares = self.scares + 1
        self:log('Scared %d bugs.', scared)
    end

    local stepping, legs, running = 0, 0, 0
    for _, bug in ipairs(self.bugs) do
        self:steer(bug, dt, pointer, time)
        local vx, vy = math.cos(bug.heading) * bug.speed, math.sin(bug.heading) * bug.speed
        bug.x, bug.y = bug.x + vx * dt, bug.y + vy * dt
        Critters.placeLegs(bug, dt, false)
        Leg.gait(bug.legs, 9 * bug.size, vx * 0.08, vy * 0.08)
        for _, leg in ipairs(bug.legs) do
            leg:update(dt, leg.hipX, leg.hipY, leg.liftX, leg.liftY, leg.poleX, leg.poleY)
            stepping, legs = stepping + (leg:stepping() and 1 or 0), legs + 1
        end
        running = running + (bug.fear > 0 and 1 or 0)
    end
    self:status(string.format('%d bugs, %d of them running from the pointer, with %d of their %d legs in a step.', #self.bugs, running, stepping, legs))
end

-- A bug draws from the ground up: its soft shadow, its legs and its antennae from under its body, then the body.
function Critters:drawBug(bug, time)
    local cutout, kind, size, angle = self.cutout, bug.kind, bug.size, bug.heading
    local fx, fy = math.cos(angle), math.sin(angle)
    local width = kind.width * size
    local height = cutout:height(kind.body, width)
    local x, y = bug.x + fx * kind.along * size, bug.y + fy * kind.along * size
    graphics2d.drawShape({x - width * 0.5, y - height * 0.5 + 5 * size, width, height}, {kind = 'ellipse', rotation = angle, color = Critters.shadow, softness = 6 * size, layer = 1})

    for _, leg in ipairs(bug.legs) do
        for index = #Critters.segments, 1, -1 do
            local segment = Critters.segments[index]
            local fromX, fromY = leg.chain:point(index)
            local toX, toY = leg.chain:point(index + 1)
            cutout:bone(segment.part, fromX, fromY, toX, toY, segment.thickness * size, Critters.limbs)
        end
    end

    -- The antennae reach ahead and sway, and lie back while the bug runs.
    local length = Critters.antenna * size
    for side = -1, 1, 2 do
        local lean = side * ((bug.fear > 0 and 1.3 or 0.5) + math.sin(time * 6 + bug.turn + side) * 0.18)
        local rootX, rootY = bug.x + (fx * kind.brow - fy * side * 4) * size, bug.y + (fy * kind.brow + fx * side * 4) * size
        cutout:part('critter-antenna', rootX, rootY, length, cutout:height('critter-antenna', length), angle + lean, Critters.feelers)
    end
    cutout:part(kind.body, x, y, width, height, angle, Critters.shell)
end

function Critters:draw(area)
    local bounds, texture = graphics2d.canvasBounds(), self.ground
    local scale = texture.width / Critters.groundSize
    graphics2d.draw(texture, bounds.x, bounds.y, {source = {bounds.x * scale, bounds.y * scale, bounds.width * scale, bounds.height * scale}, width = bounds.width, height = bounds.height, pivotX = 0, pivotY = 0})
    local time = haylen.elapsed()
    for _, bug in ipairs(self.bugs) do
        self:drawBug(bug, time)
    end
end

return Critters
