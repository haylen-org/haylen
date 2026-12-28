# 🔦 Lights and shadows at night in 2D

A torch follows the mouse in a dark room, a lamp flickers in a corner, and the crates cast shadows.

```lua
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local lighting2d = require('haylen.lighting2d')
local scene = require('haylen.scene')

local Cellar = {}

function Cellar:load()
    self.camera = graphics2d.newCamera()
    self.torch = lighting2d.newLight({radius = 700, color = '#FFFFE0B0', intensity = 1.4, castsShadows = true, shadowFilter = 'pcf5'})
    self.lamp = lighting2d.newLight({x = -700, y = -350, radius = 500, color = '#FF6AA0FF', castsShadows = true, shadowFilter = 'pcf5'})

    self.crates, self.occluders = {{-350, -100}, {150, 120}, {450, -220}}, {}
    for index, place in ipairs(self.crates) do
        self.occluders[index] = lighting2d.newOccluder({points = {{-60, -60}, {60, -60}, {60, 60}, {-60, 60}}, position = place, cull = 'counterClockwise'})
    end
end

function Cellar:update(dt)
    local x, y = self.camera:screenToWorld(input.mousePosition())
    self.torch.position = {x, y}
    self.lamp.intensity = lighting2d.flicker(haylen.elapsed())
end

function Cellar:render()
    -- The option `ambientLight` makes the canvas lit. It is the light where no lamp shines.
    graphics2d.beginWorld(self.camera, {ambientLight = '#FF141824'})
    graphics2d.drawRect({-960, -540, 1920, 1080}, '#8A7A66')
    for _, place in ipairs(self.crates) do
        graphics2d.drawRect({place[1] - 60, place[2] - 60, 120, 120}, '#D89A4A')
    end

    for _, occluder in ipairs(self.occluders) do
        graphics2d.drawOccluder(occluder)
    end
    graphics2d.drawLight(self.torch)
    graphics2d.drawLight(self.lamp)

    -- The screen canvas has no ambient light, so its text stays bright.
    graphics2d.beginScreen()
    graphics2d.drawText(nil, 'Move the mouse', 60, 60, {size = 40})
end

scene.push(Cellar)
```

- Lights and occluders draw inside the lit canvas, in every frame.
- A light multiplies the colors under it, so a black floor stays black in any light.

Read more in the [lighting guide](../2d/lighting.md) and the [reference of `haylen.lighting2d`](../lua-api/lighting2d.md).
