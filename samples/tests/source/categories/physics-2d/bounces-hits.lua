-- Bouncy balls dropped from five heights in two worlds where a meter is 300 units, so one meter per second is a speed the eye sees. On the left the default thresholds of one meter per second stop slow impacts dead and report no hit for them, so the low balls never bounce and the high ones stop while their bounces still show, and on the right `restitutionThreshold` and `hitThreshold` are low, so every ball keeps bouncing and every impact flashes through the `hit` event of the world.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')
local ui = require('haylen.ui')

local Look = require('categories.physics-2d.look')
local PhysicsTest = require('categories.physics-2d.physics-test')
local Scenery = require('categories.physics-2d.scenery')

local BouncesHits = haylen.class('BouncesHits', PhysicsTest)

BouncesHits.code = [[
local world = physics2d.world(nodes.newWorld({owner = self}), {pixelsPerMeter = 300})  -- Bounces and hits from 300 units per second.
local lively = physics2d.world(nodes.newWorld({owner = self}), {pixelsPerMeter = 300, restitutionThreshold = 4, hitThreshold = 8})
world:addBody({shape = physics2d.newCircle(24), restitution = 0.9})
world:on('hit', function(contact) flash(contact.first, contact.second) end)  -- Every impact faster than the hit threshold.]]

BouncesHits.ground = 340
BouncesHits.radius = 24
BouncesHits.ballShape = physics2d.newCircle(BouncesHits.radius)
BouncesHits.floorShape = physics2d.newBox({800, 60})
BouncesHits.heights = {20, 45, 90, 180, 330}
BouncesHits.flash = 0.25
BouncesHits.colors = {'teal', 'green', 'yellow', 'orange', 'red'}
-- A meter is this many units in both worlds, so the heights read in centimeters.
BouncesHits.pixelsPerMeter = 300

function BouncesHits:enter()
    self:frame{
        code = BouncesHits.code,
        hint = 'Each ball flashes a ring when its world reports a hit. Drop the balls again to start the bounces over. R or the X button starts over.',
        controls = {
            ui.button{id = 'drop', text = 'Drop the balls again', onClick = function() self:drop() end},
            ui.label{text = 'Bounciness of the balls', font = 'caption', color = 'textMuted'},
            ui.slider{id = 'restitution', accessibilityLabel = 'Bounciness of the balls', value = 0.9, min = 0.3, max = 1, step = 0.05, showValue = true, decimals = 2, onChange = function(event) self:setRestitution(event.value) end},
            ui.button{id = 'reset', text = 'Start over', onClick = function() self:build() end},
        },
        pointer = false,
        focus = 'drop',
    }
    self.restitution = 0.9
    self.mark = {0, 0, 0, 0}
    self.markStroke = {width = 1, color = '#FFFFFFFF', cap = 'round', dashes = {1, 1}, layer = 0}
    self:build()
end

function BouncesHits:build()
    if self.halves then
        for _, half in ipairs(self.halves) do
            half.nodesWorld:destroy()
        end
    end
    self.halves = {}
    for index, low in ipairs({false, true}) do
        local origin = index == 1 and -400 or 400
        local options = {pixelsPerMeter = BouncesHits.pixelsPerMeter}
        if low then
            options.restitutionThreshold, options.hitThreshold = 4, 8
        end
        local nodesWorld = nodes.newWorld({owner = self})
        local world = physics2d.world(nodesWorld, options)
        world:addBody({type = 'static', shape = BouncesHits.floorShape, position = {origin, BouncesHits.ground + 30}})
        local half = {nodesWorld = nodesWorld, world = world, origin = origin, balls = {}, hits = 0}
        for slot = 1, #BouncesHits.heights do
            local ball = world:addBody({shape = BouncesHits.ballShape, restitution = self.restitution, position = {origin + (slot - 3) * 130, 0}})
            ball.data = {flash = 0, slot = slot}
            Look.dress(ball, BouncesHits.colors[slot])
            half.balls[slot] = ball
        end
        world:on('hit', function(contact)
            for _, body in ipairs({contact.first, contact.second}) do
                if body.data and body.data.flash then
                    body.data.flash = BouncesHits.flash
                    half.hits = half.hits + 1
                end
            end
        end)
        self.halves[index] = half
    end
    self:drop()
end

function BouncesHits:drop()
    for _, half in ipairs(self.halves) do
        for slot, ball in ipairs(half.balls) do
            ball:setTransform({ball.x, BouncesHits.ground - BouncesHits.radius - BouncesHits.heights[slot]}, 0)
            ball.linearVelocity = {0, 0}
        end
    end
end

function BouncesHits:setRestitution(value)
    self.restitution = value
    for _, half in ipairs(self.halves) do
        for _, ball in ipairs(half.balls) do
            ball.restitution = value
        end
    end
end

-- Counts the balls of a side that still bounce.
function BouncesHits:bouncing(half)
    local count = 0
    for _, ball in ipairs(half.balls) do
        count = count + ((BouncesHits.ground - BouncesHits.radius - ball.y > 1 or math.abs(ball.linearVelocity.y) > 4) and 1 or 0)
    end
    return count
end

function BouncesHits:update(dt)
    BouncesHits.super.update(self, dt)
    if input.pressed('reset') then
        self:build()
    end
    for _, half in ipairs(self.halves) do
        for _, ball in ipairs(half.balls) do
            ball.data.flash = math.max(0, ball.data.flash - dt)
        end
    end
    local left, right = self.halves[1], self.halves[2]
    self:status(string.format('With the default thresholds %d of 5 balls still bounce and %d hits were reported, and with low ones %d still bounce after %d hits.', self:bouncing(left), left.hits, self:bouncing(right), right.hits))
end

function BouncesHits:fixedUpdate(step)
    for _, half in ipairs(self.halves) do
        self:simulate(half.world, step)
    end
end

-- The height a ball starts from is a white dashed line with the bold outline of the art, and its value in centimeters above it.
function BouncesHits:drawHeight(x, slot)
    local unit = Look.pixel
    local start = BouncesHits.ground - BouncesHits.radius - BouncesHits.heights[slot]
    local mark, stroke = self.mark, self.markStroke
    mark[1], mark[2], mark[3], mark[4] = x - 40, start, x + 40, start
    stroke.dashes[1], stroke.dashes[2] = 12 * unit, 9 * unit
    stroke.width, stroke.color = 8 * unit, Look.ink
    graphics2d.drawStroke(mark, stroke)
    stroke.width, stroke.color = 4 * unit, '#FFFFFFFF'
    graphics2d.drawStroke(mark, stroke)
    local centimeters = math.floor(BouncesHits.heights[slot] / BouncesHits.pixelsPerMeter * 100 + 0.5)
    self:tag(string.format('%d cm', centimeters), x, start - BouncesHits.radius - 16, {size = 18})
end

function BouncesHits:draw(area)
    Scenery.sky(self.camera, BouncesHits.ground)
    Scenery.ground(BouncesHits.ground)
    self:compare('Default thresholds', 'Low thresholds', 0, -350)
    local unit = Look.pixel
    for _, half in ipairs(self.halves) do
        self:label(string.format('%d hits reported', half.hits), half.origin, -300, {size = 18})
        for slot, ball in ipairs(half.balls) do
            self:drawHeight(ball.x, slot)
            Look.draw(ball, {layer = 1})
            local flash = ball.data.flash / BouncesHits.flash
            if flash > 0 then
                local grow = 1 - flash
                graphics2d.drawRing(ball.x, BouncesHits.ground - 4, BouncesHits.radius * (0.8 + grow * 1.4), 5 * unit * flash + unit, {1, 1, 1, flash}, {layer = 2})
            end
        end
    end
end

return BouncesHits
