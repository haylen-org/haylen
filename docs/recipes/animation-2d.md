# 🎞️ An animated sprite and a tween

A figure walks with the frames of a sheet, turns to where it goes and stands still when nothing is pressed. Space makes it hop with a tween. Walk with the arrows, A and D or the left stick.

```lua
local animation2d = require('haylen.animation2d')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')
local tween = require('haylen.tween')

input.loadActions({actions = {
    {name = 'move', type = 'vector', left = {'key:left', 'key:a'}, right = {'key:right', 'key:d'}, bindings = {'stick:left'}},
    {name = 'hop', type = 'button', bindings = {'key:space', 'button:south'}},
}})

local Stage = {}

-- Paints a sheet of four frames of 32 by 32 pixels. A file loads with `assets.texture('sprites/hero.png')`.
function Stage:paintSheet()
    local sheet = graphics.newImage(128, 32)
    for frame, stride in ipairs({0, 4, 0, -4}) do
        local left = (frame - 1) * 32
        sheet:fill('#FFF0C8A0', {left + 11, 2, 10, 9})
        sheet:fill('#FF22262B', {left + 18, 5, 2, 2})
        sheet:fill('#FF4AA3F0', {left + 10, 11, 12, 11})
        sheet:fill('#FF2B4A73', {left + 11 + stride, 22, 4, 10})
        sheet:fill('#FF2B4A73', {left + 17 - stride, 22, 4, 10})
    end
    return graphics.newTexture(sheet, {filter = 'nearest'})
end

function Stage:load()
    local sheet = self:paintSheet()
    self.hero = graphics2d.newSprite(sheet, {x = 960, y = 700, scaleX = 8, scaleY = 8})
    self.animator = animation2d.newSpriteAnimator(self.hero)

    -- The feet stay where the sprite stands, since its pivot is at the bottom of the frame.
    self.animator.pivotY = 1
    self.animator:add('idle', animation2d.fromGrid(sheet, {frameWidth = 32, frameHeight = 32, cells = {1}}))
    self.animator:add('walk', animation2d.fromGrid(sheet, {frameWidth = 32, frameHeight = 32, framesPerSecond = 8}))
    self.animator:play('idle')
end

function Stage:update(dt)
    local direction = input.vector('move')
    self.hero.x = self.hero.x + direction * 400 * dt
    if direction ~= 0 then
        self.hero.flipHorizontal = direction < 0
    end
    self.animator:play(direction ~= 0 and 'walk' or 'idle')
    self.animator:update(dt)

    if input.pressed('hop') and not (self.hop and self.hop.playing) then
        self.hop = tween.to(self.hero, 0.25, {y = 560}, {ease = 'quadOut', loopMode = 'pingPong', repeatCount = 1, owner = self})
    end
end

function Stage:render()
    graphics2d.beginScreen()
    graphics2d.drawRect({0, 700, 1920, 380}, '#6FA352')
    self.hero:draw()
end

scene.push(Stage)
```

- Playing the animation that already plays keeps its time, so the scene may call `play` in every frame.
- The filter `'nearest'` keeps pixel art sharp. A texture that names none takes `'linear'`, for art painted in high definition.

Read more in the [animation guide](../2d/animation.md), the [reference of `haylen.animation2d`](../lua-api/animation2d.md) and the [reference of `haylen.tween`](../lua-api/tween.md).
