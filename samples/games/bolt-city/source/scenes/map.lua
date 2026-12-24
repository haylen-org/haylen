-- The full map over the paused city.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local scene = require('haylen.scene')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Chart = require('ui.chart')
local sound = require('systems.sound')
local widgets = require('ui.widgets')

local Map = haylen.class('Map')

-- The meters around the middle of the city that the map shows, and its place in the design.
Map.span = 520
Map.margin = 40
Map.side = 460

function Map:init(city)
    self.city = city
    self.transparent = true
    self.processMode = 'always'
end

function Map:enter()
    self.wasPaused = haylen.paused()
    haylen.setPaused(true)
    self.chart = Chart(self.city)
    self.gui = ui.mount(ui.row{
        align = 'stretch',
        alignItems = 'center',
        padding = 56,
        onCancel = function() self:back() end,
        ui.spacer{grow = 1},
        ui.panel{
            width = Map.side - 60,
            gap = 18,
            ui.label{text = widgets.text('map.title'), font = 'title', textAlign = 'center', align = 'center'},
            Map.legend('person-arrow', 'map.you'),
            Map.legend('relay', 'map.relay'),
            Map.legend('wheel', 'map.car'),
            Map.legend('robot', 'map.robot'),
            widgets.button('back', 'settings.back', function() self:close() end, {sound = 'back'}),
        },
    }, {owner = self})
    self.gui:command('back', 'focus')
end

function Map.legend(icon, key)
    return ui.row{gap = 16, alignItems = 'center', ui.icon{image = widgets.icon(icon), size = 44}, ui.label{text = widgets.text(key), wrap = false}}
end

function Map:back()
    sound.play('back')
    self:close()
end

function Map:close()
    if not self.closing then
        self.closing = true
        scene.pop()
    end
end

function Map:exit()
    self.gui:close()
    haylen.setPaused(self.wasPaused)
end

function Map:update()
    if input.pressed('map') or input.pressed('pause') then
        self:back()
    end
end

function Map:render()
    graphics2d.beginScreen()
    graphics2d.drawRect(graphics2d.canvasBounds(), '#B01E1B33')
    local area = viewport.safeRect()
    local side = math.min(area.height - Map.margin * 2, area.width - Map.side - Map.margin * 2)
    local left = area.x + (area.width - Map.side - side) / 2
    self.chart:draw({left, area.y + (area.height - side) / 2, side, side}, 28, m.vec3(0, 0, 0), side / Map.span)
end

return Map
