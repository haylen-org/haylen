# 🏎️ A car in 3D

A car with springs, a gearbox and four wheels drives around a field of boxes, and the camera follows it. Drive with W and S, the arrows or the triggers, steer with A and D or the left stick, and pull the hand brake with Space.

```lua
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local input = require('haylen.input')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local physics3d = require('haylen.physics3d')
local scene = require('haylen.scene')

input.loadActions({actions = {
    {name = 'throttle', type = 'axis', positive = {'key:w', 'key:up', 'axis:rightTrigger+'}, negative = {'key:s', 'key:down', 'axis:leftTrigger+'}},
    {name = 'steer', type = 'axis', positive = {'key:d', 'key:right', 'axis:leftX+'}, negative = {'key:a', 'key:left', 'axis:leftX-'}},
    {name = 'handBrake', type = 'button', bindings = {'key:space', 'button:south'}},
}})

local Field = {}

-- Shows a mesh of one color on a node.
function Field:paint(node, data, color)
    local material = graphics3d.newMaterial({baseColor = color, roughness = 0.6})
    graphics3d.setMesh(node:addComponent('mesh3d'), graphics3d.newMesh(data), {material})
end

function Field:addBox(position, size, color, type)
    local node = self.tree:add({position = position})
    self:paint(node, graphics3d.primitives.box({size = size}), color)
    node:addComponent('body3d', {type = type, shape = 'box', size = size})
end

function Field:addCar()
    self.car = self.tree:add({name = 'car', position = m.vec3(0, 1, 0)})
    local chassis = self.car:addComponent('vehicle3d', {size = m.vec3(1.8, 0.6, 4), mass = 1300})
    self:paint(self.car:add({}), graphics3d.primitives.box({size = m.vec3(1.8, 0.6, 4)}), '#D8432F')
    self:paint(self.car:add({position = m.vec3(0, 0.55, 0.3)}), graphics3d.primitives.box({size = m.vec3(1.5, 0.5, 2)}), '#F0D8D0')

    -- The front of the car is its negative z side. A wheel is a child node, and its own child shows it.
    for _, place in ipairs({{-0.95, -1.4}, {0.95, -1.4}, {-0.95, 1.4}, {0.95, 1.4}}) do
        local front = place[2] < 0
        local wheel = self.car:add({position = m.vec3(place[1], -0.3, place[2])})
        wheel:addComponent('vehicleWheel3d', {radius = 0.4, driven = not front, maxSteerAngle = front and 0.5 or 0})
        local tire = wheel:add({}):add({rotation = m.fromAxisAngle(m.forward(), math.pi / 2)})
        self:paint(tire, graphics3d.primitives.cylinder({topRadius = 0.4, bottomRadius = 0.4, height = 0.3}), '#22262B')
    end
    self.vehicle = physics3d.vehicle(chassis)
end

function Field:load()
    self.physics = physics3d.world(scene.world(self), {interpolate = true})
    self.tree = nodes3d.tree(scene.world(self))
    self:addBox(m.vec3(0, -0.5, 0), m.vec3(200, 1, 200), '#6FA352', 'static')
    for index = 1, 12 do
        local angle = index / 12 * m.tau
        self:addBox(m.vec3(math.cos(angle) * 25, 0.6, math.sin(angle) * 25), m.vec3(1.2, 1.2, 1.2), '#D89A4A', 'dynamic')
    end
    self:addCar()

    self.view = graphics3d.renderWorld(scene.world(self))
    self.view.environment = lighting3d.newEnvironment({sky = 'atmosphere'})
    self.view:addLight({type = 'directional', intensity = 10, direction = m.vec3(0.3, -0.6, -0.7), castsShadows = true})
    self.camera = graphics3d.newCamera({position = m.vec3(0, 4, 9), target = m.vec3(0, 1, 0), clear = 'environment'})
end

function Field:fixedUpdate(seconds)
    self.vehicle.forward = input.value('throttle')
    self.vehicle.right = input.value('steer')
    self.vehicle.handBrake = input.down('handBrake') and 1 or 0
    self.physics:step(seconds)
end

function Field:lateUpdate(dt)
    -- The camera eases to a place behind the car.
    local place = self.car.worldPosition
    local back = self.car:toWorld(m.vec3(0, 0, 1)) - place
    local goal = place + m.vec3(back.x, 0, back.z):normalized() * 9 + m.vec3(0, 3.5, 0)
    self.camera.position = self.camera.position + (goal - self.camera.position) * (1 - math.exp(-4 * dt))
    self.camera:lookAt(place + m.vec3(0, 1, 0))
end

function Field:render()
    graphics3d.render(self.view, self.camera)

    -- The canvases of 2D draw over the view of 3D.
    graphics2d.beginScreen()
    local speed = self.vehicle.body and self.vehicle.body.linearVelocity:length() or 0
    graphics2d.drawText(nil, string.format('%.0f km/h', speed * 3.6), 60, 60, {size = 56})
end

scene.push(Field)
```

- Everything is in meters, kilograms and seconds. A car of the size of a toy drives like a toy.
- The physics moves the car and its wheels, so no code copies a position.

Read more in the [physics guide](../3d/physics.md#vehicles-made-of-nodes) and the [reference of `Vehicle3D`](../lua-api/physics3d.md#vehicle3d).
