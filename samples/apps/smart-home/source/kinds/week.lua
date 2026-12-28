-- The bars of the energy of a week, `ui.energyWeek`: a scale in kilowatt-hours, one bar for each day, the chosen one lit with its value on top, a dashed line at a usual day and the rest of today as a pale bar over what it used so far. The bars stand on whole pixels.
local ui = require('haylen.ui')

local Drawing = require('drawing')
local Style = require('style')

-- The room of the numbers of the scale, of the unit on top and of the names of the days below, which the buttons of the days share.
local Week = {scaleWidth = 44, top = 36, labels = 40, days = 7}

function Week.properties()
    local properties = {selected = 0, usual = 0, expected = 0}
    for day = 1, Week.days do
        properties['value' .. day] = 0
        properties['name' .. day] = ''
    end
    return properties
end

-- The top of the scale, a multiple of ten that leaves room for the value over the tallest bar.
function Week.highest(week)
    local peak = math.max(week.usual, week.expected)
    for day = 1, Week.days do
        peak = math.max(peak, week['value' .. day])
    end
    return math.max(20, math.ceil(peak * 1.05 / 10) * 10)
end

function Week.paint(week, bounds, list)
    local pixel, color = Drawing.pixel(), Style.color
    local left, width = Week.scaleWidth, bounds.width - Week.scaleWidth
    local base = Drawing.snap(bounds.height - Week.labels, pixel)
    local room = base - Week.top
    local highest = Week.highest(week)
    local slot = width / Week.days
    local bar = Drawing.snap(math.min(48, slot * 0.56), pixel)
    local selected = math.floor(week.selected)

    for value = 0, highest, 10 do
        local y = base - room * value / highest
        Drawing.rule(list, left, y, width, pixel, value == 0 and color.groove or color.line)
        Drawing.text(list, 0, y - 11, left - 12, 22, tostring(value), color.muted, 'end')
    end
    Drawing.text(list, 0, 0, left + 40, 22, 'kWh', color.muted, 'start')

    for day = 1, Week.days do
        local value, chosen = week['value' .. day], day == selected
        local x = Drawing.snap(left + slot * (day - 0.5) - bar * 0.5, pixel)
        local y = Drawing.snap(base - room * value / highest, pixel)
        local corner = math.min(10, base - y)
        if day == Week.days and week.expected > value then
            local whole = Drawing.snap(base - room * week.expected / highest, pixel)
            Drawing.box(list, x, whole, bar, base - whole, {10, 10, 0, 0}, chosen and '#38FFB84D' or color.raised)
        end
        Drawing.box(list, x, y, bar, base - y, {corner, corner, 0, 0}, chosen and color.amber or '#FF56616D')
        Drawing.text(list, left + slot * (day - 0.5) - 32, base + 12, 64, 24, week['name' .. day], chosen and color.ink or color.muted, 'center')
    end

    local usual = base - room * week.usual / highest
    Drawing.dashes(list, left, usual, width, pixel, '#FFC9D1D9')
    Drawing.dashes(list, bounds.width - 114, 10, 24, pixel, '#FFC9D1D9')
    Drawing.text(list, bounds.width - 82, 0, 90, 22, 'Usual day', color.muted, 'start')

    if selected > 0 then
        local value = week['value' .. selected]
        local shown = selected == Week.days and math.max(value, week.expected) or value
        local middle = left + slot * (selected - 0.5)
        local y = base - room * shown / highest - 34
        if math.abs(y + 15 - usual) < 20 then
            y = usual - 36
        end
        Drawing.box(list, Drawing.snap(middle - 30, pixel), Drawing.snap(y, pixel), 60, 28, 14, color.lit)
        Drawing.text(list, middle - 30, y + 3, 60, 22, string.format('%.1f', value), color.onLit, 'center')
    end
end

function Week.register()
    ui.addComponent('energyWeek', {properties = Week.properties(), paint = Week.paint})
end

return Week
