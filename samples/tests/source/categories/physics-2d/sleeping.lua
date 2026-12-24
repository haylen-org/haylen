-- The same pyramid of blocks in two worlds: with sleeping off every block stays awake and the solver works on the settled pile every step, and with sleeping on the pile falls asleep once it rests, costs almost nothing, and wakes where something touches it. The cost of each world is the average time of its steps over half a second, which the plates and the status show alike.
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')
local ui = require('haylen.ui')

local Grab = require('categories.physics-2d.grab')
local Look = require('categories.physics-2d.look')
local PhysicsTest = require('categories.physics-2d.physics-test')
local Scenery = require('categories.physics-2d.scenery')

local Sleeping = haylen.class('Sleeping', PhysicsTest)

Sleeping.code = [[
local world = physics2d.world(nodes.newWorld({owner = self}), {sleepEnabled = true})
local block = world:addBody({position = {0, 345}, sleepVelocity = 3.2})
local asleep = not block.awake
world:wakeAll()
local stats = world:stats()
print(stats.activeBodies, stats.stepMilliseconds)]]

Sleeping.rows = 22
Sleeping.size = 24
-- The plates and the status show the average step of each world over this many seconds.
Sleeping.sampleInterval = 0.5
Sleeping.ground = 360
Sleeping.groundShape = physics2d.newBox({780, 60})
Sleeping.blockShape = physics2d.newBox({Sleeping.size, Sleeping.size})
Sleeping.ballShape = physics2d.newCircle(26)
Sleeping.awake = Look.material('orange')
Sleeping.asleep = Look.tint('orange', '#FF8E9AC0', '#FF6A7398', '#FFB4BEDC')

function Sleeping:enter()
    self:frame{
        code = Sleeping.code,
        hint = 'Blocks turn gray while they sleep. Drag a block or drop a ball to wake the blocks it touches, or wake every block at once. R or the X button starts over.',
        controls = {
            ui.button{id = 'ball', text = 'Drop a ball on both piles', onClick = function() self:dropBall() end},
            ui.button{id = 'wake', text = 'Wake every block', onClick = function() self:wakeAll() end},
            ui.label{text = 'Blocks sleep below this speed', font = 'caption', color = 'textMuted'},
            ui.slider{id = 'threshold', accessibilityLabel = 'Blocks sleep below this speed', value = 3.2, min = 0.5, max = 40, step = 0.5, showValue = true, decimals = 1, onChange = function(event) self:setThreshold(event.value) end},
            ui.button{id = 'reset', text = 'Start over', onClick = function() self:build() end},
        },
        focus = 'ball',
    }
    self.random = m.random(31)
    self.threshold = 3.2
    self.sampleClock = 0
    self:build()
end

function Sleeping:build()
    if self.halves then
        for _, half in ipairs(self.halves) do
            half.nodesWorld:destroy()
        end
    end
    self.halves = {}
    local size = Sleeping.size
    for index, sleeping in ipairs({false, true}) do
        local origin = index == 1 and -400 or 400
        local nodesWorld = nodes.newWorld({owner = self})
        local world = physics2d.world(nodesWorld, {sleepEnabled = sleeping})
        world:addBody({type = 'static', shape = Sleeping.groundShape, position = {origin, Sleeping.ground + 30}})
        local blocks = {}
        for row = 0, Sleeping.rows - 1 do
            for column = 0, Sleeping.rows - row - 1 do
                local x = origin + (column - (Sleeping.rows - row) / 2 + 0.5) * (size + 1)
                local block = world:addBody({shape = Sleeping.blockShape, position = {x, Sleeping.ground - size / 2 - row * size}, sleepVelocity = self.threshold})
                Look.dress(block, Sleeping.awake)
                blocks[#blocks + 1] = {body = block, look = block.data.look}
            end
        end
        self.halves[index] = {nodesWorld = nodesWorld, world = world, origin = origin, blocks = blocks, grab = Grab(world), balls = {}, total = 0, steps = 0, awake = #blocks, cost = 0}
    end
end

function Sleeping:setThreshold(value)
    self.threshold = value
    for _, half in ipairs(self.halves) do
        for _, block in ipairs(half.blocks) do
            block.body.sleepVelocity = value
        end
    end
end

function Sleeping:dropBall()
    local offset = self.random:range(-200, 200)
    for _, half in ipairs(self.halves) do
        local ball = half.world:addBody({shape = Sleeping.ballShape, density = 4, position = {half.origin + offset, -400}})
        Look.dress(ball, 'red', {spin = true})
        half.balls[#half.balls + 1] = ball
    end
end

function Sleeping:wakeAll()
    for _, half in ipairs(self.halves) do
        half.world:wakeAll()
    end
end

function Sleeping:update(dt)
    Sleeping.super.update(self, dt)
    if input.pressed('reset') then
        self:build()
    end
    for _, half in ipairs(self.halves) do
        half.grab:update(self.pointer, self.camera)
    end
    self.sampleClock = self.sampleClock + dt
    if self.sampleClock >= Sleeping.sampleInterval then
        self.sampleClock = 0
        self:sample()
    end
end

-- Takes the awake bodies of each world and the average time of its steps since the last sample, which the plates and the status show together.
function Sleeping:sample()
    for _, half in ipairs(self.halves) do
        half.awake = half.world:stats().activeBodies
        half.cost = half.steps > 0 and half.total / half.steps or 0
        half.total, half.steps = 0, 0
    end
    local left, right = self.halves[1], self.halves[2]
    self:status(string.format('A step takes %.2f ms on average for %d awake bodies without sleeping, and %.2f ms for %d with it.', left.cost, left.awake, right.cost, right.awake))
end

function Sleeping:fixedUpdate(step)
    for _, half in ipairs(self.halves) do
        self:simulate(half.world, step)
        half.total = half.total + half.world:stats().stepMilliseconds
        half.steps = half.steps + 1
    end
end

function Sleeping:draw(area)
    Scenery.sky(self.camera, Sleeping.ground)
    Scenery.ground(Sleeping.ground)
    self:compare('Sleeping off', 'Sleeping on', 0, -340)
    local time = haylen.elapsed()
    for _, half in ipairs(self.halves) do
        self:label(string.format('%d of %d awake, %.2f ms a step', half.awake, #half.blocks + #half.balls, half.cost), half.origin, -290, {size = 18})
        local sleepers = 0
        for _, block in ipairs(half.blocks) do
            local awake = block.body.awake
            block.look.material = awake and Sleeping.awake or Sleeping.asleep
            sleepers = sleepers + (awake and 0 or 1)
            Look.draw(block.body)
        end
        Look.drawAll(half.balls, {layer = 1})
        -- The sleeping marks rise beside the top of the pyramid, below the clouds.
        if sleepers > #half.blocks / 2 then
            for index = 0, 2 do
                local rise = (time * 0.6 + index / 3) % 1
                self:tag('z', half.origin + 110 + rise * 50 + index * 6, -40 - rise * 70, {size = 22 + index * 6, opacity = 1 - rise})
            end
        end
        half.grab:draw()
    end
end

return Sleeping
