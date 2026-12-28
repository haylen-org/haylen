-- The dial of the thermostat, `ui.climateDial`: a ring open at the bottom from 10 to 30 degrees, lit up to the target in the color of the mode, with a handle on the target and a dot at the temperature of the room.
local ui = require('haylen.ui')

local Drawing = require('drawing')
local Style = require('style')

local Dial = {lowest = 10, highest = 30, start = math.rad(135), sweep = math.rad(270)}

function Dial.angle(value)
    local share = (value - Dial.lowest) / (Dial.highest - Dial.lowest)
    return Dial.start + Dial.sweep * math.max(0, math.min(1, share))
end

function Dial.paint(dial, bounds, list)
    local x, y = bounds.width * 0.5, bounds.height * 0.5
    local side = math.min(bounds.width, bounds.height)
    local width = side * 0.066
    local radius = side * 0.5 - width * 0.9
    local color = Style.tones[Style.climate[dial.mode].tone].fill
    local current, target = Dial.angle(dial.current), Dial.angle(dial.target)
    local running = dial.mode ~= 'off'

    Drawing.arc(list, x, y, radius, width, Dial.start, Dial.start + Dial.sweep, Style.color.raised)
    if running then
        Drawing.arc(list, x, y, radius, width, Dial.start, target, color)
    end

    -- The scale marks every degree, longer every five, and lights up to the target.
    local inside = radius - width * 0.5 - side * 0.03
    for degree = Dial.lowest, Dial.highest do
        local angle = Dial.angle(degree)
        local length = degree % 5 == 0 and side * 0.036 or side * 0.02
        local distance = inside - length * 0.5
        local reached = running and angle <= target + 0.01
        Drawing.add(list, {draw = 'shape', bounds = {x = x + math.cos(angle) * distance - length * 0.5, y = y + math.sin(angle) * distance - 1.25, width = length, height = 2.5},
            radius = 1.25, rotation = angle, color = reached and color or (degree % 5 == 0 and '#FF6B7682' or Style.color.groove)})
    end

    local roomX, roomY = x + math.cos(current) * radius, y + math.sin(current) * radius
    Drawing.disc(list, roomX, roomY, width * 0.3, Style.color.card)
    Drawing.disc(list, roomX, roomY, width * 0.18, Style.color.ink)
    if running then
        local handleX, handleY = x + math.cos(target) * radius, y + math.sin(target) * radius
        Drawing.disc(list, handleX, handleY + 2, width * 0.86, '#73000000', 10)
        Drawing.disc(list, handleX, handleY, width * 0.8, Style.color.ink)
        Drawing.disc(list, handleX, handleY, width * 0.34, color)
    end
end

function Dial.register()
    ui.addComponent('climateDial', {properties = {target = 20, current = 20, mode = 'off'}, paint = Dial.paint})
end

return Dial
