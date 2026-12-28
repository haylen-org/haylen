-- A painted pool table seen from above in a world without gravity, whose cushions and pockets lie where the picture shows them: balls that slow down by linear damping and fall asleep early, a cue aimed with the pointer or a stick with a guide from `world:castShape`, cushions cut at the pockets and pocket sensors that take the balls and count them. The cue breaks the rack by itself when the test opens.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Cutout = require('categories.procedural-2d.cutout')
local Look = require('categories.physics-2d.look')
local PhysicsTest = require('categories.physics-2d.physics-test')

local Pool = haylen.class('Pool', PhysicsTest)

Pool.code = [[
local world = physics2d.world(scene.world(self), {gravity = {0, 0}})
local ball = world:addBody({position = {300, 0}, shape = physics2d.newCircle(22), linearDamping = 0.9, sleepVelocity = 12, restitution = 0.95})
local pocket = world:addBody({type = 'static', position = spot, shape = physics2d.newCircle(30), sensor = true})
world:on('sensorBegin', function(pocket, ball) self:sink(ball) end, {owner = self})
local hit = world:castShape(circle, {cue.x, cue.y}, aim * 1600)  -- The guide.
cue:applyImpulse(aim * power * cue.mass)]]

Pool.actions = {
    {name = 'turn', type = 'axis', positive = {'key:d', 'key:right', 'button:dpadRight'}, negative = {'key:a', 'key:left', 'button:dpadLeft'}},
    {name = 'aim', type = 'vector', bindings = {'stick:left', 'virtualStick:aim'}},
    {name = 'shoot', type = 'button', bindings = {'key:space', 'button:south', 'virtual:shoot'}},
}

Pool.cushionCategory, Pool.ballCategory, Pool.cueCategory, Pool.pocketCategory = 1, 2, 4, 8
-- The size of the picture of the table in the world, whose middle is the origin.
Pool.table = {1600, 842}
-- Half the size of the cloth between the noses of the cushions, and the depth of the cushions behind them.
Pool.halfWidth, Pool.halfHeight = 660, 284
Pool.cushionDepth = 43
Pool.rail = {760, 380}
Pool.pockets = {{-681, -311}, {0, -331}, {681, -311}, {-681, 311}, {0, 331}, {681, 311}}
Pool.radius = 22
Pool.maxSpeed = 2400
Pool.chargeTime = 1.2
Pool.ready = 40
Pool.head = {-330, 0}
-- The spot where the front ball of the rack stands.
Pool.foot = {300, 0}
Pool.breakPower = 1
Pool.cueLength = 520

function Pool:enter()
    self:frame{
        code = Pool.code,
        hint = 'Drag back from the cue ball and let go to shoot, or turn the cue with A and D, the arrows or the left stick and hold Space or the south button to charge the shot. R or the X button racks the balls again.',
        controls = {
            ui.button{id = 'rack', text = 'Rack the balls', onClick = function() self:build() end},
        },
        play = true,
        actions = Pool.actions,
        view = {1960, 880},
        overlay = {
            ui.touchStick{action = 'aim', radius = 110, mode = 'floating', touchOnly = true, anchor = 'bottomLeft', anchorTo = 'parent', margin = {0, 0, 24, 24}, width = 360, height = 300},
            ui.touchButton{action = 'shoot', text = 'Shoot', size = 150, touchOnly = true, anchor = 'bottomRight', anchorTo = 'parent', margin = {0, 24, 24, 0}},
        },
    }
    self.art = Cutout('physics-2d/tables.json')
    self.picture = assets.texture('physics-2d/pool-table.png', {filter = 'linear', mipmaps = true})
    self.circle = physics2d.newCircle(Pool.radius)
    self:build()
    self.breaking = true
end

function Pool:build()
    if self.world then
        self.world:destroy()
    end
    self.world = physics2d.world(scene.world(self), {gravity = {0, 0}})
    for _, points in ipairs(Pool.cushions()) do
        self.world:addBody({type = 'static', shape = physics2d.newPolygon(points), restitution = 0.8, friction = 0.2, category = Pool.cushionCategory})
    end
    local edgeX, edgeY = Pool.rail[1], Pool.rail[2]
    self.world:addBody({type = 'static', shape = physics2d.newChain({{-edgeX, -edgeY}, {-edgeX, edgeY}, {edgeX, edgeY}, {edgeX, -edgeY}}, {loop = true}), category = Pool.cushionCategory})
    for _, spot in ipairs(Pool.pockets) do
        self.world:addBody({type = 'static', position = spot, shape = physics2d.newCircle(30), sensor = true, category = Pool.pocketCategory})
    end

    -- The rack is a triangle of fifteen balls whose rows touch, with the eight in the middle of the third row.
    self.balls = {}
    local numbers = {1, 9, 2, 10, 8, 3, 11, 4, 12, 5, 13, 6, 14, 7, 15}
    local count, spacing = 0, Pool.radius * 2 + 0.5
    for row = 0, 4 do
        for column = 0, row do
            count = count + 1
            local number = numbers[count]
            self:addBall(Pool.foot[1] + row * spacing * 0.866, Pool.foot[2] + (column - row / 2) * spacing, number, Pool.ballCategory)
        end
    end
    self.cueBall = self:addBall(Pool.head[1], Pool.head[2], 0, Pool.cueCategory)
    self.aim, self.power, self.pocketed, self.shots, self.charging, self.breaking = 0, 0, 0, 0, false, false

    self.world:on('sensorBegin', function(_, visitor)
        if visitor.type == 'dynamic' then
            self:sink(visitor)
        end
    end, {owner = self})
end

-- Returns the corners of the six cushions, each cut where it meets a pocket so the mouths open toward the cloth.
function Pool.cushions()
    local width, height, depth = Pool.halfWidth, Pool.halfHeight, Pool.cushionDepth
    local cushions = {}
    for _, sign in ipairs({-1, 1}) do
        for _, side in ipairs({-1, 1}) do
            local nose, outer = sign * height, sign * (height + depth)
            cushions[#cushions + 1] = {{side * 72, nose}, {side * (width - 55), nose}, {side * (width - 33), outer}, {side * 53, outer}}
        end
        local nose, outer = sign * width, sign * (width + depth)
        cushions[#cushions + 1] = {{nose, -(height - 48)}, {outer, -(height - 28)}, {outer, height - 28}, {nose, height - 48}}
    end
    return cushions
end

-- A pocket takes a ball off the table and gives the cue ball back at its spot.
function Pool:sink(ball)
    if ball == self.cueBall then
        ball:setTransform(Pool.head, 0)
        ball.linearVelocity = {0, 0}
    else
        self.pocketed = self.pocketed + 1
        ball:destroy()
    end
end

function Pool:addBall(x, y, number, category)
    local ball = self.world:addBody({position = {x, y}, shape = self.circle, linearDamping = 0.9, angularDamping = 1.5, sleepVelocity = 12, restitution = 0.95, friction = 0.05, category = category})
    ball.data = {picture = 'pool-' .. number}
    self.balls[#self.balls + 1] = ball
    return ball
end

function Pool:isReady()
    return self.cueBall.linearVelocity:length() < Pool.ready
end

function Pool:shoot()
    if self:isReady() and self.power > 0.03 then
        local speed = self.power * Pool.maxSpeed * self.cueBall.mass
        self.cueBall:applyImpulse(m.vec2(math.cos(self.aim), math.sin(self.aim)) * speed)
        self.shots = self.shots + 1
    end
    self.power, self.charging, self.dragging, self.breaking = 0, false, false, false
end

function Pool:exit()
    Pool.super.exit(self)
    input.clearVirtual()
end

function Pool:update(dt)
    Pool.super.update(self, dt)
    if input.pressed('reset') then
        self:build()
    end
    local pointer, cue = self.pointer, self.cueBall
    if pointer.pressed and not ui.usingPointer() then
        self.dragging, self.breaking = true, false
    end
    if self.dragging then
        local dx, dy = cue.x - pointer.worldX, cue.y - pointer.worldY
        self.aim = math.atan(dy, dx)
        self.power = math.min(1, math.sqrt(dx * dx + dy * dy) / 300)
        if pointer.released then
            self:shoot()
        end
    end

    local aimX, aimY = input.vector('aim')
    if aimX * aimX + aimY * aimY > 0.36 then
        self.aim, self.breaking = math.atan(aimY, aimX), false
    end
    self.aim = self.aim + input.value('turn') * 1.2 * dt
    if input.down('shoot') then
        self.charging, self.breaking = true, false
        self.power = math.min(1, self.power + dt / Pool.chargeTime)
    elseif self.charging then
        self:shoot()
    end

    -- The opening break draws the cue back by itself and strikes once it reaches its power.
    if self.breaking then
        self.power = self.power + dt / Pool.chargeTime
        if self.power >= Pool.breakPower then
            self:shoot()
        end
    end

    local rolling = self.world.activeBodyCount
    local still = rolling == 0 and 'every ball rests' or string.format('%d %s still rolling', rolling, rolling == 1 and 'ball is' or 'balls are')
    self:status(string.format('%d of 15 balls are pocketed after %d %s, and %s.', self.pocketed, self.shots, self.shots == 1 and 'shot' or 'shots', still))
end

function Pool:fixedUpdate(step)
    self:simulate(self.world, step)
end

function Pool:drawTable()
    local width, height = Pool.table[1], Pool.table[2]
    graphics2d.drawRect(graphics2d.canvasBounds(), '#FF2B2440', {layer = -30})
    graphics2d.drawShape({-width / 2 - 14, -height / 2 + 6, width + 28, height + 28}, {radius = 80, color = '#59000000', softness = 40, layer = -21})
    graphics2d.draw(self.picture, 0, 0, {width = width, height = height, layer = -20})
end

-- Every ball stands on its soft shadow, drawn before all the balls, so the shadow of one never lies on another.
function Pool:drawBall(ball)
    local width = Pool.radius * 2 + 2
    graphics2d.drawShape({ball.x - Pool.radius + 5, ball.y - Pool.radius + 8, Pool.radius * 2, Pool.radius * 2}, {kind = 'ellipse', color = '#4D0B2A12', softness = 8, layer = 0})
    self.art:part(ball.data.picture, ball.x, ball.y, width, self.art:height(ball.data.picture, width), 0, {layer = 1})
end

-- The cue points at the ball along the aim and pulls back from it with the power of the shot.
function Pool:drawCue(direction)
    local start = Pool.radius + 10 + self.power * 120
    local tip = m.vec2(self.cueBall.x, self.cueBall.y) - direction * start
    self.art:part('cue', tip.x, tip.y, Pool.cueLength, self.art:height('cue', Pool.cueLength), self.aim + math.pi, {pivotX = 0, layer = 6})
end

function Pool:draw(area)
    self:drawTable()
    for _, ball in ipairs(self.balls) do
        if ball.valid then
            self:drawBall(ball)
        end
    end
    if not self:isReady() then
        return
    end

    -- A circle cast along the aim finds the first ball or cushion the cue ball would touch, where the guide draws its ghost.
    local cue = m.vec2(self.cueBall.x, self.cueBall.y)
    local direction = m.vec2(math.cos(self.aim), math.sin(self.aim))
    local hit = self.world:castShape(self.circle, cue, direction * 1600, {mask = Pool.cushionCategory | Pool.ballCategory})
    local ghost = cue + direction * (hit and hit.distance or 1600)
    local from, to = cue + direction * Pool.radius, ghost - direction * Pool.radius
    Look.dashed(from.x, from.y, to.x, to.y, '#CCFFFFFF', 3)
    graphics2d.drawRing(ghost.x, ghost.y, Pool.radius, 3 * Look.pixel, '#E6FFFFFF', {layer = 3})
    self:drawCue(direction)
end

return Pool
