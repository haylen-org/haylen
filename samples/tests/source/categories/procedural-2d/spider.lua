-- Spider: a spider made of painted parts that climbs a generated cave over its floor, walls, ceiling and floating rocks. A round abdomen bounces behind its head, and its eight legs grow from under the body as chains of three segments, a thigh that rises to a high knee, a shin and a pointed foot that comes down to the rock. The body walks the surface at a fixed height and takes the shorter way around its rock to a point, the feet step in the alternating wave of a spider as it travels, and a point on another rock makes it leap across on a silk thread.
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

local Spider = haylen.class('Spider', AlgorithmTest)

Spider.code = [[
local leg = animation2d.newChain({x = hipX, y = hipY, lengths = {54, 58}})  -- Thigh and shin, down to the ankle over the foot.
leg:reach(ankleX, ankleY, {pole = {hipX + normalX * 100 + tangentX * 60, hipY + normalY * 100 + tangentY * 60}})  -- High knees that lean out.
crawler:setTarget(x, y)  -- Traces the outline of the rock and takes the shorter way around.
Leg.wave(legs, crawler.travelled, stride, 0.45, crawler.velocity, land)  -- Each leg steps at its phase of the stride.
cutout:bone('spider-thigh', hipX, hipY, kneeX, kneeY, 25, near)  -- A painted part between two joints.]]

Spider.height = 40
Spider.stride = 54
Spider.swing = 0.45
Spider.lengths = {54, 58}
Spider.tarsus = 30
Spider.view = {1240, 580}
-- Each leg: where its hip sits along the body and over its middle, where its foot rests along the body, the side it is on and its phase of the gait, so the first and third legs of one side step with the second and fourth of the other.
Spider.legs = {
    {hip = 26, lift = -12, foot = 116, side = 'near', phase = 0}, {hip = 6, lift = -14, foot = 46, side = 'near', phase = 0.5},
    {hip = -22, lift = -12, foot = -58, side = 'near', phase = 0.06}, {hip = -46, lift = -8, foot = -122, side = 'near', phase = 0.56},
    {hip = 34, lift = -4, foot = 132, side = 'far', phase = 0.5}, {hip = 14, lift = -6, foot = 66, side = 'far', phase = 0},
    {hip = -14, lift = -4, foot = -36, side = 'far', phase = 0.56}, {hip = -38, lift = 0, foot = -100, side = 'far', phase = 0.06},
}
Spider.colors = {goal = '#FFFFC93C', silk = '#FFE8EAF2'}
-- How the parts of a leg draw from the hip to the foot: their names, their thickness and where their joints lie in them.
Spider.segments = {{part = 'spider-thigh', thickness = 25, finish = 0.3}, {part = 'spider-shin', thickness = 20, finish = 0.3}, {part = 'spider-foot', thickness = 17, finish = 0.1}}
Spider.abdomen = {along = -50, lift = 24, width = 118}
Spider.head = {along = 28, lift = 14, width = 78}

function Spider:enter()
    self.cutout = Cutout('procedural-2d/crawlers.json')
    self.seed = 3
    self.speed = 200
    self.showGuides = false
    self:build()
    self:frame{
        view = Spider.view,
        code = Spider.code,
        hint = 'Click or tap a point and the spider climbs the shorter way around its rock to the nearest spot, or leaps across on a thread when the point is on another rock. Without a point it wanders. R or the X button makes a new cave.',
        controls = {
            ui.formField{label = 'Speed', ui.slider{id = 'speed', min = 40, max = 420, step = 10, value = self.speed, showValue = true, decimals = 0, onChange = function(event) self.speed = event.value end}},
            ui.checkbox{id = 'guides', text = 'Show the footholds and the knees', checked = false, onChange = function(event) self.showGuides = event.checked end},
            ui.button{id = 'wander', text = 'Let it wander', onClick = function() self:setTarget(nil) end},
            ui.button{id = 'cave', text = 'New cave', variant = 'primary', onClick = function() self:newCave() end},
        },
    }
end

function Spider:newCave()
    self.seed = self.seed + 1
    self:build()
end

function Spider:build()
    -- A foothold lies on the rock under the body, walked along it from the rest point in the way the spider goes.
    self.land = function(leg, lead)
        return self.cave:walk(leg.restX, leg.restY, lead * self.crawler.dir, 0)
    end
    self.cave = Cave(self.seed, 1200, 540)
    self.crawler = Crawler(self.cave, 0, 400, Spider.height, self.speed, self.seed)
    self.facing = 1
    self.legs = {}
    for _, layout in ipairs(Spider.legs) do
        local leg = Leg({x = self.crawler.x, y = self.crawler.y, lengths = Spider.lengths, tarsus = Spider.tarsus, phase = layout.phase, lift = 22})
        leg.layout = layout
        self.legs[#self.legs + 1] = leg
    end
    self:placeLegs(true)
    self.target, self.leap, self.thread = nil, nil, nil
    self.leaps = 0
    self.leapTime = 6
end

function Spider:setTarget(x, y)
    self.target = x and {x, y} or nil
    self.crawler:setTarget(x, y)
end

-- Returns the point at `along` the body ahead of its middle, mirrored by the way it faces, and `lift` away from the rock.
function Spider:at(along, lift)
    local crawler = self.crawler
    local nx, ny = crawler.nx, crawler.ny
    local a = along * self.facing
    return crawler.x - ny * a + nx * lift, crawler.y + nx * a + ny * lift
end

-- Sets the hip, the rest point and the pole of every leg from the body, and puts the feet down at their rest points when `settle` is set.
function Spider:placeLegs(settle)
    local groundX, groundY = self:at(0, -Spider.height)
    for _, leg in ipairs(self.legs) do
        local layout = leg.layout
        leg.hipX, leg.hipY = self:at(layout.hip, layout.lift)
        leg.restX, leg.restY = self.cave:walk(groundX, groundY, layout.foot * self.facing, 0)
        -- The knee rises over the hip and leans the way the leg reaches.
        local outward = layout.foot >= layout.hip and 60 or -60
        leg.poleX, leg.poleY = self:at(layout.hip + outward, layout.lift + 100)
        if settle then
            leg:place(leg.restX, leg.restY)
        end
    end
end

-- Starts a leap to the surface under a point when the straight line there stays clear of the rocks.
function Spider:tryLeap(x, y)
    local cave, crawler = self.cave, self.crawler
    local goalX, goalY = cave:project(x, y, Spider.height)
    local distance = math.sqrt((goalX - crawler.x) ^ 2 + (goalY - crawler.y) ^ 2)
    if distance < 120 or not cave:clear(crawler.x, crawler.y, goalX, goalY, Spider.height * 0.6) then
        return false
    end
    crawler.arrived = false
    self.leap = {fromX = crawler.x, fromY = crawler.y, toX = goalX, toY = goalY, time = 0, duration = m.clamp(distance / 700, 0.3, 1.2), distance = distance}
    local anchorX, anchorY = self:at(-84, -Spider.height)
    self.thread = {x = anchorX, y = anchorY, life = 1}
    self.leaps = self.leaps + 1
    self:log('Leap %d of %.0f units on a thread.', self.leaps, distance)
    return true
end

function Spider:updateLeap(dt)
    local leap, crawler = self.leap, self.crawler
    leap.time = leap.time + dt
    local t = math.min(1, leap.time / leap.duration)
    crawler.x = leap.fromX + (leap.toX - leap.fromX) * t
    crawler.y = leap.fromY + (leap.toY - leap.fromY) * t - math.sin(t * math.pi) * leap.distance * 0.12
    if t >= 1 then
        crawler:land(leap.toX, leap.toY)
        self.leap = nil
        if self.target then
            self.crawler:setTarget(self.target[1], self.target[2])
        end
        return
    end
    -- The legs fold under the body while it flies.
    self:placeLegs(false)
    for _, leg in ipairs(self.legs) do
        leg:place(self:at(leg.layout.hip + (leg.layout.foot - leg.layout.hip) * 0.35, -Spider.height * 0.7))
    end
end

function Spider:update(dt)
    Spider.super.update(self, dt)
    if not self.stage then
        return
    end
    if input.pressed('reset') then
        self:newCave()
    end
    local pointer = self.pointer
    if pointer.pressed and not self.leap then
        self:setTarget(pointer.worldX, pointer.worldY)
    end

    local crawler = self.crawler
    crawler.speed = self.speed
    if self.leap then
        self:updateLeap(dt)
    else
        crawler:update(dt)
        if self.target and crawler.arrived and crawler.unreachable then
            self:tryLeap(self.target[1], self.target[2])
        elseif not self.target then
            self.leapTime = self.leapTime - dt
            if self.leapTime <= 0 then
                self.leapTime = crawler.random:range(5, 9)
                self:tryLeap(crawler.random:range(-self.cave.halfWidth, self.cave.halfWidth), crawler.random:range(-self.cave.halfHeight, self.cave.halfHeight))
            end
        end
    end
    if self.thread then
        self.thread.life = self.thread.life - (self.leap and 0 or dt / 1.5)
        self.thread = self.thread.life > 0 and self.thread or nil
    end

    -- The body turns to face the way it walks while it stands still.
    self.facing = self.facing + (crawler.dir - self.facing) * m.dampFactor(12, dt)
    self:placeLegs(false)
    if not self.leap then
        Leg.wave(self.legs, crawler.travelled, Spider.stride, Spider.swing, crawler.velocity, self.land)
    end
    local stepping = 0
    for _, leg in ipairs(self.legs) do
        leg:update(dt, leg.hipX, leg.hipY, crawler.nx, crawler.ny, leg.poleX, leg.poleY)
        stepping = stepping + (leg:stepping() and 1 or 0)
    end
    local state = 'wandering'
    if self.leap then
        state = 'leaping'
    elseif self.target then
        state = crawler.arrived and (crawler.unreachable and 'at the nearest spot, with no clear leap' or 'at the point') or 'climbing to the point'
    end
    local leaps = self.leaps == 1 and 'once' or self.leaps .. ' times'
    self:status(string.format('In cave %d, the spider is %s. It has %d of its 8 legs in a step and leapt %s.', self.seed, state, stepping, leaps))
end

-- The body draws from the back to the front: the abdomen, which bounces with the steps, then the head over it, each turned with the rock and narrower while the spider turns around.
function Spider:drawBody()
    local crawler = self.crawler
    local bounce = math.sin(crawler.travelled / Spider.stride * math.pi * 4)
    local rotation = math.atan(crawler.nx, -crawler.ny)
    local across = math.max(0.35, math.abs(self.facing))
    local mirrored = self.facing < 0
    for index, body in ipairs({Spider.abdomen, Spider.head}) do
        local name = index == 1 and 'spider-abdomen' or 'spider-head'
        local x, y = self:at(body.along, body.lift + bounce * (index == 1 and 2.5 or 1))
        self.cutout:part(name, x, y, body.width * across, self.cutout:height(name, body.width), rotation, {flipHorizontal = mirrored, layer = index == 1 and 5 or 7})
    end
end

-- A leg draws from the foot up, so each joint hides under the part above it. The legs of the far side are shaded and lie behind the body and the stone, and those of the near side stand before its abdomen and grow from under its head.
function Spider:drawLeg(leg)
    local near = leg.layout.side == 'near'
    local options = {color = not near and Cutout.shade or nil, layer = near and 6 or 2}
    for index = #Spider.segments, 1, -1 do
        local segment = Spider.segments[index]
        local fromX, fromY = leg.chain:point(index)
        local toX, toY = leg.footX, leg.footY
        if index < leg.chain.count then
            toX, toY = leg.chain:point(index + 1)
        end
        options.finish = segment.finish
        self.cutout:bone(segment.part, fromX, fromY, toX, toY, segment.thickness, options)
    end
end

function Spider:draw(area)
    self.cave:draw()
    local colors = Spider.colors
    if self.target then
        local goalX, goalY = self.cave:project(self.target[1], self.target[2], 0)
        graphics2d.drawRing(goalX, goalY, 14, 3, colors.goal, {layer = 8})
    end
    if self.thread then
        local color = m.color(colors.silk):withAlpha(0.7 * self.thread.life)
        local tipX, tipY = self:at(-108, 14)
        graphics2d.drawLine(self.thread.x, self.thread.y, tipX, tipY, 1.5, color, {layer = 2})
    end
    for _, leg in ipairs(self.legs) do
        self:drawLeg(leg)
        if self.showGuides then
            graphics2d.drawCircle(leg.restX, leg.restY, 4, '#FF6FDCA0', {layer = 30})
            graphics2d.drawCircle(leg.poleX, leg.poleY, 3, '#FF8FB0FF', {layer = 30})
        end
    end
    self:drawBody()
end

return Spider
