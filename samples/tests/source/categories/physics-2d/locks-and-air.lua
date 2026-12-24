-- Three capabilities of the bodies and fields of a world side by side: motion locks that hold a lift on its line, a sledge at its height and a turnstile on its pin, a gate of a thin sensor that counts shots too fast to stop inside it in any step, and a wind field whose air carries light plates further than heavy balls and makes the tilted ones sail.
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')
local timer = require('haylen.timer')
local ui = require('haylen.ui')

local Grab = require('categories.physics-2d.grab')
local Look = require('categories.physics-2d.look')
local PhysicsTest = require('categories.physics-2d.physics-test')
local Scenery = require('categories.physics-2d.scenery')

local LocksAndAir = haylen.class('LocksAndAir', PhysicsTest)

LocksAndAir.code = [[
local sledge = world:addBody({position = {-520, 40}, locks = {y = true, rotation = true}})
local turnstile = world:addBody({position = {-390, 220}, locks = {x = true, y = true}})
world:addBody({type = 'static', shape = physics2d.newBox({6, 320}), sensor = true})  -- Shots that cross it within one step still count.
local shot = world:addBody({position = {-170, 110}, linearVelocity = {4800, 0}, continuousThreshold = 0.1})
world:addForceField({kind = 'wind', position = {520, 60}, size = {480, 560}, direction = {1, 0}, strength = 400, lift = 0.6})  -- Air that sails tilted plates.]]

LocksAndAir.ground = 340
LocksAndAir.shotShape = physics2d.newCircle(6)
LocksAndAir.plateShape = physics2d.newBox({54, 6})
LocksAndAir.liftX = -680
LocksAndAir.sledgeY = 40
LocksAndAir.wall = 790
-- The middle stage fires shots from a cannon at the left, through the gate, into a wall of steel.
LocksAndAir.cannon = {-200, 110}
LocksAndAir.gateX = 20
LocksAndAir.target = 200
LocksAndAir.maxShots = 12
-- The wind blows through the right stage, from its left edge to the wall.
LocksAndAir.wind = {x = 520, y = 60, width = 520, height = 560}
LocksAndAir.maxPlates = 16
LocksAndAir.plateColors = {'green', 'yellow', 'orange', 'pink'}

function LocksAndAir:enter()
    self:frame{
        code = LocksAndAir.code,
        hint = 'Drag the lift, the sledge and the turnstile: each moves only the way its locks allow, and without locks they fall. Fire shots through the gate, and drop plates and balls into the wind. R or the X button rebuilds.',
        controls = {
            ui.toggle{id = 'locks', text = 'Motion locks', checked = true, onChange = function(event) self:lock(event.checked) end},
            ui.button{id = 'balls', text = 'Drop balls', onClick = function() self:dropBalls() end},
            ui.toggle{id = 'auto', text = 'Fire shots', checked = true, onChange = function(event) self.firing = event.checked end},
            ui.label{text = 'Wind speed', font = 'caption', color = 'textMuted'},
            ui.slider{id = 'wind', accessibilityLabel = 'Wind speed', value = 400, min = 0, max = 700, step = 50, showValue = true, decimals = 0, onChange = function(event) self:blow(event.value, self.lift) end},
            ui.label{text = 'Lift', font = 'caption', color = 'textMuted'},
            ui.slider{id = 'lift', accessibilityLabel = 'Lift', value = 0.6, min = 0, max = 2, step = 0.1, showValue = true, decimals = 1, onChange = function(event) self:blow(self.speed, event.value) end},
            ui.button{id = 'plates', text = 'Drop plates', onClick = function() self:dropPlates(6) end},
            ui.button{id = 'reset', text = 'Rebuild', onClick = function() self:build() end},
        },
        focus = 'locks',
        view = {1640, 760},
    }
    self.camera.position = {0, 20}
    self.locked, self.firing, self.speed, self.lift = true, true, 400, 0.6
    self.random = m.random(67)
    self:build()
    timer.every(0.45, function()
        if self.firing then
            self:fire()
        end
    end, {owner = self})
end

function LocksAndAir:build()
    if self.world then
        self.world:destroy()
    end
    self.world = physics2d.world(scene.world(self))
    self.grab = Grab(self.world)
    self.balls, self.shots, self.plates = {}, {}, {}
    self.fired, self.counted = 0, 0

    local yard = self.world:addBody({type = 'static'})
    local wall = physics2d.newBox({40, 900})
    yard:addChild(physics2d.newBox({4000, 40}), {position = {0, LocksAndAir.ground + 20}})
    for _, x in ipairs({-LocksAndAir.wall - 20, LocksAndAir.wall + 20, -260, 260}) do
        yard:addChild(wall, {position = {x, 0}})
    end

    -- The left stage: a lift that only rises and falls, a sledge that only slides at its height and a turnstile that only turns.
    self.liftBody = self.world:addBody({shape = physics2d.newBox({110, 18}), position = {LocksAndAir.liftX, 120}})
    Look.dress(self.liftBody, 'steel')
    self.sledge = self.world:addBody({shape = physics2d.newBox({120, 22}), friction = 0.1, position = {-520, LocksAndAir.sledgeY}})
    Look.dress(self.sledge, 'woodCrate')
    self.turnstile = self.world:addBody({shape = physics2d.newCompound({{shape = physics2d.newBox({180, 16})}, {shape = physics2d.newBox({16, 180})}}), position = {-390, 220}})
    Look.dress(self.turnstile, 'gold')
    self:lock(self.locked)
    self:dropBalls()

    -- The middle stage: a gate of a thin sensor between the cannon and its target.
    self.gate = self.world:addBody({type = 'static', shape = physics2d.newBox({6, 320}), sensor = true, position = {LocksAndAir.gateX, LocksAndAir.cannon[2]}})
    local target = self.world:addBody({type = 'static', shape = physics2d.newBox({30, 240}), position = {LocksAndAir.target, LocksAndAir.cannon[2]}})
    Look.dress(target, 'iron')
    self.target = target
    -- A shot that bounces back off the target crosses the gate again, so the gate counts each shot once.
    self.world:on('sensorBegin', function(sensor, visitor)
        if visitor.data.shot and not visitor.data.counted then
            visitor.data.counted = true
            self.counted = self.counted + 1
            self.flash = 1
        end
    end)

    -- The right stage: the wind, and plates and balls to blow away.
    local wind = LocksAndAir.wind
    self.field = self.world:addForceField({kind = 'wind', position = {wind.x, wind.y}, size = {wind.width, wind.height}, direction = {1, 0}, strength = self.speed, lift = self.lift})
    self:dropPlates(8)
    local heavyBall = physics2d.newCircle(26)
    for index = 1, 2 do
        local ball = self.world:addBody({shape = heavyBall, density = 4, restitution = 0.2, position = {340 + index * 90, LocksAndAir.ground - 40}})
        Look.dress(ball, 'iron', {spin = true})
        self.plates[#self.plates + 1] = ball
    end
end

-- Turns the locks of the three bodies of the left stage on or off, so they hold their lines or fall like any body.
function LocksAndAir:lock(value)
    self.locked = value
    self.liftBody.locks = {x = value, rotation = value}
    self.sledge.locks = {y = value, rotation = value}
    self.turnstile.locks = {x = value, y = value}
    for _, body in ipairs({self.liftBody, self.sledge, self.turnstile}) do
        body.awake = true
    end
end

function LocksAndAir:dropBalls()
    for _ = 1, 5 do
        local ball = self.world:addBody({shape = physics2d.newCircle(self.random:range(14, 22)), restitution = 0.3, position = {self.random:range(-740, -300), self.random:range(-360, -200)}})
        Look.dress(ball, 'blue')
        self.balls[#self.balls + 1] = ball
        if #self.balls > 20 then
            table.remove(self.balls, 1):destroy()
        end
    end
end

function LocksAndAir:fire()
    local cannon = LocksAndAir.cannon
    local shot = self.world:addBody({shape = LocksAndAir.shotShape, density = 4, position = {cannon[1] + 30, cannon[2]}, linearVelocity = {4800, 0}, gravityScale = 0, continuousThreshold = 0.1})
    Look.dress(shot, 'yellow')
    shot.data.shot = true
    self.fired = self.fired + 1
    self.shots[#self.shots + 1] = shot
    if #self.shots > LocksAndAir.maxShots then
        table.remove(self.shots, 1):destroy()
    end
end

function LocksAndAir:dropPlates(count)
    local wind = LocksAndAir.wind
    for _ = 1, count do
        local plate = self.world:addBody({shape = LocksAndAir.plateShape, density = 2.5, position = {self.random:range(wind.x - wind.width / 2 + 30, wind.x), self.random:range(-300, 0)}, rotation = self.random:range(-0.6, 0.6)})
        Look.dress(plate, LocksAndAir.plateColors[self.random:integer(1, #LocksAndAir.plateColors)])
        self.plates[#self.plates + 1] = plate
        if #self.plates > LocksAndAir.maxPlates then
            table.remove(self.plates, 1):destroy()
        end
    end
end

-- Sets the speed and the lift of the air of the wind field.
function LocksAndAir:blow(speed, lift)
    self.speed, self.lift = speed, lift
    self.field.strength = speed
    self.field.lift = lift
end

function LocksAndAir:update(dt)
    LocksAndAir.super.update(self, dt)
    if input.pressed('reset') then
        self:build()
    end
    self.grab:update(self.pointer, self.camera)
    self.flash = math.max(0, (self.flash or 0) - dt * 4)
    self:status(string.format('The gate counted %d of %d shots. The wind blows at %d units a second with a lift of %.1f.', self.counted, self.fired, self.speed, self.lift))
end

function LocksAndAir:fixedUpdate(step)
    self:simulate(self.world, step)
end

function LocksAndAir:draw(area)
    Scenery.sky(self.camera, LocksAndAir.ground)
    Scenery.ground(LocksAndAir.ground)
    local unit = Look.pixel
    for _, x in ipairs({-LocksAndAir.wall - 20, -260, 260, LocksAndAir.wall + 20}) do
        Look.block(x, 0, 40, 900, 'stone', -2)
    end
    -- The lines the locks hold the lift and the sledge on.
    Look.dashed(LocksAndAir.liftX, -300, LocksAndAir.liftX, LocksAndAir.ground, '#99FFFFFF', -1)
    Look.dashed(-760, LocksAndAir.sledgeY, -280, LocksAndAir.sledgeY, '#99FFFFFF', -1)
    Look.drawAll({self.liftBody, self.sledge, self.turnstile})
    Look.drawAll(self.balls, {layer = 1})
    Look.drawAll(self.shots, {layer = 2})
    Look.drawAll(self.plates, {layer = 1})
    Look.draw(self.target)
    Look.block(LocksAndAir.cannon[1], LocksAndAir.cannon[2], 60, 30, 'iron', 3)
    Look.line(LocksAndAir.gateX, LocksAndAir.cannon[2] - 160, LocksAndAir.gateX, LocksAndAir.cannon[2] + 160, (6 + 6 * self.flash) * unit, self.flash > 0 and '#FFFFE6A0' or '#CC7BE6C9', 4)
    self:label('Motion locks', -520, -330)
    self:label('A sensor gate', 0, -330)
    self:label('Wind with lift', 520, -330)
    self.grab:draw()
end

return LocksAndAir
