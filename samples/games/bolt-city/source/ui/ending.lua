-- The ending over the city, whose four relays shine again.
local haylen = require('haylen')
local ui = require('haylen.ui')

local widgets = require('ui.widgets')

local Ending = haylen.class('Ending')

function Ending:init(streets)
    self.gui = ui.mount(ui.column{
        padding = 48,
        justify = 'end',
        ui.panel{
            width = 820,
            align = 'center',
            gap = 20,
            ui.icon{image = widgets.icon('bolt'), size = 96, align = 'center'},
            ui.label{text = widgets.text('ending.title'), font = 'title', textAlign = 'center', align = 'center'},
            ui.label{text = widgets.text('ending.text', {count = streets.city.robots.beaten}), font = 'button', textAlign = 'center', align = 'center'},
            widgets.button('stay', 'ending.stay', function() streets:change(streets.play) end, {sound = 'confirm'}),
            widgets.button('menu', 'ending.menu', function() streets:change(streets.showTitle) end, {variant = 'default', sound = 'back'}),
        },
    }, {owner = self})
    self.gui:command('stay', 'focus')
end

function Ending:setVisible(visible)
    self.gui.visible = visible
end

function Ending:close()
    self.gui:close()
end

return Ending
