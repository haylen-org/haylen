-- The ending over the cove with its four fires: the days of the voyage, the record and the way to the next one.
local haylen = require('haylen')
local ui = require('haylen.ui')

local preferences = require('systems.preferences')
local widgets = require('ui.widgets')

local Ending = haylen.class('Ending')

function Ending:init(voyage, days)
    local record = preferences.record(days)
    self.gui = ui.mount(ui.column{
        padding = 48,
        justify = 'end',
        ui.panel{
            width = 760,
            align = 'center',
            gap = 20,
            ui.icon{image = widgets.icon('flame'), size = 96, align = 'center'},
            ui.label{text = widgets.text('ending.title'), font = 'title', textAlign = 'center', align = 'center'},
            ui.label{text = widgets.text('ending.days', {count = days}), font = 'button', textAlign = 'center', align = 'center'},
            ui.label{text = widgets.text('ending.record'), font = 'heading', color = 'warningText', textAlign = 'center', align = 'center', visible = record},
            widgets.button('again', 'ending.again', function() voyage:change(voyage.play) end, {sound = 'confirm'}),
            widgets.button('menu', 'ending.menu', function() voyage:change(voyage.showTitle) end, {variant = 'default', sound = 'back'}),
        },
    }, {owner = self})
    self.gui:command('again', 'focus')
end

function Ending:setVisible(visible)
    self.gui.visible = visible
end

function Ending:close()
    self.gui:close()
end

return Ending
