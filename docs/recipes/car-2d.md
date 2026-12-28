# 🚗 A car on hills, seen from the side

A car with springs drives over hills, and a camera follows it. Drive with the arrows, A and D or the triggers of a gamepad, and brake with Space or the bottom button.

```lua
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local m = require('haylen.math')
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')

input.loadActions({actions = {
    {name = 'drive', type = 'axis', positive = {'key:right', 'key:d', 'axis:rightTrigger+'}, negative = {'key:left', 'key:a', 'axis:leftTrigger+'}},
    {name = 'brake', type = 'button', bindings = {'key:space', 'button:south'}},
}})

local Road = {}

function Road:load()
    self.world = physics2d.world(scene.world(self), {interpolate = true})
    self.hills = {}
    for index = 0, 300 do
        local x = index * 60 - 600
        self.hills[#self.hills + 1] = {x, 300 + math.sin(x * 0.004) * 60 + math.sin(x * 0.0017) * 110}
    end
    self.world:addBody({type = 'static', shape = physics2d.newChain(self.hills), friction = 0.9})

    self.car = self.world:addVehicle({position = {0, 60}, drive = 'all', acceleration = 800, topSpeed = 1300})
    self.camera = graphics2d.newCamera()
    self.rig = graphics2d.newCameraRig('follow', self.camera, {smoothing = 'position', smoothingSpeed = 6, lookAheadTime = 0.3})
end

function Road:fixedUpdate(step)
    self.car.forward = input.value('drive')
    self.car.brake = input.down('brake') and 1 or 0
    self.world:step(step)
end

function Road:lateUpdate(dt)
    local place = self.car.body:renderTransform()
    self.rig:update(place.x, place.y, dt)
end

function Road:render()
    graphics2d.beginWorld(self.camera)
    graphics2d.drawPolyline(self.hills, 10, '#6FA352')

    local place, rotation = self.car.body:renderTransform()
    graphics2d.pushTransform(m.transform2d({x = place.x, y = place.y, rotation = rotation}))
    graphics2d.drawRect({-60, -15, 120, 30}, '#D8432F')
    graphics2d.drawRect({-30, -40, 55, 26}, '#F0A090')
    graphics2d.popTransform()

    for _, wheel in ipairs({self.car.rearWheel, self.car.frontWheel}) do
        local center, turn = wheel:renderTransform()
        graphics2d.drawCircle(center.x, center.y, 16, '#22262B')
        graphics2d.drawLine(center.x, center.y, center.x + math.cos(turn) * 14, center.y + math.sin(turn) * 14, 4, '#C9CED6')
    end

    graphics2d.beginScreen()
    graphics2d.drawText(nil, string.format('Speed %.0f', self.car.speed), 60, 60, {size = 48})
end

scene.push(Road)
```

- The option `interpolate` of the world and `body:renderTransform` draw the car smoothly on a display of any rate.
- A car seen from above is `world:addTopDownVehicle`, in a world with the option `gravity = {0, 0}`.

Read more in the [physics guide](../2d/physics.md#vehicles-that-flip) and the [reference of `Vehicle2D`](../lua-api/physics2d.md#vehicle2d).
