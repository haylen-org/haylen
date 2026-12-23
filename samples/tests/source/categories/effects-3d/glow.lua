-- The look that the particles of the category share: a round soft dot whose light, brighter than white, adds to what lies behind it.
local m = require('haylen.math')

local Particles = require('categories.graphics-3d.particles')

local glow = {}

-- Makes the soft dot that an emitter takes as its texture.
function glow.dot()
    return Particles.blob(32, 0)
end

-- Returns the color with the strength times its light, for the colors of an emitter that glows.
function glow.brighten(color, strength)
    local light = color:linear() * strength
    local encode = m.colorSpace.encodeSrgb
    return m.color(encode(light.r), encode(light.g), encode(light.b), color.a)
end

return glow
