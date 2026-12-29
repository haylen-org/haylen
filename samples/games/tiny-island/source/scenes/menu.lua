-- The title screen over the island at dusk, with the best run so far.
local haylen = require('haylen')
local scene = require('haylen.scene')
local ui = require('haylen.ui')
local window = require('haylen.window')

local art = require('systems.art')
local backdrop = require('systems.backdrop')
local preferences = require('systems.preferences')
local sound = require('systems.sound')
local widgets = require('ui.widgets')

local menu = {}
menu.__index = menu

-- Takes the backdrop of the screen it comes from, so the island keeps drifting without a reload.
function menu.new(scenery)
    return setmetatable({backdrop = scenery}, menu)
end

-- Loads what the menus draw and builds the island at dusk from it, unless the screen before handed its island over.
function menu:load(context)
    context:preloadAsync({'boot', 'menu'}):await()
    art.pack()
    self.backdrop = self.backdrop or backdrop.new()
end

-- The title screen is the root screen, where the back button of a TV or an Android device leaves the app.
function menu:enter()
    window.setBackLeavesApp(true)
    self.backdrop:focus(nil)
    sound.music('menu')

    local buttons = {
        widgets.button('play', 'menu.play', function()
            scene.replace(require('scenes.class-select').new(self.backdrop))
        end, {sound = 'confirm'}),
        widgets.button('settings', 'menu.settings', function()
            scene.push(require('scenes.settings').new(function(dt)
                self.backdrop:update(dt)
            end))
        end, {variant = 'default'}),
    }
    if haylen.canQuit() then
        buttons[#buttons + 1] = widgets.button('quit', 'menu.quit', haylen.quit, {variant = 'destructive'})
    end

    local best = preferences.best()
    self.gui = ui.mount(ui.column{
        padding = 48,
        gap = 32,
        justify = 'center',
        ui.image{image = 'ui/logo.png', scale = 0.62, align = 'center'},
        ui.column{width = 520, align = 'center', gap = 20, children = buttons},
        widgets.caption('best', widgets.text('menu.best', {count = best and best.days or 0})),
    })
    self.gui:command('play', 'focus')
    widgets.tellUnsaved()
end

function menu:exit()
    self.gui:close()
end

function menu:covered()
    self.gui.visible = false
end

function menu:uncovered()
    window.setBackLeavesApp(true)
    self.gui.visible = true
end

function menu:update(dt)
    self.backdrop:update(dt)
end

function menu:render()
    self.backdrop:draw()
end

return menu
