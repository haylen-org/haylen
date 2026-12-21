-- Rotors that a hinge motor drives in a world without gravity: in the first pane the default `maxAngularSpeed` of a body, seven and a half turns a second, holds the rotor back, in the second a body whose `maxAngularSpeed` the app raised reaches the speed of its motor. The person sets the speed of the motors and the raised limit, turns the motors off to let the rotors coast, grabs a rotor and throws balls into the blades.
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')
local ui = require('haylen.ui')

local PhysicsView3D = require('categories.physics-3d.physics-view')

local FastRotation = haylen.class('FastRotation3D', PhysicsView3D)

FastRotation.panes = 2

-- The highest spin of a body unless it names another, in radians a second.
FastRotation.defaultLimit = 47.12

FastRotation.maxTorque = 5000

-- The tower behind each rotor that holds its hinge up and the hub over the hinge, in meters.
FastRotation.tower = physics3d.newBox({0.3, 3, 0.2})
FastRotation.hub = physics3d.newBox({0.3, 0.3, 0.1})

function FastRotation:enter()
    self.speed = 100
    self.limit = 200
    self.running = true
    self.halves = {}
    local blade = physics3d.newBox({3, 0.15, 0.1})
    for index, raised in ipairs({false, true}) do
        local world = physics3d.world(self:nodesWorld(index), {gravity = {0, 0, 0}})
        local options = {shape = blade, position = {0, 3, 0}, angularDamping = 0}
        if raised then
            options.maxAngularSpeed = self.limit
        end
        local rotor = world:addBody(options)
        local hinge = world:addJoint('hinge', rotor, nil, {point = {0, 3, 0}, axis = {0, 0, 1}, normal = {1, 0, 0}, motor = self:motor()})
        self:show(rotor, {pane = index, color = 'accent'})
        self:showPart(function() return m.vec3(0, 1.5, -0.2), m.quat() end, {shape = FastRotation.tower, pane = index, color = 'scenery'})
        self:showPart(function() return m.vec3(0, 3, 0.1), m.quat() end, {shape = FastRotation.hub, pane = index, color = 'metal'})
        self:reach(world, {pane = index})
        self.halves[index] = {world = world, rotor = rotor, hinge = hinge}
    end
    -- The view frames the circle that each blade sweeps around its hinge and the tower under it.
    self:look({pitch = math.rad(12), bounds = m.box3d({-1.5, 0, -0.3}, {1.5, 4.5, 0.15})})
    self:ground()
    self:frame{
        code = self:source(),
        hint = 'Both rotors take the same motor. Raise its speed past 47 radians a second to see the rotor on the left stop following it, and lower the limit on the right under the speed of the motor to hold that rotor back too. The worlds have no gravity, so a ball flies straight until a blade bats it away. Press and drag a rotor, or hold the action button over it, to grab it.',
        controls = {
            ui.formField{label = 'Speed of the motors in radians a second', ui.slider{id = 'speed', min = 10, max = 180, step = 10, value = self.speed, showValue = true, decimals = 0, onChange = function(event) self:setSpeed(event.value) end}},
            ui.formField{label = 'Max angular speed on the right', ui.slider{id = 'limit', min = 20, max = 300, step = 10, value = self.limit, showValue = true, decimals = 0, onChange = function(event) self:setLimit(event.value) end}},
            ui.toggle{id = 'motors', text = 'Motors', checked = self.running, onChange = function(event) self:setRunning(event.checked) end},
        },
    }
end

-- The motor of both hinges with the values of the controls, which lets the rotors coast while it is off.
function FastRotation:motor()
    if not self.running then
        return {state = 'off'}
    end
    return {state = 'velocity', targetVelocity = self.speed, maxTorque = FastRotation.maxTorque}
end

function FastRotation:changed()
    for _, half in ipairs(self.halves) do
        half.hinge.motor = self:motor()
        half.rotor.awake = true
    end
    self:setCode(self:source())
end

function FastRotation:setSpeed(value)
    self.speed = value
    self:changed()
end

function FastRotation:setLimit(value)
    self.limit = value
    self.halves[2].rotor.maxAngularSpeed = value
    self:changed()
end

function FastRotation:setRunning(value)
    self.running = value
    self:changed()
end

-- The calls of the rotor on the right with the values of the controls.
function FastRotation:source()
    local motor = self.running and string.format("{state = 'velocity', targetVelocity = %d, maxTorque = %d}", self.speed, FastRotation.maxTorque) or "{state = 'off'}"
    local lines = {
        '-- A body turns no faster than its max angular speed, 47.12 radians a second by default.',
        string.format('local rotor = world:addBody({shape = blade, maxAngularSpeed = %d})', self.limit),
        "local hinge = world:addJoint('hinge', rotor, nil, {point = {0, 3, 0}, axis = {0, 0, 1}, normal = {1, 0, 0}})",
        'hinge.motor = ' .. motor,
    }
    return table.concat(lines, '\n')
end

function FastRotation:fixedUpdate(step)
    for _, half in ipairs(self.halves) do
        half.world:step(step)
    end
end

function FastRotation:update(dt)
    FastRotation.super.update(self, dt)
    local left, right = self.halves[1].rotor.angularVelocity.z, self.halves[2].rotor.angularVelocity.z
    self:status(string.format('The rotor on the left turns at %.0f radians a second, %.1f turns a second. The rotor on the right turns at %.0f radians a second, %.1f turns a second.', left, left / (2 * math.pi), right, right / (2 * math.pi)))
end

function FastRotation:draw()
    self:compare(string.format('The default limit of %.0f radians a second', FastRotation.defaultLimit), string.format('A limit of %d radians a second', self.limit))
end

return FastRotation
