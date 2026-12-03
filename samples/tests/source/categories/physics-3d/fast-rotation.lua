-- Rotors that a hinge motor drives at sixteen turns a second: in the first pane the default `maxAngularSpeed` of a body, seven and a half turns a second, holds the rotor back, in the second a body whose `maxAngularSpeed` the app raised reaches the speed of its motor.
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')
local ui = require('haylen.ui')

local PhysicsView3D = require('categories.physics-3d.physics-view')

local FastRotation = haylen.class('FastRotation3D', PhysicsView3D)

FastRotation.panes = 2

FastRotation.code = [[
-- A body turns no faster than its max angular speed, 15 pi radians a second by default.
local rotor = world:addBody({shape = blade, maxAngularSpeed = 200})
world:addJoint('hinge', rotor, nil, {axis = {0, 0, 1}, normal = {1, 0, 0},
    motor = {state = 'velocity', targetVelocity = 100, maxTorque = 5000}})]]

function FastRotation:enter()
    self:frame{
        code = FastRotation.code,
        hint = 'Both rotors take the same motor. Change its speed to see where the rotor of the default limit stops following it.',
        controls = {
            ui.label{text = 'Speed of the motors in radians a second', font = 'caption', color = 'textMuted'},
            ui.slider{id = 'speed', value = 100, min = 10, max = 180, step = 10, showValue = true, decimals = 0, onChange = function(event) self:setSpeed(event.value) end},
        },
        focus = 'speed',
    }
    self.halves = {}
    local blade = physics3d.newBox({3, 0.15, 0.1})
    for index, limit in ipairs({false, true}) do
        local world = physics3d.newWorld({owner = self, gravity = {0, 0, 0}})
        local options = {shape = blade, position = {0, 3, 0}, angularDamping = 0}
        if limit then
            options.maxAngularSpeed = 200
        end
        local rotor = world:addBody(options)
        local hinge = world:addJoint('hinge', rotor, nil, {point = {0, 3, 0}, axis = {0, 0, 1}, normal = {1, 0, 0}, motor = {state = 'velocity', targetVelocity = 100, maxTorque = 5000}})
        self:show(rotor, {pane = index, color = 'hot'})
        self.halves[index] = {world = world, rotor = rotor, hinge = hinge}
    end
    -- The view frames the circle that each blade sweeps around its hinge.
    self:look({pitch = math.rad(12), bounds = m.box({-1.5, 1.5, -0.05}, {1.5, 4.5, 0.05})})
end

function FastRotation:setSpeed(speed)
    for _, half in ipairs(self.halves) do
        half.hinge.motor = {state = 'velocity', targetVelocity = speed, maxTorque = 5000}
    end
end

function FastRotation:fixedUpdate(step)
    for _, half in ipairs(self.halves) do
        half.world:step(step)
    end
end

function FastRotation:update(dt)
    FastRotation.super.update(self, dt)
    self:status(string.format('The rotor with the default limit turns at %.0f radians a second. The rotor whose limit was raised: %.0f.', self.halves[1].rotor.angularVelocity.z, self.halves[2].rotor.angularVelocity.z))
end

function FastRotation:draw()
    self:compare('The default max angular speed', 'A raised max angular speed')
end

return FastRotation
