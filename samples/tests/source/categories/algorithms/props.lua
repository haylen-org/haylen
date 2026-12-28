-- The painted props that stand in the worlds of the algorithm tests: the trees, the village and the camp of the island of the camera tests, the places of the villagers and the harbor with its castle, each drawn by its name at the height a test asks for.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')

local World = require('categories.camera-2d.world')

local Props = haylen.class('Props')

-- The cells of `algorithms/places.png` from the left, and the share of their height that the places stand on.
Props.places = {'tavern', 'cabin', 'fountain', 'field'}
Props.placeCell = 256
Props.placeFoot = 0.94

-- The parts of `algorithms/harbor.json` that stand on another share of their height than their lowest edge.
Props.harborFoot = 0.97

function Props:init()
    local linear = {filter = 'linear', mipmaps = true}
    self.kinds = {}
    for name, kind in pairs(World.kinds) do
        self.kinds[name] = {texture = assets.texture(World.textures[kind.texture], linear), source = kind.source, foot = kind.pivotY or 0.9}
    end
    local places = assets.texture('algorithms/places.png', linear)
    for index, name in ipairs(Props.places) do
        self.kinds[name] = {texture = places, source = {(index - 1) * Props.placeCell, 0, Props.placeCell, Props.placeCell}, foot = Props.placeFoot}
    end
    local harbor = assets.load('algorithms/harbor.json', 'spriteAtlas2d', linear)
    for _, name in ipairs(harbor:frameNames()) do
        local source = harbor:source(name)
        self.kinds[name] = {texture = harbor.texture, source = {source.x, source.y, source.width, source.height}, foot = Props.harborFoot}
    end
    self.options = {source = nil, width = 0, height = 0, pivotX = 0.5, pivotY = 1, layer = 0, sortOffset = 0, flipHorizontal = false, rotation = 0, color = nil}
end

-- Returns the width of a prop that draws `height` tall.
function Props:width(name, height)
    local source = self.kinds[name].source
    return height * source[3] / source[4]
end

-- Draws a prop standing on `x`, `y`, `height` units tall, mirrored when `flip` is true.
function Props:draw(name, x, y, height, layer, flip, color)
    local kind, options = self.kinds[name], self.options
    options.source, options.width, options.height, options.pivotY = kind.source, self:width(name, height), height, kind.foot
    options.layer, options.flipHorizontal, options.color, options.rotation = layer or 0, flip or false, color, 0
    graphics2d.draw(kind.texture, x, y, options)
end

return Props
