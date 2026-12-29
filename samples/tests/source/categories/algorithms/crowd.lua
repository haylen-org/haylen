-- An avoidance that steps hundreds of people with ORCA without a navigation mesh, so two crowds cross a square and pass each other, its fountain and its wells without touching, plus the flocking weights of separation, alignment and cohesion.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local navigation2d = require('haylen.navigation2d')
local profiler = require('haylen.debug')
local ui = require('haylen.ui')

local AlgorithmTest = require('categories.algorithms.algorithm-test')
local Art = require('categories.algorithms.art')
local Cover = require('categories.algorithms.cover')
local Props = require('categories.algorithms.props')

local Crowd = haylen.class('Crowd', AlgorithmTest)

Crowd.code = [[
local avoidance = navigation2d.newAvoidance({separation = 0.2, alignment = 0, cohesion = 0})
avoidance:addObstacle({{-40, -40}, {40, -40}, {40, 40}, {-40, 40}})
local id = avoidance:addAgent({position = {-650, 120}, radius = 12, maxSpeed = 120})
avoidance:setTarget(id, {650, 120})
avoidance:step(dt)  -- Moves every agent without overlaps.]]

local kAgents = 300
local kRadius = 12
-- What stands on the square: its place, its name and its height, each on a block of 80 units that the people walk around.
local kPillars = {{-250, -140, 'well', 118}, {250, 140, 'well', 118}, {0, 0, 'fountain', 142}, {-250, 170, 'flowers', 100}, {250, -170, 'flowers', 100}}
-- The hedge around the square, whose inner edge is where the walls stand.
local kHedge, kSquare = {-800, -446, 1600, 892}, {-746, -386, 1492, 772}
-- The people stand this tall and hop this many times a second at full speed.
local kHeight, kHops = 58, 11
local kWalls = {{-820, -460, 1640, 74}, {-820, 386, 1640, 74}, {-820, -460, 74, 920}, {746, -460, 74, 920}}

function Crowd:enter()
    self:frame{
        hint = 'Pick where the people go. Two crowds cross a square without touching each other. With the pointer mode they flock to the pointer, and the sliders weigh the flocking forces on top of the collision avoidance. R or the X button sends them again.',
        code = Crowd.code,
        controls = {
            ui.formField{label = 'Where the people go', ui.radioGroup{id = 'mode', items = {{id = 'swap', text = 'Swap sides'}, {id = 'circle', text = 'Cross a circle'}, {id = 'pointer', text = 'Follow the pointer'}}, selected = 'swap', onChange = function(event) self:setMode(event.selected) end}},
            ui.formField{label = 'Separation', ui.slider{id = 'separation', value = 0.2, min = 0, max = 2, showValue = true, onChange = function(event) self.avoidance.separation = event.value end}},
            ui.formField{label = 'Alignment', ui.slider{id = 'alignment', value = 0, min = 0, max = 2, showValue = true, onChange = function(event) self.avoidance.alignment = event.value end}},
            ui.formField{label = 'Cohesion', ui.slider{id = 'cohesion', value = 0, min = 0, max = 2, showValue = true, onChange = function(event) self.avoidance.cohesion = event.value end}},
        },
        focus = 'mode',
    }
    self.random = m.random(71)
    self.art, self.props = Art(), Props()
    self.ground, self.hedge = Cover('stone'), Cover('hedge')
    self.hedge:addRing(kHedge, kSquare, 20)
    self.avoidance = navigation2d.newAvoidance({separation = 0.2})
    for _, pillar in ipairs(kPillars) do
        local x, y = pillar[1], pillar[2]
        self.avoidance:addObstacle({{x - 40, y - 40}, {x + 40, y - 40}, {x + 40, y + 40}, {x - 40, y + 40}})
    end
    -- The walls of the square keep the people inside it.
    for _, wall in ipairs(kWalls) do
        local x, y, width, height = wall[1], wall[2], wall[3], wall[4]
        self.avoidance:addObstacle({{x, y}, {x + width, y}, {x + width, y + height}, {x, y + height}})
    end
    self.agents = {}
    for index = 1, kAgents do
        local left = index % 2 == 0
        local x = (left and -650 or 650) + self.random:range(-80, 80)
        local y = self.random:range(-340, 340)
        self.agents[index] = {id = self.avoidance:addAgent({position = {x, y}, radius = kRadius, maxSpeed = self.random:range(90, 140)}), left = left, angle = index / kAgents * math.pi * 2}
    end
    self.disc = {kind = 'ellipse', color = nil, borderWidth = 2, borderColor = '#A0FFFFFF', layer = 1}
    self:setMode('swap')
end

-- Every agent gets a target by the mode, with a small spread so agents that want the same spot do not stand off.
function Crowd:setMode(mode)
    self.mode = mode
    for _, agent in ipairs(self.agents) do
        local position = self.avoidance:position(agent.id)
        if mode == 'swap' then
            agent.left = not agent.left
            self.avoidance:setTarget(agent.id, {(agent.left and -650 or 650) + self.random:range(-80, 80), position.y})
        elseif mode == 'circle' then
            self.avoidance:setPosition(agent.id, {math.cos(agent.angle) * 360, math.sin(agent.angle) * 360})
            self.avoidance:setTarget(agent.id, {-math.cos(agent.angle) * 360, -math.sin(agent.angle) * 360})
        end
    end
end

function Crowd:update(dt)
    Crowd.super.update(self, dt)
    if input.pressed('reset') then
        self:setMode(self.mode)
    end
    if self.mode == 'pointer' then
        for index, agent in ipairs(self.agents) do
            local spread = (index % 12) * 6
            self.avoidance:setTarget(agent.id, {self.pointer.worldX + math.cos(index) * spread, self.pointer.worldY + math.sin(index) * spread})
        end
    end
    profiler.beginScope('avoidance')
    self.avoidance:step(dt)
    profiler.endScope()
    self:status(string.format('%d people keep clear of each other, stepped in %s.', self.avoidance.agentCount, AlgorithmTest.milliseconds(self:timing('avoidance'))))
end

-- Each person stands on a disc as wide as the radius that the avoidance keeps clear, in the color of the side it started on, faces the way it walks and hops along.
function Crowd:draw(area)
    self.ground:spread(-2, '#FFC9C4D6')
    self.hedge:draw(2, {height = 10, side = '#FF2C6B33', lineWidth = 3, line = Art.outline, shadow = 8})
    for _, pillar in ipairs(kPillars) do
        local x, y = pillar[1], pillar[2] + 38
        Art.shadow(x, y - 4, 128, 1)
        self.props:draw(pillar[3], x, y, pillar[4], Art.depth(y))
    end

    local disc, time = self.disc, haylen.elapsed()
    for index, agent in ipairs(self.agents) do
        local position = self.avoidance:position(agent.id)
        local velocity = self.avoidance:velocity(agent.id)
        disc.color = agent.left and '#902F86F6' or '#90F0473E'
        graphics2d.drawShape({position.x - kRadius, position.y - kRadius, kRadius * 2, kRadius * 2}, disc)

        local walks = math.min(1, velocity:length() / 60)
        if math.abs(velocity.x) > 8 then
            agent.flip = velocity.x < 0
        end
        local hop = math.abs(math.sin(time * kHops + index)) * 5 * walks
        self.art:character(position.x, position.y + 4 - hop, kHeight, agent.left and 'blue' or 'red', Art.depth(position.y), agent.flip)
    end
end

return Crowd
