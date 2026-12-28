# 🎆 A campfire and fireworks in 3D

Fire and smoke rise from a campfire that lights the ground around it, and Space or a click throws a burst of sparks that fall.

```lua
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local input = require('haylen.input')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')
local particles3d = require('haylen.particles3d')
local scene = require('haylen.scene')

input.loadActions({actions = {{name = 'burst', type = 'button', bindings = {'key:space', 'mouse:left', 'button:south'}}}})

local Camp = {}

function Camp:load()
    self.view = graphics3d.renderWorld(scene.world(self))
    self.view.environment = lighting3d.newEnvironment({sky = 'gradient', gradient = {zenithColor = '#0B1024', horizonColor = '#1B2238', groundColor = '#0B1024'}})
    local ground = graphics3d.newMesh(graphics3d.primitives.plane({size = m.vec2(40, 40)}))
    self.view:add({mesh = ground, materials = {graphics3d.newMaterial({baseColor = '#6FA352', roughness = 1})}})
    self.glow = self.view:addLight({type = 'point', color = '#FFB060', intensity = 60, range = 12, position = m.vec3(0, 1, 0)})

    -- A soft white dot, painted in code. A file loads with `assets.texture('effects/dot.png')`.
    local dot = graphics.newImage(64, 64)
    dot:fillGradient({kind = 'radial', stops = {{0, '#FFFFFFFF'}, {1, '#00FFFFFF'}}})
    local texture = graphics.newTexture(dot, {filter = 'linear'})

    self.noise = m.noise2d(1)
    self.fire = particles3d.newEmitter({
        texture = texture,
        rate = 80,
        lifetime = {0.5, 1.1},
        speed = {1, 2.2},
        spread = 0.35,
        shape = 'sphere',
        shapeSize = {0.25, 0.25, 0.25},
        startSize = {0.4, 0.7},
        endSize = 0.05,
        colors = {'#FFFFD24D', '#C0FF6A1A', '#00401008'},
        blend = 'additive',
    })
    self.sparks = particles3d.newEmitter({
        texture = texture,
        rate = 0,
        lifetime = {0.8, 1.6},
        speed = {3, 9},
        spread = math.pi,
        gravity = {0, -9.81, 0},
        startSize = 0.12,
        endSize = 0.02,
        colors = {'#FFFFFFFF', '#FF6AC8FF', '#004080FF'},
        blend = 'additive',
        maxParticles = 2000,
    })
    self.fire.position = {0, 0.2, 0}
    self.view:add(self.fire)
    self.view:add(self.sparks)

    self.camera = graphics3d.newCamera({position = m.vec3(0, 3, 9), target = m.vec3(0, 1.5, 0), clear = 'environment'})
end

function Camp:update(dt)
    if input.pressed('burst') then
        self.sparks.position = {math.random() * 6 - 3, 3 + math.random() * 2, 0}
        self.sparks:burst(150)
    end
    self.glow.intensity = 50 + 15 * self.noise:perlin(haylen.elapsed() * 4, 0)
    self.fire:update(dt)
    self.sparks:update(dt)
end

function Camp:render()
    graphics3d.render(self.view, self.camera)
end

scene.push(Camp)
```

- The render world draws the emitters that it holds, and the scene updates them.
- Sizes are in meters, speeds in meters per second and `gravity` points down with a negative `y`.

Read more in the [particles guide](../3d/particles.md) and the [reference of `haylen.particles3d`](../lua-api/particles3d.md#emitter-options).
