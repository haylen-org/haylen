-- The title over the roofs of the city, with the way back into the saved game.
local haylen = require('haylen')
local scene = require('haylen.scene')
local ui = require('haylen.ui')
local window = require('haylen.window')

local Saves = require('systems.saves')
local Settings = require('scenes.settings')
local config = require('config')
local widgets = require('ui.widgets')

local Title = haylen.class('Title')

function Title:init(streets)
    window.setBackLeavesApp(true)
    local saved = Saves.exists()
    local buttons = {widgets.button('play', saved and 'menu.continue' or 'menu.play', function() streets:change(streets.play) end, {sound = 'confirm'})}
    if saved then
        buttons[#buttons + 1] = widgets.button('fresh', 'menu.fresh', function() self:askFresh(streets) end, {variant = 'default'})
    end
    buttons[#buttons + 1] = widgets.button('settings', 'menu.settings', function() scene.push(Settings(streets)) end, {variant = 'default'})
    if haylen.canQuit() then
        buttons[#buttons + 1] = widgets.button('quit', 'menu.quit', haylen.quit, {variant = 'destructive', sound = 'back'})
    end

    self.gui = ui.mount(ui.column{
        padding = 48,
        gap = 26,
        justify = 'center',
        widgets.logo(),
        widgets.caption('story', widgets.text('menu.story')),
        ui.column{width = 520, align = 'center', gap = 22, children = buttons},
        widgets.caption('relays', widgets.text('menu.relays', {done = streets.city.missions:repaired(), all = #config.districts}), 'button'),
    }, {owner = self})
    self.gui:command('play', 'focus')
    widgets.tellUnsaved()
end

-- Asks before the saved game goes away.
function Title:askFresh(streets)
    ui.presentAlert({
        title = widgets.text('fresh.title'),
        message = widgets.text('fresh.text'),
        actions = {
            {id = 'keep', text = widgets.text('fresh.keep'), role = 'cancel'},
            {id = 'start', text = widgets.text('fresh.start'), role = 'destructive'},
        },
        owner = self,
        onDismiss = function(event)
            if event.result == 'start' then
                streets:change(streets.startOver)
            end
        end,
    })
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
