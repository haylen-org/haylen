# ✨ Fire, and a burst where you click, in 2D

A fire burns in the middle of the screen, and a click or a tap throws sparks that fall.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local particles2d = require('haylen.particles2d')
local scene = require('haylen.scene')

local Night = {}

function Night:load()
    -- A soft white dot, painted in code. A file loads with `assets.texture('effects/dot.png')`.
    local dot = graphics.newImage(64, 64)
    dot:fillGradient({kind = 'radial', stops = {{0, '#FFFFFFFF'}, {1, '#00FFFFFF'}}})
    local texture = graphics.newTexture(dot, {filter = 'linear'})

    self.fire = particles2d.newEmitter({
        texture = texture,
        rate = 90,
        lifetime = {0.6, 1.2},
        speed = {120, 260},
        spread = 0.5,
        startSize = {70, 110},
        endSize = 10,
        colors = {'#FFFFD24D', '#C0FF6A1A', '#00401008'},
        blend = 'additive',
    })
    self.fire.position = {960, 800}

    self.sparks = particles2d.newEmitter({
        texture = texture,
        rate = 0,
        lifetime = {0.4, 0.9},
        speed = {200, 700},
        spread = math.pi * 2,
        gravity = {0, 1400},
        startSize = {10, 22},
        endSize = 2,
        colors = {'#FFFFFFFF', '#FF6AC8FF', '#004080FF'},
        blend = 'additive',
        maxParticles = 1000,
    })
end

function Night:update(dt)
    if input.mousePressed('left') then
        local x, y = input.mousePosition()
        self.sparks.position = {x, y}
        self.sparks:burst(60)
    end
    self.fire:update(dt)
    self.sparks:update(dt)
end

function Night:render()
    graphics2d.beginScreen()
    self.fire:draw()
    self.sparks:draw()
end

scene.push(Night)
```

- The scene updates and draws each emitter itself, inside an open canvas.
- An alpha of `00` in the last color lets each particle fade away. A color with eight digits is `#AARRGGBB`, with the alpha first.

Read more in the [particles guide](../2d/particles.md) and the [reference of `haylen.particles2d`](../lua-api/particles2d.md#emitter-options).
