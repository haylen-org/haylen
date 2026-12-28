-- The painted parts of a creature, cut from one atlas and hung on its joints: `part` shows one around a point, and `bone` lays one between two joints, stretched along them at its own thickness, so a chain that bends moves the parts the way a cutout puppet moves.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')

local Cutout = haylen.class('Cutout')

-- The tint of the parts on the far side of a body.
Cutout.shade = '#FFA79CBA'
Cutout.plain = '#FFFFFFFF'

function Cutout:init(path)
    local atlas = assets.load(path, 'spriteAtlas2d', {filter = 'linear', mipmaps = true})
    self.texture = atlas.texture
    self.sources = {}
    for _, name in ipairs(atlas:frameNames()) do
        self.sources[name] = atlas:source(name)
    end
    self.order = {}
end

-- Returns the height of a part that draws `width` wide.
function Cutout:height(name, width)
    local source = self.sources[name]
    return width * source.height / source.width
end

-- Draws a part `width` by `height` around a point, turned by `rotation`. The options take the pivot, the mirroring, the color and the layer of `graphics2d.draw`.
function Cutout:part(name, x, y, width, height, rotation, options)
    local order = self.order
    order.source, order.width, order.height, order.rotation = self.sources[name], width, height, rotation
    order.pivotX, order.pivotY = options.pivotX or 0.5, options.pivotY or 0.5
    order.flipHorizontal, order.flipVertical = options.flipHorizontal or false, options.flipVertical or false
    order.color, order.layer = options.color or Cutout.plain, options.layer
    graphics2d.draw(self.texture, x, y, order)
end

-- Draws a part painted from its first joint on the left to its second on the right between two joints, `thickness` across. The joints lie half the thickness inside its round ends, or `start` and `finish` of it, and `upright` marks a part painted from the top down.
function Cutout:bone(name, fromX, fromY, toX, toY, thickness, options)
    local dx, dy = toX - fromX, toY - fromY
    local start, finish = (options.start or 0.5) * thickness, (options.finish or 0.5) * thickness
    local length = math.sqrt(dx * dx + dy * dy) + start + finish
    local angle = math.atan(dy, dx)
    local order = self.order
    order.source, order.color, order.layer = self.sources[name], options.color or Cutout.plain, options.layer
    order.flipHorizontal, order.flipVertical = false, false
    if options.upright then
        order.width, order.height, order.rotation = thickness, length, angle - math.pi / 2
        order.pivotX, order.pivotY = 0.5, start / length
        order.flipHorizontal = options.mirrored or false
    else
        order.width, order.height, order.rotation = length, thickness, angle
        order.pivotX, order.pivotY = start / length, 0.5
        order.flipVertical = options.mirrored or false
    end
    graphics2d.draw(self.texture, fromX, fromY, order)
end

return Cutout
