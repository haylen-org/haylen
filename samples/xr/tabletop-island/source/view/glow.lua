-- The round soft dots that the particles and the glows draw with, made by code as the app loads.
local graphics = require('haylen.graphics')
local m = require('haylen.math')

local Glow = {side = 64, textures = {}}

-- A white dot that is full in its middle and fades to its rim, the sooner the higher the `power`, or over the last share of its radius for a `rim`. Every caller shares the texture of one look.
function Glow.texture(power, rim)
    local key = power .. ':' .. (rim or 1)
    if not Glow.textures[key] then
        local side, bytes = Glow.side, {}
        for y = 0, side - 1 do
            for x = 0, side - 1 do
                local u, v = (x + 0.5) / side * 2 - 1, (y + 0.5) / side * 2 - 1
                local inside = m.clamp((1 - math.sqrt(u * u + v * v)) / (rim or 1), 0, 1) ^ power
                bytes[#bytes + 1] = string.char(255, 255, 255, math.floor(255 * inside + 0.5))
            end
        end
        Glow.textures[key] = graphics.newTexture(side, side, {pixels = table.concat(bytes), filter = 'linear'})
    end
    return Glow.textures[key]
end

return Glow
