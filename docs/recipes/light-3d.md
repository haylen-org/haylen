# 💡 A sun, a lamp and a spot in 3D

A room of shapes stands in the light of the evening. The keys 1, 2 and 3 turn the sun, the lamp and the spot on and off, and a drag turns the camera.

```lua
local graphics3d = require('haylen.graphics3d')
local input = require('haylen.input')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')
local scene = require('haylen.scene')

local Studio = {}

function Studio:load()
    self.view = graphics3d.renderWorld(scene.world(self))

    -- The environment gives the light of the sky, which reaches every surface.
    self.view.environment = lighting3d.newEnvironment({sky = 'atmosphere', intensity = 0.3})

    local floor = graphics3d.newMesh(graphics3d.primitives.plane({size = m.vec2(20, 20)}))
    self.view:add({mesh = floor, materials = {graphics3d.newMaterial({baseColor = '#B0A08A', roughness = 0.8})}})
    local ball = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 0.7}))
    for index = 0, 4 do
        local material = graphics3d.newMaterial({baseColor = '#E8E8E8', metallic = 1, roughness = index / 4})
        self.view:add({mesh = ball, materials = {material}, transform = m.compose({index * 1.8 - 3.6, 0.7, 0})})
    end

    self.lights = {
        self.view:addLight({type = 'directional', color = '#FFD8B0', intensity = 5, direction = m.vec3(0.6, -0.35, -0.7), castsShadows = true}),
        self.view:addLight({type = 'point', color = '#6AA0FF', intensity = 60, range = 10, position = m.vec3(-3, 2.5, 2), castsShadows = true}),
        self.view:addLight({type = 'spot', color = '#FF9A6A', intensity = 200, range = 14, position = m.vec3(4, 5, 3), direction = m.vec3(-0.5, -1, -0.5), innerConeAngle = 0.2, outerConeAngle = 0.4, castsShadows = true}),
    }

    self.camera = graphics3d.newCamera({position = m.vec3(0, 4, 9), target = m.vec3(0, 0.7, 0), clear = 'environment'})
    self.orbit = graphics3d.newOrbitControl(self.camera, {target = m.vec3(0, 0.7, 0), maxPitch = -0.05})
end

function Studio:update(dt)
    for index, light in ipairs(self.lights) do
        if input.keyPressed('digit' .. index) then
            light.visible = not light.visible
        end
    end
    self.orbit:update(dt)
end

function Studio:render()
    graphics3d.render(self.view, self.camera)
end

scene.push(Studio)
```

- A world without a light and without an environment draws lit surfaces black.
- The `direction` of a light is the way its light goes, so the light of a sun points down.
- The `intensity` of a sun is in lux, and that of a lamp and a spot in candela, which take larger numbers for things that are far.

Read more in the [lighting guide](../3d/lighting.md), the [environment guide](../3d/environment.md) and the [reference of the lights](../lua-api/graphics3d.md#worldaddlightoptions).
