-- The meshes, textures and view that the tests of surface shaders share: a flat grid and a round grid that reaches the horizon, which waves move, a blade of grass, the texture arrays of terrain layers, an atlas of the views of a tree and the view that fills the play area.
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local outdoors = {}

-- A flat square grid of the size in meters with the cells along each side, facing up, centered on the origin.
function outdoors.grid(size, cells)
    local positions, normals, indices = {}, {}, {}
    local up = m.vec3(0, 1, 0)
    local step = size / cells
    for row = 0, cells do
        for column = 0, cells do
            positions[#positions + 1] = m.vec3(column * step - size / 2, 0, row * step - size / 2)
            normals[#normals + 1] = up
        end
    end
    for row = 0, cells - 1 do
        for column = 0, cells - 1 do
            local corner = row * (cells + 1) + column + 1
            local below = corner + cells + 1
            indices[#indices + 1], indices[#indices + 2], indices[#indices + 3] = corner, below, corner + 1
            indices[#indices + 1], indices[#indices + 2], indices[#indices + 3] = corner + 1, below, below + 1
        end
    end
    return graphics3d.newMesh({positions = positions, normals = normals, indices = indices})
end

-- The least that two rings of a round grid lie apart, in meters, and the angle of four pixels of a view 1080 pixels high.
outdoors.nearest = 0.3
outdoors.fourPixels = 0.0034

-- The radii of the rings of a round grid. The rings widen with their distance from the middle, so its cells stay about square, and faster far out for a flat surface under an eye at the height `eye`, which sees it edge on there and would press many rings into one pixel.
function outdoors.radii(reach, segments, eye)
    local radii = {}
    local radius = outdoors.nearest
    while radius < reach do
        radii[#radii + 1] = radius
        radius = radius + math.max(outdoors.nearest, radius * 2 * math.pi / segments, eye and radius * radius * outdoors.fourPixels / eye or 0)
    end
    radii[#radii + 1] = reach
    return radii
end

-- A flat round grid that faces up around the point `middle`, from a fan at its middle out to the radius `reach` in meters, with `segments` cells around each ring. A surface that waves move keeps its detail near a camera above the middle and reaches the horizon with few cells, and a calm one, whose waves are far lower than its lowest eye, gives the height of that eye as `eye` of the table `look` and takes fewer still. The table `look` of land gives the height of each place as `height(x, z)`, whose slope turns its normal, and its color as `color(place)`.
function outdoors.disc(middle, reach, segments, look)
    local radii = outdoors.radii(reach, segments, look.eye)
    local shape = look.height and look
    local positions, normals, indices = {}, {}, {}
    local colors = shape and {}
    outdoors.addPlace(positions, normals, colors, middle.x, middle.z, shape)
    for _, ring in ipairs(radii) do
        for segment = 0, segments - 1 do
            local angle = math.pi * 2 * segment / segments
            outdoors.addPlace(positions, normals, colors, middle.x + math.cos(angle) * ring, middle.z - math.sin(angle) * ring, shape)
        end
    end

    for segment = 0, segments - 1 do
        indices[#indices + 1], indices[#indices + 2], indices[#indices + 3] = 1, 2 + segment, 2 + (segment + 1) % segments
    end
    for ring = 0, #radii - 2 do
        local inner = 2 + ring * segments
        local outer = inner + segments
        for segment = 0, segments - 1 do
            local next = (segment + 1) % segments
            indices[#indices + 1], indices[#indices + 2], indices[#indices + 3] = inner + segment, outer + segment, outer + next
            indices[#indices + 1], indices[#indices + 2], indices[#indices + 3] = inner + segment, outer + next, inner + next
        end
    end
    return graphics3d.newMesh({positions = positions, normals = normals, colors = colors, indices = indices})
end

-- Adds a place of a round grid to its lists, flat, or as high as the land of the `shape` with the normal of its slope over 10 centimeters and its color.
function outdoors.addPlace(positions, normals, colors, x, z, shape)
    if not shape then
        positions[#positions + 1], normals[#normals + 1] = m.vec3(x, 0, z), m.vec3(0, 1, 0)
        return
    end

    local place = m.vec3(x, shape.height(x, z), z)
    local alongX = shape.height(x + 0.05, z) - shape.height(x - 0.05, z)
    local alongZ = shape.height(x, z + 0.05) - shape.height(x, z - 0.05)
    positions[#positions + 1], normals[#normals + 1] = place, m.vec3(-alongX, 0.1, -alongZ):normalized()
    colors[#colors + 1] = shape.color(place)
end

-- A blade of grass 0.4 meters tall that narrows to its tip, dark at its root and light at its tip, seen from both sides.
function outdoors.blade()
    local root = {r = 0.25, g = 0.4, b = 0.12, a = 1}
    local tip = {r = 0.8, g = 0.95, b = 0.45, a = 1}
    local facing = m.vec3(0, 0, 1)
    return graphics3d.newMesh({
        positions = {m.vec3(-0.03, 0, 0), m.vec3(0.03, 0, 0), m.vec3(-0.015, 0.22, 0), m.vec3(0.015, 0.22, 0), m.vec3(0, 0.4, 0)},
        normals = {facing, facing, facing, facing, facing},
        colors = {root, root, {r = 0.5, g = 0.7, b = 0.25, a = 1}, {r = 0.5, g = 0.7, b = 0.25, a = 1}, tip},
        indices = {1, 2, 3, 2, 4, 3, 3, 4, 5},
    })
end

-- A texture array of square layers of the size, each filled by the function of its layer, which answers the red, green, blue and alpha bytes of a texel.
function outdoors.array(size, layers, colorSpace)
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

-- The skirts of a pine from the lowest one up: the height of each edge and the half of its width as shares of the picture, and how high each one rises to its tip.
outdoors.skirts = {{edge = 0.16, reach = 0.46}, {edge = 0.34, reach = 0.38}, {edge = 0.52, reach = 0.29}, {edge = 0.69, reach = 0.19}}
outdoors.skirtRise = 0.3

-- How far a pine reaches to the side at a height of its picture, and how light its branches are there: a skirt is the lightest at its edge and lies in the shadow of the one over it near its top. The edges hang down in points, which the place `u` across the picture and the turn of the view move.
function outdoors.skirtAt(u, v, turn)
    local half, light = 0, 0
    for _, skirt in ipairs(outdoors.skirts) do
        local hang = 0.022 * math.cos((u / skirt.reach + turn) * 9)
        local rise = (v - skirt.edge - hang) / outdoors.skirtRise
        if rise >= 0 and rise < 1 then
            local width = skirt.reach * (1 - rise) ^ 0.85
            if math.abs(u) < width + 0.02 then
                half, light = math.max(half, width), 1 - 0.45 * rise
            end
        end
    end
    return half, light
end

-- An atlas of the views of a pine around it in one row of the frames, each frame a trunk under four skirts of branches whose lit side turns with the view, whose alpha covers the texels on its edges by their share, so the cut of the mask follows the outline smoothly at any size.
function outdoors.treeAtlas(frames, width, height)
    local bytes = {}
    for y = height - 1, 0, -1 do
        for x = 0, frames * width - 1 do
            local frame = x // width
            local u = ((x % width) + 0.5) / width - 0.5
            local v = (y + 0.5) / height
            local turn = frame / frames * 2 * math.pi
            local half, shade = outdoors.skirtAt(u, v, turn)
            local light = (0.68 + 0.32 * math.cos(turn + u * 3)) * shade
            local crown = half > 0 and math.max(0, math.min(1, (half - math.abs(u)) * width + 0.5)) or 0
            local trunk = v < 0.24 and math.max(0, math.min(1, (0.045 - math.abs(u)) * width + 0.5)) or 0
            local alpha = math.floor(255 * math.max(crown, trunk) + 0.5)
            if trunk > crown then
                bytes[#bytes + 1] = string.char(104, 68, 42, alpha)
            else
                bytes[#bytes + 1] = string.char(math.floor(14 + 40 * light), math.floor(22 + 104 * light), math.floor(18 + 38 * light), alpha)
            end
        end
    end
    return graphics.newTexture(frames * width, height, {pixels = table.concat(bytes), filter = 'linear'})
end

-- Draws the world through the camera over the play area of the test, whose place on the screen the camera takes as a share of the visible area.
function outdoors.render(test, world, eye)
    graphics2d.beginScreen({order = -1})
    local visible = viewport.visibleRect()
    graphics2d.drawRect(visible, ui.themeColor('background'))
    local stage = test.stage
    if not stage then
        return
    end
    eye.viewport = {x = (stage.x - visible.x) / visible.width, y = (stage.y - visible.y) / visible.height, width = stage.width / visible.width, height = stage.height / visible.height}
    graphics3d.render(world, eye)
end

return outdoors
