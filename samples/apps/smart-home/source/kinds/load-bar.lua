-- What the home uses now, `ui.loadBar`: one bar whose parts are as long as the share of each load, in the colors of their legend.
local ui = require('haylen.ui')

local Drawing = require('drawing')
local Style = require('style')

local LoadBar = {}

-- The loads from the left, each the property of its kilowatts with its name and its color.
LoadBar.parts = {
    {id = 'climate', text = 'Climate', color = Style.color.blue},
    {id = 'laundry', text = 'Laundry', color = Style.color.violet},
    {id = 'lights', text = 'Lights', color = Style.color.amber},
    {id = 'other', text = 'Always on', color = '#FF7C8894'},
}

function LoadBar.paint(bar, bounds, list)
    local pixel, total = Drawing.pixel(), 0
    for _, part in ipairs(LoadBar.parts) do
        total = total + bar[part.id]
    end

    -- A gap of the card keeps two neighbors apart, and a load too small to show takes no room.
    local gap = Drawing.snap(3, pixel)
    local x, middle = 0, Drawing.snap(bounds.height * 0.5, pixel)
    for _, part in ipairs(LoadBar.parts) do
        local width = Drawing.snap(bounds.width * bar[part.id] / total, pixel)
        if width > gap * 2 then
            Drawing.box(list, x, 0, width - gap, bounds.height, math.min(middle * 0.6, (width - gap) * 0.5), part.color)
        end
        x = x + width
    end
end

function LoadBar.register()
    local properties = {}
    for _, part in ipairs(LoadBar.parts) do
        properties[part.id] = 0
    end
    ui.addComponent('loadBar', {properties = properties, paint = LoadBar.paint})
end

return LoadBar
