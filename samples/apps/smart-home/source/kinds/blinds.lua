-- A window with its blinds, `ui.blindsWindow`: the slats come down over the evening outside as the blinds close.
local ui = require('haylen.ui')

local Drawing = require('drawing')
local Style = require('style')

local Blinds = {slats = 9}

function Blinds.paint(window, bounds, list)
    local pixel = Drawing.pixel()
    local width = Drawing.snap(math.min(bounds.width, bounds.height * 1.5), pixel)
    local left = Drawing.snap((bounds.width - width) * 0.5, pixel)
    local height = bounds.height
    Drawing.box(list, left, 0, width, height, 14, '#FF2B4560')
    Drawing.add(list, {draw = 'clip', bounds = {x = left, y = 0, width = width, height = height}, radius = 14})
    Drawing.disc(list, left + width * 0.72, height * 0.62, height * 0.12, '#FFFFD79A')
    Drawing.disc(list, left + width * 0.2, height * 1.35, height * 0.62, '#FF1D3247')
    Drawing.disc(list, left + width * 0.75, height * 1.5, height * 0.72, '#FF182A3C')
    Drawing.box(list, left + width * 0.5 - 2, 0, 4, height, 0, Style.color.card)

    local slat = height / Blinds.slats
    local closed = (100 - window.open) / 100 * Blinds.slats
    for index = 1, math.ceil(closed) do
        local bottom = math.min(index, closed) * slat
        Drawing.box(list, left, Drawing.snap(bottom - slat, pixel), width, slat - 3, 3, '#FFDCD5C7')
    end
    Drawing.box(list, left, Drawing.snap(closed * slat, pixel), width, 6, 3, Style.color.lit)
    Drawing.add(list, {draw = 'unclip'})
end

function Blinds.register()
    ui.addComponent('blindsWindow', {properties = {open = 100}, paint = Blinds.paint})
end

return Blinds
