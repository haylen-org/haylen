# 🎮 One control map for the keyboard, a gamepad and touch

A ship flies and shoots with the keyboard, a gamepad, a TV remote or two controls on the screen of a phone. The game reads names of actions, never a device.

```lua
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

input.loadActions({actions = {
    {
        name = 'move',
        type = 'vector',
        up = {'key:w', 'key:up', 'button:dpadUp'},
        down = {'key:s', 'key:down', 'button:dpadDown'},
        left = {'key:a', 'key:left', 'button:dpadLeft'},
        right = {'key:d', 'key:right', 'button:dpadRight'},
        bindings = {'stick:left', 'virtualStick:move'},
    },
    {name = 'shoot', type = 'button', bindings = {'key:space', 'button:south', 'axis:rightTrigger+', 'virtual:shoot'}},
}})

local Sky = {x = 960, y = 800, shots = {}}

function Sky:enter()
    -- The controls show only while the person plays with fingers.
    self.gui = ui.mount(ui.row{
        padding = 40,
        ui.touchStick{action = 'move', touchOnly = true, align = 'end'},
        ui.spacer{grow = 1},
        ui.touchButton{action = 'shoot', text = 'A', size = 180, touchOnly = true, align = 'end'},
    }, {owner = self})
end

function Sky:update(dt)
    local dx, dy = input.vector('move')
    self.x = math.max(60, math.min(1860, self.x + dx * 700 * dt))
    self.y = math.max(60, math.min(1020, self.y + dy * 700 * dt))

    if input.pressed('shoot') then
        table.insert(self.shots, {x = self.x, y = self.y - 50})
        input.rumble(1, {low = 0.2, high = 0.5, duration = 0.1})
    end
    for index = #self.shots, 1, -1 do
        local shot = self.shots[index]
        shot.y = shot.y - 1400 * dt
        if shot.y < 0 then
            table.remove(self.shots, index)
        end
    end
end

function Sky:render()
    graphics2d.beginScreen()
    for _, shot in ipairs(self.shots) do
        graphics2d.drawRect({shot.x - 5, shot.y - 20, 10, 40}, '#F2D23A')
    end
    graphics2d.drawPolygon({{self.x, self.y - 50}, {self.x + 40, self.y + 40}, {self.x - 40, self.y + 40}}, '#4AA3F0')
end

scene.push(Sky)
```

- Gamepad buttons have names by their place, so `button:south` is the bottom one on every gamepad.
- The names after `virtual:` and `virtualStick:` are the `action` of the touch controls.

Read more in the [input guide](../input/input.md) and the [names of the bindings](../lua-api/input.md#bindings).
