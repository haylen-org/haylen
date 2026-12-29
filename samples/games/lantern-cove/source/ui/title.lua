-- The title over the cove at dusk, with the best voyage so far.
local haylen = require('haylen')
local scene = require('haylen.scene')
local ui = require('haylen.ui')
local window = require('haylen.window')

local Settings = require('scenes.settings')
local preferences = require('systems.preferences')
local widgets = require('ui.widgets')

local Title = haylen.class('Title')

function Title:init(voyage)
    window.setBackLeavesApp(true)
    local buttons = {
        widgets.button('play', 'menu.play', function() voyage:change(voyage.play) end, {sound = 'confirm'}),
        widgets.button('settings', 'menu.settings', function() scene.push(Settings(voyage)) end, {variant = 'default'}),
    }
    if haylen.canQuit() then
        buttons[#buttons + 1] = widgets.button('quit', 'menu.quit', haylen.quit, {variant = 'destructive', sound = 'back'})
    end

    local best = preferences.best()
    self.gui = ui.mount(ui.column{
        padding = 48,
        gap = 28,
        justify = 'center',
        widgets.logo(),
        widgets.caption('story', widgets.text('menu.story')),
        ui.column{width = 520, align = 'center', gap = 24, children = buttons},
        widgets.caption('best', widgets.text('menu.best', {count = best and best.days or 0}), 'button'),
    }, {owner = self})
    self.gui:command('play', 'focus')
    widgets.tellUnsaved()
end

function Title:setVisible(visible)
    self.gui.visible = visible
    if visible then
        window.setBackLeavesApp(true)
    end
end

function Title:close()
    window.setBackLeavesApp(false)
    self.gui:close()
end

return Title
