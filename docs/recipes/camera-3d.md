# 🛰️ A camera that orbits, and a view of a place in 3D

A camera turns around a row of shapes with a drag, comes closer with the wheel or a pinch, and a click on a shape moves the camera to it.

```lua
local graphics3d = require('haylen.graphics3d')
local input = require('haylen.input')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')
local scene = require('haylen.scene')

local Gallery = {}

function Gallery:load()
    self.view = graphics3d.renderWorld(scene.world(self))
    self.view.environment = lighting3d.newEnvironment({sky = 'atmosphere'})
    self.view:addLight({type = 'directional', intensity = 10, direction = m.vec3(0.3, -0.6, -0.7), castsShadows = true})

    local floor = graphics3d.newMesh(graphics3d.primitives.plane({size = m.vec2(30, 30)}))
    self.view:add({mesh = floor, materials = {graphics3d.newMaterial({baseColor = '#C9B28A', roughness = 0.9})}})

    local shapes = {
        graphics3d.primitives.box({size = m.vec3(1.4, 1.4, 1.4)}),
        graphics3d.primitives.sphere({radius = 0.8}),
        graphics3d.primitives.cylinder({topRadius = 0.6, bottomRadius = 0.6, height = 1.6}),
        graphics3d.primitives.cylinder({topRadius = 0, bottomRadius = 0.8, height = 1.6}),
    }
    for index, data in ipairs(shapes) do
        local material = graphics3d.newMaterial({baseColor = m.fromHsv(m.tau * index / #shapes, 0.6, 0.9), roughness = 0.4})
        self.view:add({mesh = graphics3d.newMesh(data, {pickable = true}), materials = {material}, transform = m.compose({index * 3 - 7.5, 0.8, 0})})
    end

    self.camera = graphics3d.newCamera({position = m.vec3(0, 5, 12), target = m.vec3(0, 0.8, 0), clear = 'environment'})
    self.orbit = graphics3d.newOrbitControl(self.camera, {target = m.vec3(0, 0.8, 0), minDistance = 3, maxDistance = 25, maxPitch = -0.05})
end

function Gallery:update(dt)
    if input.mousePressed('left') then
        self.pressX, self.pressY = input.mousePosition()
    elseif input.mouseReleased('left') and self.pressX then
        -- A press that hardly moved is a click, and any other one turned the camera.
        local x, y = input.mousePosition()
        if math.abs(x - self.pressX) + math.abs(y - self.pressY) < 8 then
            local hit = self.view:raycast(self.camera:ray(x, y))
            if hit then
                self.orbit.target = m.vec3(hit.point.x, 0.8, hit.point.z)
                self.orbit.distance = 6
            end
        end
    end
    self.orbit:update(dt)
end

function Gallery:render()
    graphics3d.render(self.view, self.camera)
end

scene.push(Gallery)
```

- The method `camera:ray(x, y)` gives the ray under a point of the screen, which the render world and the physics world take.
- Other controls fly, walk in the first person and follow a target, as `graphics3d.newFlyControl` and `graphics3d.newFollowControl` do.

Read more in the [camera guide](../3d/cameras.md) and the [reference of the camera controls](../lua-api/graphics3d.md#cameracontrol3d).
