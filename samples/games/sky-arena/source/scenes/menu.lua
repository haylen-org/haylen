-- The title screen: the plane of the player and the ways to fly, over a sky where bots fight.
local haylen = require('haylen')
local scene = require('haylen.scene')
local ui = require('haylen.ui')
local window = require('haylen.window')

local Hangar = require('ui.hangar')
local Practice = require('matches.practice')
local Stage = require('view.stage')
local sound = require('systems.sound')
local widgets = require('ui.widgets')

local Menu = {}
Menu.__index = Menu

function Menu.new()
    return setmetatable({last = 'arena'}, Menu)
end

function Menu:load(context)
    context:preloadAsync('game'):await()
    self.demo = Practice.new('squad')
    self.stage = Stage.new(self.demo, {quiet = true, shift = 0.2})
end

function Menu:enter()
    sound.wind()
    window.setBackLeavesApp(true)
    local hangar = Hangar.new()
    self.gui = ui.mount(ui.row{
        padding = 48,
        ui.column{
            width = 760,
            align = 'center',
            gap = 20,
            ui.image{image = 'ui/logo.webp', height = 330, align = 'center'},
            hangar:node(),
            ui.column{width = 620, align = 'center', gap = 16, children = self:buttons()},
        },
    }, {owner = self})
    hangar.gui = self.gui
    self.gui:command(self.last, 'focus')
end

-- The first button flies at once into the arena, where the player meets everyone else.
function Menu:buttons()
    local buttons = {
        self:button('arena', 'menu.fly', function()
            Menu.play('enter')
        end, {sound = 'confirm'}),
        ui.row{gap = 16, self:opener('duel'), self:opener('squad')},
        ui.row{
            gap = 16,
            self:button('training', 'menu.training', function()
                Menu.play('practice')
            end, {variant = 'default', sound = 'confirm'}),
            self:button('settings', 'menu.settings', function()
                scene.push(require('scenes.settings').new(self))
            end, {variant = 'default'}),
        },
    }
    if haylen.canQuit() then
        buttons[#buttons + 1] = self:button('quit', 'menu.quit', haylen.quit, {variant = 'default'})
    end
    return buttons
end

-- A match with friends asks first who invites whom.
function Menu:opener(mode)
    return self:button(mode, 'modes.' .. mode .. '.title', function()
        scene.push(require('scenes.start').new(mode, self))
    end, {})
end

function Menu.play(way)
    scene.push(require('scenes.match').new({mode = 'arena', way = way}), {duration = 0.5, color = '#FF1E1B33'})
end

-- Makes a button that has the focus again once the screen that it opened closes, so a gamepad or a remote goes on from there.
function Menu:button(id, key, action, options)
    options.grow = 1
    return widgets.button(id, key, function()
        self.last = id
        action()
    end, options)
end

-- The screens over the menu are transparent, so it hides its own buttons under them.
function Menu:pause()
    self.gui.visible = false
end

function Menu:resume()
    window.setBackLeavesApp(true)
    self.gui.visible = true
    self.gui:command(self.last, 'focus')
end

-- Moves the fight on, also for the screens that show over it.
function Menu:update(dt)
    self.demo:update(dt, 0)
    self.stage:update(dt)
end

function Menu:render()
    self.stage:draw()
end

return Menu
