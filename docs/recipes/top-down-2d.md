# 🏹 A hero seen from above who shoots

A hero walks in every direction and shoots at enemies that come closer. Walk with WASD or the left stick, aim with the mouse and shoot with a click. Space and the bottom button of a gamepad shoot the way the hero walks.

```lua
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local m = require('haylen.math')
local scene = require('haylen.scene')
local timer = require('haylen.timer')

input.loadActions({actions = {
    {name = 'move', type = 'vector', up = {'key:w'}, down = {'key:s'}, left = {'key:a'}, right = {'key:d'}, bindings = {'stick:left'}},
    {name = 'shoot', type = 'button', bindings = {'key:space', 'button:south'}},
}})

local Arena = {}

function Arena:enter()
    self.hero, self.aim = m.vec2(960, 540), m.vec2(1, 0)
    self.shots, self.enemies, self.score = {}, {}, 0

    -- The timer belongs to the scene, so it ends with it.
    timer.every(1, function()
        local angle = math.random() * m.tau
        self.enemies[#self.enemies + 1] = self.hero + m.vec2(math.cos(angle), math.sin(angle)) * 900
    end, {owner = self})
end

function Arena:shoot(direction)
    self.shots[#self.shots + 1] = {position = self.hero, velocity = direction * 1100, life = 1.2}
end

function Arena:update(dt)
    local move = m.vec2(input.vector('move'))
    self.hero = self.hero + move * 420 * dt
    if move:length() > 0.1 then
        self.aim = move:normalized()
    end

    if input.mousePressed('left') then
        local target = m.vec2(input.mousePosition()) - self.hero
        self:shoot(target:length() > 1 and target:normalized() or self.aim)
    elseif input.pressed('shoot') then
        self:shoot(self.aim)
    end

    for index, enemy in ipairs(self.enemies) do
        local way = self.hero - enemy
        self.enemies[index] = enemy + way:normalized() * 160 * dt
    end

    -- A list that loses items is walked from its end.
    for index = #self.shots, 1, -1 do
        local shot = self.shots[index]
        shot.position, shot.life = shot.position + shot.velocity * dt, shot.life - dt
        if shot.life <= 0 or self:hit(shot.position) then
            table.remove(self.shots, index)
        end
    end
end

function Arena:hit(position)
    for index = #self.enemies, 1, -1 do
        if (self.enemies[index] - position):length() < 44 then
            table.remove(self.enemies, index)
            self.score = self.score + 1
            return true
        end
    end
    return false
end

function Arena:render()
    graphics2d.beginScreen()
    for _, enemy in ipairs(self.enemies) do
        graphics2d.drawCircle(enemy.x, enemy.y, 32, '#D8432F')
    end
    for _, shot in ipairs(self.shots) do
        graphics2d.drawCircle(shot.position.x, shot.position.y, 10, '#F2D23A')
    end
    graphics2d.drawCircle(self.hero.x, self.hero.y, 36, '#4AA3F0')
    graphics2d.drawText(nil, 'Score ' .. self.score, 60, 60, {size = 48})
end

scene.push(Arena)
```

- The functions `input.vector` and `input.mousePosition` return two numbers, which `m.vec2` turns into a vector.
- Add walls and bodies with [physics](physics-2d.md), and controls for phones with [touch controls](gamepad-and-touch.md).

Read more in the [input guide](../input/input.md) and the [reference of `haylen.timer`](../lua-api/timer.md).
