-- The small textures that the island paints itself with, made by code as the game loads: the layers of the ground and the puff of the particles.
local graphics = require('haylen.graphics')
local m = require('haylen.math')

local Textures = {size = 64}

-- A texture array of square layers, each filled by the function of its layer, which answers the red, green, blue and alpha bytes of a texel.
function Textures.array(layers, colorSpace)
    local size = Textures.size
    local texture = graphics.newTexture(size, size, {kind = 'array', layers = #layers, dynamic = true, mipmaps = true, filter = 'linear', wrap = 'repeat', colorSpace = colorSpace})
    for index, texel in ipairs(layers) do
        local bytes = {}
        for y = 0, size - 1 do
            for x = 0, size - 1 do
                bytes[#bytes + 1] = string.char(texel(x, y))
            end
        end
        texture:update(table.concat(bytes), {layer = index - 1})
    end
    return texture
end

-- A value from 0 to 1 in soft patches that repeat at the edges of the texture, from a few waves that fit it a whole number of times.
function Textures.patches(x, y, seed)
    local u, v = x / Textures.size * 2 * math.pi, y / Textures.size * 2 * math.pi
    local sum = math.sin(u + 2 * math.sin(v + seed)) + math.sin(2 * v + 1.5 * math.sin(2 * u + seed * 2)) + math.sin(3 * u - 2 * v + seed * 3)
    return m.clamp(sum / 6 + 0.5, 0, 1)
end

-- A layer of ground in one color that lightens and darkens in steps, the flat bands of paint of the art of the game. The alpha holds the height that decides which layer shows where two meet.
function Textures.layer(color, seed, steps, height)
    return function(x, y)
        local tone = math.floor(Textures.patches(x, y, seed) * steps + 0.5) / steps
        local light = 0.93 + 0.12 * tone
        return math.min(255, math.floor(color[1] * light)), math.min(255, math.floor(color[2] * light)), math.min(255, math.floor(color[3] * light)), math.floor(height + 90 * tone)
    end
end

-- The colors of the paint layers of the terrain in their order: sand, grass, rock and the worn path.
function Textures.ground()
    return Textures.array({
        Textures.layer({243, 213, 141}, 1, 3, 40),
        Textures.layer({116, 190, 74}, 2, 3, 120),
        Textures.layer({142, 134, 162}, 3, 4, 90),
        Textures.layer({206, 163, 104}, 4, 3, 60),
    }, 'srgb')
end

-- Flat normals for the layers of the ground.
function Textures.flatNormals(count)
    local layers = {}
    for index = 1, count do
        layers[index] = function() return 128, 128, 255, 255 end
    end
    return Textures.array(layers, 'linear')
end

-- A white puff with a round edge that fades over the last share of its radius, so particles read as painted dots, not as fog.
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
