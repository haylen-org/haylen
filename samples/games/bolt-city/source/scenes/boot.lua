-- The first screen: the name of the game and a bar that follows the build of the city, which then fades in.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local widgets = require('ui.widgets')

local Boot = haylen.class('Boot')

function Boot:init(streets)
    self.streets = streets
end

function Boot:enter()
    self.gui = ui.mount(ui.column{
        justify = 'center',
        gap = 48,
        widgets.logo(),
        ui.progress{id = 'progress', width = 720, align = 'center'},
        ui.label{text = widgets.text('loading'), color = 'textMuted', textAlign = 'center', align = 'center'},
    }, {owner = self})

    haylen.spawn(function()
        local loaded, failure = scene.preloadAsync(self.streets):await()
        if not loaded then
            error(failure, 0)
        end
        scene.replace(self.streets, {duration = 0.8, color = widgets.ink})
    end, {owner = self})
end

function Boot:update()
    self.gui:set('progress', {value = scene.loadProgress(self.streets).value})
end

function Boot:render()
    graphics2d.beginScreen()
    graphics2d.drawRect(graphics2d.canvasBounds(), widgets.ink)
end

return Boot
