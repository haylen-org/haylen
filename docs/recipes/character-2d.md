# 🏃 A character that runs and jumps

A hero runs, jumps, climbs a slope and passes up through a thin platform. Move with the arrows, A and D or the left stick, and jump with Space or the bottom button of a gamepad.

```lua
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')

input.loadActions({actions = {
    {name = 'move', type = 'vector', left = {'key:left', 'key:a'}, right = {'key:right', 'key:d'}, bindings = {'stick:left'}},
    {name = 'jump', type = 'button', bindings = {'key:space', 'button:south'}, buffer = 0.12},
}})

local Level = {}

function Level:load()
    self.world = physics2d.world(scene.world(self), {interpolate = true})
    self.ground = {{-900, 300}, {200, 300}, {500, 150}, {900, 150}}
    self.world:addBody({type = 'static', shape = physics2d.newChain(self.ground)})

    -- A one-way platform holds the hero from above and lets it through from below.
    self.world:addBody({type = 'static', position = {-300, 150}, shape = physics2d.newBox({260, 12}), oneWay = {0, -1}})

    -- The capsule stands above its origin, so the position of the hero is at its feet.
    self.hero = self.world:addCharacter({shape = physics2d.newCapsule({0, -60}, {0, -20}, 20), position = {-700, 280}, stepHeight = 16})
    self.velocity = {x = 0, y = 0}
    self.camera = graphics2d.newCamera()
end

function Level:fixedUpdate(step)
    local direction = input.vector('move')
    local fall = self.velocity.y + 1800 * step
    if self.hero.onGround and input.consumePress('jump') then
        fall = -850
    end

    -- A move slides along what it hits, and a clip stops the fall on the floor.
    self.velocity = self.hero:clip({direction * 380, fall})
    self.hero:move(self.velocity * step)
    self.velocity = self.hero:clip(self.velocity)
    self.world:step(step)
end

function Level:render()
    graphics2d.beginWorld(self.camera)
    graphics2d.drawPolyline(self.ground, 8, '#6FA352')
    graphics2d.drawRect({-430, 144, 260, 12}, '#8A6A4A')
    local feet = self.hero.body:renderTransform()
    graphics2d.drawRect({feet.x - 20, feet.y - 80, 40, 80}, self.hero.onGround and '#4AA3F0' or '#F2B23A')
end

scene.push(Level)
```

- The option `buffer` of the action keeps a press for a moment, so a jump pressed just before landing still counts.
- Physics runs in `fixedUpdate`, where `input.consumePress` gives each press to one step alone.
- The option `interpolate` of the world and `body:renderTransform` draw the hero smoothly on a display of any rate.
- Show a picture in place of the rectangle with [an animated sprite](animation-2d.md), and follow the hero with [a camera](camera-2d.md).

Read more in the [physics guide](../2d/physics.md#characters-on-slopes-and-steps) and the [reference of `Character2D`](../lua-api/physics2d.md#character2d).
