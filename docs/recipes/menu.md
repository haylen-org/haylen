# 📋 A title screen, a game and a pause menu

Three scenes make the flow of most games: a title with buttons, a game that counts clicks, and a pause menu over the game. Every button works with the mouse, a finger, the keyboard and a gamepad. Escape, P or the menu button of a gamepad pauses.

```lua
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

input.loadActions({actions = {{name = 'pause', type = 'button', bindings = {'key:escape', 'key:p', 'button:start'}}}})

local Title, Game, Pause = {}, {}, {}
local fade = {duration = 0.4, effect = 'fade'}

-- Makes a scene whose methods come from its class, so every push shows a new one.
function Game.new()
    return setmetatable({score = 0}, {__index = Game})
end

function Title:enter()
    self.gui = ui.mount(ui.column{
        justify = 'center',
        gap = 24,
        ui.label{text = 'Star Catcher', font = 'title', align = 'center'},
        ui.button{id = 'play', text = 'Play', variant = 'primary', width = 420, align = 'center', onClick = function()
            scene.replace(Game.new(), fade)
        end},
        ui.button{text = 'Quit', width = 420, align = 'center', onClick = function()
            haylen.quit()
        end},
    }, {owner = self})

    -- The focus lets a keyboard or a gamepad press the button at once.
    self.gui:command('play', 'focus')
end

function Game:update(dt)
    if input.pressed('pause') then
        scene.push(Pause)
    elseif input.mousePressed('left') then
        self.score = self.score + 1
    end
end

function Game:render()
    graphics2d.beginScreen()
    graphics2d.drawText(nil, 'Clicks: ' .. self.score, 960, 540, {size = 96, anchor = {0.5, 0.5}})
end

-- The game stays on the screen under the menu, and the menu runs while the game is paused.
Pause.transparent = true
Pause.processMode = 'whenPaused'

function Pause:enter()
    haylen.setPaused(true)
    self.gui = ui.mount(ui.column{
        justify = 'center',
        ui.panel{
            width = 560,
            align = 'center',
            gap = 24,
            ui.label{text = 'Paused', font = 'title', align = 'center'},
            ui.button{id = 'resume', text = 'Resume', variant = 'primary', onClick = function()
                scene.pop()
            end},
            ui.button{text = 'Back to the title', onClick = function()
                scene.pop()
                scene.replace(Title, fade)
            end},
        },
    }, {owner = self})
    self.gui:command('resume', 'focus')
end

function Pause:exit()
    haylen.setPaused(false)
end

scene.push(Title)
```

- The option `owner = self` closes a GUI with its scene, so no scene closes it by hand.
- In a real app each scene lives in a file of its own, such as `source/scenes/title.lua`, and `require('scenes.title')` loads it.

Read more in the [UI guide](../ui/ui.md), the [navigation guide](../ui/navigation.md) and the [reference of `haylen.scene`](../lua-api/scene.md).
