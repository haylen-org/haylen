-- What the drawn kinds of the app share: the pixel grid of the screen, rings with round ends and lines that stay one pixel wide.
local ui = require('haylen.ui')
local window = require('haylen.window')

local Drawing = {}

-- The length of one pixel of the screen in UI units.
function Drawing.pixel()
    local _, _, points = ui.scale()
    return 1 / (points * window.pixelDensity())
end

-- The nearest edge between two pixels, so the sides of a bar never blur over two of them.
function Drawing.snap(value, pixel)
    return math.floor(value / pixel + 0.5) * pixel
end

function Drawing.add(list, drawing)
    list[#list + 1] = drawing
end

function Drawing.box(list, x, y, width, height, radius, color)
    Drawing.add(list, {draw = 'shape', bounds = {x = x, y = y, width = width, height = height}, radius = radius, color = color})
end

function Drawing.disc(list, x, y, radius, color, softness)
    Drawing.add(list, {draw = 'shape', kind = 'ellipse', bounds = {x = x - radius, y = y - radius, width = radius * 2, height = radius * 2}, color = color, softness = softness})
end

function Drawing.text(list, x, y, width, height, text, color, align, font)
    Drawing.add(list, {draw = 'text', bounds = {x = x, y = y, width = width, height = height}, text = text, color = color, align = align, font = font or 'caption'})
end

-- A horizontal line of whole pixels.
function Drawing.rule(list, x, y, width, pixel, color)
    local thickness = math.max(1, math.floor(1 / pixel + 0.5)) * pixel
    Drawing.box(list, x, Drawing.snap(y, pixel), width, thickness, 0, color)
end

-- A horizontal line of dashes.
function Drawing.dashes(list, x, y, width, pixel, color)
    local top, height = Drawing.snap(y, pixel), math.max(2, math.floor(2 / pixel + 0.5)) * pixel
    local step = width / math.max(1, math.floor(width / 12 + 0.5))
    for index = 0, math.floor(width / step + 0.5) - 1 do
        Drawing.box(list, x + index * step, top, step * 0.55, height, height * 0.5, color)
    end
end

-- A part of a ring from one angle to another, clockwise, with round ends.
function Drawing.arc(list, x, y, radius, width, from, to, color)
    local outer = radius + width * 0.5
    Drawing.add(list, {draw = 'shape', kind = 'ellipse', bounds = {x = x - outer, y = y - outer, width = outer * 2, height = outer * 2},
        startAngle = from, sweep = to - from, color = '#00000000', borderWidth = width, borderColor = color})
    Drawing.disc(list, x + math.cos(from) * radius, y + math.sin(from) * radius, width * 0.5, color)
    Drawing.disc(list, x + math.cos(to) * radius, y + math.sin(to) * radius, width * 0.5, color)
end

return Drawing
