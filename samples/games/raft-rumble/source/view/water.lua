-- The sea under every screen: short pale waves that drift and swell, on a grid that never shows.
local graphics2d = require('haylen.graphics2d')

local Water = {}

-- Draws the waves over a rectangle in the units of the canvas.
function Water.draw(time, left, top, width, height)
    for row = 0, height // 110 + 1 do
        for column = 0, width // 210 + 1 do
            local seed = (row * 73 + column * 151) % 97 / 97
            local swell = 0.5 + 0.5 * math.sin(time * 1.4 + seed * 20)
            local waveX = left + (column * 210 + row % 2 * 105 + seed * 90 + time * 14) % (width + 210) - 60
            local waveY = top + row * 110 + seed * 60
            graphics2d.drawArc(waveX, waveY - 34, 44, 6, math.pi / 2 - 0.45 - swell * 0.25, math.pi / 2 + 0.45 + swell * 0.25, string.format('#%02XFFFFFF', math.floor(30 + swell * 60)))
        end
    end
end

return Water
