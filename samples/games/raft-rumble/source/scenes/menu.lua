-- The title screen: the rider of the player and the three modes, over a raft where bots play.
local haylen = require('haylen')
local scene = require('haylen.scene')
local ui = require('haylen.ui')
local window = require('haylen.window')

local Practice = require('matches.practice')
local SkinPicker = require('ui.skin-picker')
local Stage = require('view.stage')
local sound = require('systems.sound')
local widgets = require('ui.widgets')

local Menu = {modes = {'duel', 'party', 'arena'}}
Menu.__index = Menu

function Menu.new()
    return setmetatable({}, Menu)
end

function Menu:load(context)
    context:preloadAsync('game'):await()
    self.demo = Practice.new('party')
    self.stage = Stage.new(self.demo, {quiet = true, shift = 0.2})
end

function Menu:enter()
    sound.sea()
    window.setBackLeavesApp(true)
    local picker = SkinPicker.new()
    local buttons = {}
    for index, mode in ipairs(Menu.modes) do
        buttons[index] = widgets.button(mode, 'modes.' .. mode .. '.title', function()
            scene.push(require('scenes.start').new(mode, self))
        end)
    end

    local others = {widgets.button('settings', 'menu.settings', function()
        scene.push(require('scenes.settings').new(self))
    end, {variant = 'default', grow = 1})}
    if haylen.canQuit() then
        others[2] = widgets.button('quit', 'menu.quit', haylen.quit, {variant = 'default', grow = 1})
    end

    self.gui = ui.mount(ui.row{
        padding = 56,
        ui.column{
            width = 760,
            align = 'center',
            gap = 26,
            widgets.banner('logo', widgets.text('title'), 'focus'),
            picker:node(),
            ui.column{width = 560, align = 'center', gap = 18, children = buttons},
            ui.row{width = 560, align = 'center', gap = 18, children = others},
        },
    }, {owner = self})
    picker.gui = self.gui
    self.gui:command('duel', 'focus')
end

-- The screens over the menu are transparent, so it hides its own buttons under them.
function Menu:pause()
    self.gui.visible = false
end

function Menu:resume()
    window.setBackLeavesApp(true)
    self.gui.visible = true
end

-- Moves the raft on, also for the screens that show over it.
function Menu:update(dt)
    self.demo:update(dt, 0)
    self.stage:update(dt)
end

function Menu:render()
    self.stage:draw()
end

return Menu
