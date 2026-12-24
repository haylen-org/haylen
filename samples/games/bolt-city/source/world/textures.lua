-- The small textures of the particles and of the marks, made by code as the game loads.
local graphics = require('haylen.graphics')
local m = require('haylen.math')

local Textures = {size = 64}

-- A dark burn with a ragged edge and a light middle, the mark that a bolt leaves on what it hits.
function Textures.scorch()
    local size = Textures.size
    local bytes = {}
    for y = 0, size - 1 do
        for x = 0, size - 1 do
            local u, v = (x + 0.5) / size * 2 - 1, (y + 0.5) / size * 2 - 1
            local angle = math.atan(v, u)
            local ragged = 0.78 + 0.12 * math.sin(angle * 7) + 0.08 * math.sin(angle * 12 + 1)
            local reach = math.sqrt(u * u + v * v) / ragged
            local tone = reach < 0.32 and 96 or 38
            bytes[#bytes + 1] = string.char(tone, tone, tone + 8, math.floor(230 * m.clamp((1 - reach) / 0.25, 0, 1) + 0.5))
        end
    end
    return graphics.newTexture(size, size, {pixels = table.concat(bytes), filter = 'linear'})
end

-- A soft round spot, whose edge fades over the share `softness` of its radius.
function Textures.puff(softness)
    local size = Textures.size
    local bytes = {}
    for y = 0, size - 1 do
        for x = 0, size - 1 do
            local u, v = (x + 0.5) / size * 2 - 1, (y + 0.5) / size * 2 - 1
            local inside = m.clamp((1 - math.sqrt(u * u + v * v)) / softness, 0, 1)
            bytes[#bytes + 1] = string.char(255, 255, 255, math.floor(255 * inside + 0.5))
        end
    end
    return graphics.newTexture(size, size, {pixels = table.concat(bytes), filter = 'linear'})
end

return Textures
