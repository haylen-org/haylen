-- The painted sprites of the sky, which lie in one atlas so they draw together. Every size here counts in units of the map.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')

local Art = {options = {filter = 'linear', mipmaps = true}, tints = {}}

-- Returns the region of a sprite in the atlas, which stays the same for the whole run.
function Art.region(name)
    if not Art.atlas then
        Art.atlas, Art.regions = assets.load('art/sky.json', 'spriteAtlas2d', Art.options), {}
    end

    local region = Art.regions[name]
    if not region then
        local source = Art.atlas:source(name)
        region = {source = source, width = source.width, height = source.height}
        Art.regions[name] = region
    end
    return region
end

-- Draws a sprite with its middle at a point, at a share of its painted size. The options are those of `graphics2d.draw`.
function Art.draw(name, x, y, scale, options)
    local region = Art.region(name)
    options.source = region.source
    options.width, options.height = region.width * scale, region.height * scale
    graphics2d.draw(Art.atlas.texture, x, y, options)
end

-- Returns a color such as `'FFFFFF'` at an alpha from 0 to 255, each of which it writes only once.
function Art.tint(rgb, alpha)
    local tints = Art.tints[rgb]
    if not tints then
        tints = {}
        Art.tints[rgb] = tints
    end

    alpha = math.floor(alpha)
    local tint = tints[alpha]
    if not tint then
        tint = string.format('#%02X%s', alpha, rgb)
        tints[alpha] = tint
    end
    return tint
end

function Art.picture(name)
    return assets.texture('map/' .. name .. '.webp', Art.options)
end

return Art
