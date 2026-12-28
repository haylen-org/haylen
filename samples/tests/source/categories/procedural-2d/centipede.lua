-- Centipede: a centipede made of painted parts, seen from the side, that crawls around a generated cave, up walls, across the ceiling and around rocks. Its head walks the surface at a fixed height and takes the shorter way around its rock to a point, turning around by lifting its head over its own body. Its body is one chain that follows the head with a bend limit and stays on the rock, and a pair of legs on every joint steps in a wave that runs from the head to the tail as it travels.
local animation2d = require('haylen.animation2d')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local ui = require('haylen.ui')

local AlgorithmTest = require('categories.algorithms.algorithm-test')
local Cave = require('categories.procedural-2d.cave')
local Crawler = require('categories.procedural-2d.crawler')
local Cutout = require('categories.procedural-2d.cutout')
local Leg = require('categories.procedural-2d.leg')

local Centipede = haylen.class('Centipede', AlgorithmTest)

Centipede.code = [[
local body = animation2d.newChain({x = head.x, y = head.y, segments = 26, length = 22, maxBend = 0.45})
body:follow(head.x, head.y)  -- Every point trails the one before it.
if cave:distance(x, y) < height then body:setPoint(index, cave:project(x, y, height)) end  -- Never into the rock.
Leg.wave(legs, crawler.travelled, stride, 0.5, crawler.velocity, land)  -- leg.phase = -joint * 0.09: a wave from head to tail.
cutout:part('centipede-segment', x, y, size, size, body:angle(index), order)  -- A painted bead on every joint.]]

Centipede.height = 35
Centipede.stride = 23
Centipede.swing = 0.5
Centipede.segmentLength = 22
-- The share of a stride between the steps of two joints in a row, which sets how many joints one wave spans.
Centipede.wavePhase = 0.09
Centipede.turnRadius = 56
Centipede.view = {1240, 580}
Centipede.goal = '#FFFFC93C'
-- The widths of the head, a bead of the body and an antenna, and how much narrower the last bead is than the first.
Centipede.head, Centipede.bead, Centipede.antenna = 54, 40, 50
Centipede.taper = 0.3

function Centipede:enter()
    self.cutout = Cutout('procedural-2d/crawlers.json')
    self.seed = 11
    self.speed = 150
    self.segments = 26
    self.showPoints = false
    self:build()
    self:frame{
        view = Centipede.view,
        code = Centipede.code,
        hint = 'Click or tap a point and the centipede crawls the shorter way around its rock to the nearest spot, turning around over its own body when it must. Without a point it wanders. R or the X button makes a new cave.',
        controls = {
            ui.formField{label = 'Speed', ui.slider{id = 'speed', min = 40, max = 360, step = 10, value = self.speed, showValue = true, decimals = 0, onChange = function(event) self.speed = event.value end}},
            ui.formField{label = 'Segments of the body', ui.slider{id = 'segments', min = 8, max = 44, step = 1, value = self.segments, showValue = true, decimals = 0, onChange = function(event)
                self.segments = math.tointeger(event.value)
                self:buildBody()
            end}},
            ui.checkbox{id = 'points', text = 'Show the points of the chain', checked = false, onChange = function(event) self.showPoints = event.checked end},
            ui.button{id = 'wander', text = 'Let it wander', onClick = function() self:setTarget(nil) end},
            ui.button{id = 'cave', text = 'New cave', variant = 'primary', onClick = function() self:newCave() end},
        },
    }
end

function Centipede:newCave()
    self.seed = self.seed + 1
    self:build()
end

function Centipede:build()
    -- A foothold lies ahead of the rest point along the joint the leg grows from, put on the rock.
    self.land = function(leg, lead)
        return self.cave:project(leg.restX + leg.leadX * lead, leg.restY + leg.leadY * lead, 0)
    end
    self.cave = Cave(self.seed, 1200, 540)
    self.crawler = Crawler(self.cave, -200, 400, Centipede.height, self.speed, self.seed)
    self.heading = self.crawler.dir
    self.target, self.turn = nil, nil
    self.turns = 0
    self:buildBody()
end

function Centipede:setTarget(x, y)
    self.target = x and {x, y} or nil
    self.crawler:setTarget(x, y)
end

-- Lays the body out on the rock behind the head with a pair of legs on every joint, longer toward the tail.
function Centipede:buildBody()
    local crawler = self.crawler
    local tx, ty = crawler:tangent()
    self.body = animation2d.newChain({x = crawler.x, y = crawler.y, segments = self.segments, length = Centipede.segmentLength, angle = math.atan(-ty, -tx), maxBend = 0.45})
    for index = 2, self.body.count do
        self.body:setPoint(index, self.cave:walk(crawler.x, crawler.y, -(index - 1) * Centipede.segmentLength * crawler.dir, Centipede.height))
    end
    self.legs = {}
    local last = self.body.count - 1
    for index = 2, last do
        local scale = 1.3 * (1 + (index / last) * 0.3)
        for _, side in ipairs({'near', 'far'}) do
            local leg = Leg({x = crawler.x, y = crawler.y, lengths = {8 * scale, 11 * scale}, phase = -index * Centipede.wavePhase + (side == 'near' and 0 or 0.5), lift = 10})
            leg.joint, leg.side, leg.scale = index, side, scale
            self.legs[#self.legs + 1] = leg
        end
    end
    self:placeBody(0)
    for _, leg in ipairs(self.legs) do
        leg:place(leg.restX, leg.restY)
    end
end

-- Returns where the head is: on the crawler, or on the arc that lifts it over its body while it turns around.
function Centipede:headPoint()
    local crawler, turn = self.crawler, self.turn
    if not turn then
        return crawler.x, crawler.y
    end
    local angle = math.min(1, turn.time / turn.duration) * math.pi
    local radius = Centipede.turnRadius
    local centerX, centerY = turn.x - turn.tx * radius, turn.y - turn.ty * radius
    return centerX + turn.tx * radius * math.cos(angle) + turn.nx * radius * 0.55 * math.sin(angle), centerY + turn.ty * radius * math.cos(angle) + turn.ny * radius * 0.55 * math.sin(angle)
end

-- Pulls the body after the head and keeps it out of the rock and close to it, then sets the hip, the rest point, the lead and the pole of every leg from the joint it grows from. A joint lifted off the rock lets its legs dangle.
function Centipede:placeBody(dt)
    local cave, body, height = self.cave, self.body, Centipede.height
    body:follow(self:headPoint())
    local settle = self.turn and 0 or m.dampFactor(8, dt)
    for index = 2, body.count do
        local x, y = body:point(index)
        local distance = cave:distance(x, y)
        if distance < height then
            body:setPoint(index, cave:project(x, y, height))
        elseif settle > 0 then
            local groundX, groundY = cave:project(x, y, height)
            body:setPoint(index, x + (groundX - x) * settle, y + (groundY - y) * settle)
        end
    end
    for _, leg in ipairs(self.legs) do
        local x, y = body:point(leg.joint)
        local aheadX, aheadY = body:point(leg.joint - 1)
        local tx, ty = aheadX - x, aheadY - y
        local length = math.max(1e-4, math.sqrt(tx * tx + ty * ty))
        tx, ty = tx / length, ty / length
        local nx, ny = cave:normal(x, y)
        local reach = leg.side == 'near' and 6 or -4
        leg.hipX, leg.hipY = x - nx * 14, y - ny * 14
        leg.restX, leg.restY = cave:project(x - nx * height + tx * reach, y - ny * height + ty * reach, 0)
        leg.leadX, leg.leadY = tx, ty
        -- The knee leans forward, so each leg bends the way the centipede goes.
        leg.poleX, leg.poleY = leg.hipX + tx * 30 - nx * 10, leg.hipY + ty * 30 - ny * 10
        leg.nx, leg.ny = nx, ny
        leg.airborne = cave:distance(x, y) > height * 1.8
        if leg.airborne then
            leg:place(leg.hipX - nx * 18 - tx * 6, leg.hipY - ny * 18 - ty * 6)
        end
    end
end

-- Starts lifting the head over the body once the crawler has stopped to turn around, and lands it on the rock behind when the arc ends.
function Centipede:updateTurn(dt)
    local crawler = self.crawler
    if not self.turn and crawler.dir ~= self.heading then
        local nx, ny = crawler.nx, crawler.ny
        self.turn = {x = crawler.x, y = crawler.y, nx = nx, ny = ny, tx = -ny * self.heading, ty = nx * self.heading, time = 0, duration = m.clamp(math.pi * Centipede.turnRadius / math.max(self.speed, 1), 0.6, 1.4)}
        self.heading = crawler.dir
        self.turns = self.turns + 1
    end
    local turn = self.turn
    if not turn then
        return false
    end
    turn.time = turn.time + dt
    if turn.time >= turn.duration then
        crawler:land(self:headPoint())
        self.turn = nil
        return false
    end
    return true
end

function Centipede:update(dt)
    Centipede.super.update(self, dt)
    if not self.stage then
        return
    end
    if input.pressed('reset') then
        self:newCave()
    end
    if self.pointer.pressed then
        self:setTarget(self.pointer.worldX, self.pointer.worldY)
    end

    local crawler = self.crawler
    crawler.speed = self.speed
    if not self:updateTurn(dt) then
        crawler:update(dt)
        self:updateTurn(0)
    end
    self:placeBody(dt)
    Leg.wave(self.legs, crawler.travelled, Centipede.stride, Centipede.swing, crawler.velocity, self.land)
    local stepping = 0
    for _, leg in ipairs(self.legs) do
        leg:update(dt, leg.hipX, leg.hipY, leg.nx, leg.ny, leg.poleX, leg.poleY)
        stepping = stepping + (leg:stepping() and 1 or 0)
    end

    local state = 'wandering'
    if self.turn then
        state = 'turning around'
    elseif self.target then
        state = crawler.arrived and (crawler.unreachable and 'as near as it gets, since the point is on another rock' or 'at the point') or 'crawling to the point'
    end
    local turns = self.turns == 1 and 'once' or self.turns .. ' times'
    self:status(string.format('In cave %d, the centipede of %d segments is %s. It has %d of its %d legs in a step and turned around %s.', self.seed, self.segments, state, stepping, #self.legs, turns))
end

-- Returns the direction in which the body points at a joint, and whether its back, the side away from the rock, lies on the other side of it than the part is painted.
function Centipede:pose(index)
    local body = self.body
    local ahead = math.max(index, 2)
    local aheadX, aheadY = body:point(ahead - 1)
    local x, y = body:point(ahead)
    local tx, ty = aheadX - x, aheadY - y
    local nx, ny = self.cave:normal(x, y)
    return math.atan(ty, tx), ty * nx - tx * ny < 0
end

-- A leg draws its foot and shin under its thigh, the near ones before the beads and the far ones shaded behind them and the stone.
function Centipede:drawLeg(leg)
    local near = leg.side == 'near'
    local options = {color = not near and Cutout.shade or nil, layer = near and 6 or 2, mirrored = self.heading < 0}
    local kneeX, kneeY = leg.chain:point(2)
    self.cutout:bone('centipede-shin', kneeX, kneeY, leg.footX, leg.footY, 11 * leg.scale, options)
    self.cutout:bone('centipede-thigh', leg.hipX, leg.hipY, kneeX, kneeY, 9.5 * leg.scale, options)
end

-- The two antennae grow from the top of the head and sway, each to its own beat, the far one shaded behind the head.
function Centipede:drawAntennae()
    local cutout, time = self.cutout, haylen.elapsed()
    local x, y = self.body:point(1)
    local angle, mirrored = self:pose(1)
    local side = mirrored and 1 or -1
    for index = 1, 2 do
        local near = index == 1
        local lean = angle + side * (0.75 + (near and 0.25 or -0.1) + math.sin(time * 4 + index * 2) * 0.16)
        local rootX, rootY = x + math.cos(angle + side * 1.1) * 17, y + math.sin(angle + side * 1.1) * 17
        cutout:part('centipede-antenna', rootX, rootY, Centipede.antenna, cutout:height('centipede-antenna', Centipede.antenna), lean, {pivotX = 0.05, flipVertical = mirrored, color = not near and Cutout.shade or nil, layer = near and 7 or 4})
    end
end

function Centipede:draw(area)
    self.cave:draw()
    if self.target then
        local goalX, goalY = self.cave:project(self.target[1], self.target[2], 0)
        graphics2d.drawRing(goalX, goalY, 12, 3, Centipede.goal, {layer = 8})
    end
    for _, leg in ipairs(self.legs) do
        self:drawLeg(leg)
    end
    self:drawAntennae()

    -- The beads draw from the tail to the head, so each one overlaps the one behind it.
    local body, cutout = self.body, self.cutout
    for index = body.count, 1, -1 do
        local x, y = body:point(index)
        local angle, mirrored = self:pose(index)
        local name = index == 1 and 'centipede-head' or index == body.count and 'centipede-tail' or 'centipede-segment'
        local width = index == 1 and Centipede.head or Centipede.bead * (1 - index / body.count * Centipede.taper)
        local options = {flipVertical = mirrored, layer = index == 1 and 7 or 5}
        if index == body.count then
            -- The bead of the tail fills the right part of its picture, whose prongs trail to the left.
            width, options.pivotX = width * 1.3, 0.62
        end
        cutout:part(name, x, y, width, cutout:height(name, width), angle, options)
        if self.showPoints then
            graphics2d.drawRing(x, y, 4, 1.5, '#FF8FB0FF', {layer = 30})
        end
    end
end

return Centipede
