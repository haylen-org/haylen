# 🎥 A camera that follows, zooms and shakes in 2D

A camera follows a player over a large map, stops at the edges of the map, zooms with the wheel and shakes when Space is pressed. Move with WASD or the left stick.

```lua
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

input.loadActions({actions = {
    {name = 'move', type = 'vector', up = {'key:w'}, down = {'key:s'}, left = {'key:a'}, right = {'key:d'}, bindings = {'stick:left'}},
    {name = 'shake', type = 'button', bindings = {'key:space', 'button:south'}},
}})

local Map = {width = 4000, height = 3000}

function Map:enter()
    self.x, self.y = 2000, 1500
    self.camera = graphics2d.newCamera()
    self.camera.limits = {0, 0, self.width, self.height}
    self.camera.minZoom, self.camera.maxZoom = 0.5, 3
    self.rig = graphics2d.newCameraRig('follow', self.camera, {smoothing = 'position', smoothingSpeed = 6, deadZone = {120, 80}})
    self.rig:snapTo(self.x, self.y)
end

function Map:update(dt)
    local dx, dy = input.vector('move')
    self.x = math.max(0, math.min(self.width, self.x + dx * 600 * dt))
    self.y = math.max(0, math.min(self.height, self.y + dy * 600 * dt))

    local _, scroll = input.mouseScroll()
    if scroll ~= 0 then
        self.camera:zoomAt(1 + scroll * 0.1, input.mousePosition())
    end
    if input.pressed('shake') then
        self.camera:addTrauma(0.6)
    end

    self.rig:update(self.x, self.y, dt)
    self.camera:update(dt)
end

function Map:render()
    -- What moves with the camera draws in the world canvas.
    graphics2d.beginWorld(self.camera)
    for x = 0, self.width - 1, 200 do
        for y = 0, self.height - 1, 200 do
            graphics2d.drawRect({x + 4, y + 4, 192, 192}, (x + y) % 400 == 0 and '#33553A' or '#2B4A33')
        end
    end
    graphics2d.drawCircle(self.x, self.y, 40, '#F2B23A')

    -- What stays in place draws in the screen canvas.
    graphics2d.beginScreen()
    graphics2d.drawText(nil, string.format('Position %.0f, %.0f', self.x, self.y), 60, 60, {size = 40})
end

scene.push(Map)
```

- A click gives a point of the screen. The method `camera:screenToWorld(x, y)` turns it into a point of the world.
- The method `camera:update` advances the shake, so call it in every frame.

Read more in the [2D graphics guide](../2d/graphics.md#cameras-and-parallax) and the [reference of `Camera2D`](../lua-api/graphics2d.md#camera2d).
