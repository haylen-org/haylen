-- The look of the bodies of the physics tests, in the art style of the project: every shape of a body in a material, with a bold navy outline, two tones lit from the top left, one soft highlight and the details of the material, such as the planks of a crate or the rivets of steel, which turn with the body. A body takes its look from its shapes once, or from an outline the test gives for a concave polygon or the solid side of a chain, and draws without making a table.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')

local Scenery = require('categories.physics-2d.scenery')

local Look = {}

Look.ink = '#FF1E1B33'
Look.outlinePixels = 3.5

-- World units of one pixel of the screen, which the test sets from the zoom of its camera before it draws, so outlines keep their width at any zoom.
Look.pixel = 1

function Look.tones(fill, shade, light, detail, extra)
    local material = {fill = fill, shade = shade, light = light, detail = detail}
    for key, value in pairs(extra or {}) do
        material[key] = value
    end
    return material
end

-- Every material has a fill, the shade of the side away from the light, a highlight and the detail it draws on its shapes. A material with a `surface` of the scenery fills the large shapes that no body holds with that painted surface, tinted by its `surfaceColor`, such as a rock face.
Look.materials = {
    wood = Look.tones('#FFE9A65B', '#FFB8743A', '#FFFFD9A3', 'planks', {grain = '#C08E4A22'}),
    crate = Look.tones('#FFE9A65B', '#FFB8743A', '#FFFFD9A3', 'crate', {panel = '#FFD18A45', grain = '#C08E4A22'}),
    darkWood = Look.tones('#FFA86B3C', '#FF7A4724', '#FFD39A62', 'planks', {grain = '#C05A3418'}),
    stone = Look.tones('#FFB9B5D0', '#FF8D88AD', '#FFE6E4F4', 'cracks', {surface = 'rock', surfaceColor = '#FFFFFFFF'}),
    slate = Look.tones('#FF7C82A6', '#FF585E80', '#FFA6ACCC', 'cracks', {surface = 'rock', surfaceColor = '#FFBFCEE1'}),
    brick = Look.tones('#FFE57A55', '#FFB4553A', '#FFFFAE8E', 'bevel'),
    steel = Look.tones('#FFA9BCD3', '#FF7088A6', '#FFE9F2FB', 'rivets'),
    iron = Look.tones('#FF66708A', '#FF474F66', '#FF9AA5BE', 'rivets'),
    gold = Look.tones('#FFFFC93C', '#FFE09A1E', '#FFFFF2A8', 'bevel'),
    ice = Look.tones('#EECDF3FF', '#EE8FD3EE', '#FFFFFFFF', 'streaks'),
    glass = Look.tones('#668FE0F5', '#995FB8D8', '#EEFFFFFF', 'streaks'),
    rubber = Look.tones('#FF3C3F52', '#FF26283A', '#FF6E7390', nil),
    skin = Look.tones('#FFFFCDA2', '#FFE09A72', '#FFFFE8D2', nil),
    tire = Look.tones('#FF3A3D4E', '#FF24263A', '#FF6A6F88', nil, {hub = '#FFC9D3E2', hubShade = '#FF8090A8'}),
}

-- Materials painted as pictures, which boxes about as wide as tall and round bodies draw stretched over their shape, and the share of the picture its painted object covers.
Look.pictures = {
    woodCrate = {path = 'physics-2d/crate.png', cover = {152 / 160, 143 / 151}, fallback = 'crate'},
    steelCrate = {path = 'physics-2d/steel-crate.png', cover = {152 / 160, 145 / 153}, fallback = 'steel'},
    barrel = {path = 'physics-2d/barrel.png', cover = {156 / 164, 184 / 192}, fallback = 'brick'},
    wheel = {path = 'physics-2d/wheel.png', cover = {149 / 157, 152 / 160}, fallback = 'tire'},
}

-- Painted toy colors, for bodies whose color tells them apart, such as balls of a team or blocks of a stack.
Look.toys = {
    Look.tones('#FFF0473E', '#FFB9302A', '#FFFF9A92', 'bevel'),
    Look.tones('#FF2F86F6', '#FF1E5FB8', '#FF96C6FF', 'bevel'),
    Look.tones('#FFFFC93C', '#FFD99A12', '#FFFFF0A0', 'bevel'),
    Look.tones('#FF7BC74D', '#FF4E9A32', '#FFC2EE96', 'bevel'),
    Look.tones('#FF9A6BE0', '#FF6E44B0', '#FFD6BEFF', 'bevel'),
    Look.tones('#FF2FB3C4', '#FF1E8494', '#FF9BE9F2', 'bevel'),
    Look.tones('#FFFF9A3C', '#FFD06E1E', '#FFFFD09A', 'bevel'),
    Look.tones('#FFFF7FB0', '#FFD0507E', '#FFFFC6DC', 'bevel'),
}
Look.toyNames = {red = 1, blue = 2, yellow = 3, green = 4, purple = 5, teal = 6, orange = 7, pink = 8}

-- Reused for every draw, so drawing a body makes no table.
local rect = {0, 0, 0, 0}
local shape = {kind = 'rectangle', radius = 0, rotation = 0, color = '#FFFFFFFF', borderWidth = 0, borderColor = '#FF1E1B33', layer = 0}
local order = {layer = 0}
local line = {0, 0, 0, 0}
local stroke = {width = 1, color = '#FFFFFFFF', cap = 'round', join = 'round', closed = false, layer = 0}

-- Returns the material of a name, a toy color, a picture or a material table. A picture keeps the material it falls back to for shapes it does not fit.
function Look.material(material)
    if type(material) == 'table' then
        return material
    end
    if Look.toyNames[material] then
        return Look.toys[Look.toyNames[material]]
    end
    local picture = Look.pictures[material]
    if picture then
        if not picture.texture then
            picture.texture = assets.texture(picture.path, {filter = 'linear'})
            picture.material = Look.material(picture.fallback)
        end
        return picture
    end
    return Look.materials[material] or error(string.format('The physics look has no material "%s".', tostring(material)))
end

-- Returns a copy of a material in other colors, such as a blue steel.
function Look.tint(material, fill, shade, light)
    local copy = {}
    for key, value in pairs(Look.material(material)) do
        copy[key] = value
    end
    copy.fill, copy.shade, copy.light, copy.face = fill, shade or copy.shade, light or copy.light, nil
    return copy
end

-- Mixes two colors of the form `#AARRGGBB`, such as the raised face of a bevel between the fill and the highlight of a material.
function Look.mix(a, b, amount)
    local channels = {}
    for index = 2, 8, 2 do
        local from, to = tonumber(a:sub(index, index + 1), 16), tonumber(b:sub(index, index + 1), 16)
        channels[#channels + 1] = string.format('%02X', math.floor(from + (to - from) * amount + 0.5))
    end
    return '#' .. table.concat(channels)
end

function Look.signedArea(points)
    local area = 0
    for index = 1, #points do
        local a, b = points[index], points[index % #points + 1]
        area = area + a[1] * b[2] - b[1] * a[2]
    end
    return area / 2
end

-- Moves every edge of a simple polygon inward by `distance`, with miters that stop at three times the distance at sharp corners.
function Look.insetPoints(points, distance)
    local count = #points
    local inward = Look.signedArea(points) > 0 and 1 or -1
    local result = {}
    for index = 1, count do
        local previous, point, following = points[(index - 2) % count + 1], points[index], points[index % count + 1]
        local ax, ay = point[1] - previous[1], point[2] - previous[2]
        local bx, by = following[1] - point[1], following[2] - point[2]
        local la, lb = math.max(math.sqrt(ax * ax + ay * ay), 1e-6), math.max(math.sqrt(bx * bx + by * by), 1e-6)
        local n1x, n1y = -ay / la * inward, ax / la * inward
        local n2x, n2y = -by / lb * inward, bx / lb * inward
        local mx, my = n1x + n2x, n1y + n2y
        local scale = distance / math.max(1 + n1x * n2x + n1y * n2y, 1e-6)
        local length = math.sqrt(mx * mx + my * my) * scale
        if length > distance * 3 then
            scale = scale * distance * 3 / length
        end
        result[index] = {point[1] + mx * scale, point[2] + my * scale}
    end
    return result
end

function Look.isBox(points)
    if #points ~= 4 then
        return false
    end
    local a, b, c, d = points[1], points[2], points[3], points[4]
    local ex, ey = b[1] - a[1], b[2] - a[2]
    local fx, fy = c[1] - b[1], c[2] - b[2]
    local gx, gy = d[1] - c[1], d[2] - c[2]
    local dot = ex * fx + ey * fy
    local length = math.sqrt(ex * ex + ey * ey) * math.sqrt(fx * fx + fy * fy)
    return math.abs(dot) < length * 1e-3 and math.abs(ex + gx) < 1e-3 and math.abs(ey + gy) < 1e-3
end

-- A small hash of the size of a part, so the cracks and streaks of a material sit differently on every part without randomness.
function Look.hash(a, b)
    local value = math.sin(a * 12.9898 + b * 78.233) * 43758.5453
    return value - math.floor(value)
end

function Look.boxPart(points)
    local a, b, c = points[1], points[2], points[3]
    local width = math.sqrt((b[1] - a[1]) ^ 2 + (b[2] - a[2]) ^ 2)
    local height = math.sqrt((c[1] - b[1]) ^ 2 + (c[2] - b[2]) ^ 2)
    local part = {kind = 'box', x = (a[1] + c[1]) / 2, y = (a[2] + c[2]) / 2, angle = math.atan(b[2] - a[2], b[1] - a[1]), width = width, height = height}
    part.size = math.min(width, height)
    return part
end

function Look.polygonPart(points)
    local copy, minX, minY, maxX, maxY = {}, math.huge, math.huge, -math.huge, -math.huge
    for index, point in ipairs(points) do
        local x, y = point[1] or point.x, point[2] or point.y
        copy[index] = {x, y}
        minX, minY, maxX, maxY = math.min(minX, x), math.min(minY, y), math.max(maxX, x), math.max(maxY, y)
    end
    local part = {kind = 'polygon', points = copy, size = math.min(maxX - minX, maxY - minY), world = {}, lit = {}, flat = {}}
    for index = 1, #copy do
        part.world[index] = {0, 0}
        part.lit[index] = {0, 0}
    end
    return part
end

-- Turns the shape of a body, or the outline of the options, into the parts its look draws, in the space of the body. Sensor parts draw nothing.
function Look.partsOf(body, options)
    local list = {}
    if options.outline then
        list[1] = Look.polygonPart(options.outline)
        return list
    end
    local shape = body.shape
    if not shape then
        return list
    end
    if shape.kind ~= 'compound' then
        if not body.sensor then
            Look.addParts(list, shape, 0, 0, 0, options)
        end
        return list
    end
    for _, child in ipairs(shape.children) do
        local sensor = child.sensor
        if sensor == nil then
            sensor = body.sensor
        end
        if not sensor then
            Look.addParts(list, child.shape, child.position.x, child.position.y, child.rotation, options)
        end
    end
    return list
end

-- Returns a point of a shape placed at `(x, y)` and turned by the angle of `cos` and `sin` in the space of the body.
function Look.placePoint(point, x, y, cos, sin)
    return x + point.x * cos - point.y * sin, y + point.x * sin + point.y * cos
end

-- Adds the parts of one shape that is not a compound, placed at `(x, y)` and turned by `angle` in the space of the body.
function Look.addParts(list, shape, x, y, angle, options)
    local kind, cos, sin = shape.kind, math.cos(angle), math.sin(angle)
    if kind == 'circle' then
        list[#list + 1] = {kind = 'circle', x = x, y = y, radius = shape.radius, size = shape.radius * 2}
    elseif kind == 'box' then
        local size = shape.size
        list[#list + 1] = {kind = 'box', x = x, y = y, angle = angle, width = size.x, height = size.y, size = math.min(size.x, size.y)}
    elseif kind == 'capsule' then
        local ax, ay = Look.placePoint(shape.first, x, y, cos, sin)
        local bx, by = Look.placePoint(shape.second, x, y, cos, sin)
        local length = math.sqrt((bx - ax) ^ 2 + (by - ay) ^ 2)
        list[#list + 1] = {kind = 'capsule', x = (ax + bx) / 2, y = (ay + by) / 2, angle = math.atan(by - ay, bx - ax), width = length + shape.radius * 2, height = shape.radius * 2, size = shape.radius * 2}
    elseif kind == 'polygon' then
        for _, piece in ipairs(shape.pieces) do
            local corners = {}
            for index, point in ipairs(piece) do
                corners[index] = {Look.placePoint(point, x, y, cos, sin)}
            end
            list[#list + 1] = Look.isBox(corners) and Look.boxPart(corners) or Look.polygonPart(corners)
        end
    elseif kind == 'segment' or kind == 'chain' then
        local points = kind == 'segment' and {shape.first, shape.second} or shape.points
        local line = {kind = 'line', points = {}, size = options.thickness or 8, world = {}}
        for _, point in ipairs(points) do
            local px, py = Look.placePoint(point, x, y, cos, sin)
            line.points[#line.points + 1] = px
            line.points[#line.points + 1] = py
        end
        if kind == 'chain' and shape.loop then
            line.points[#line.points + 1] = line.points[1]
            line.points[#line.points + 1] = line.points[2]
        end
        list[#list + 1] = line
    end
end

-- Dresses a body in a material, a name of `Look.materials`, a toy color such as `'blue'` or a material table. The table `options` takes an `outline` that replaces the shapes, a `radius` that rounds the corners of boxes, `spin = true`, which marks round bodies with spots that show them roll, and the `thickness` of segments and chains.
function Look.dress(body, material, options)
    options = options or {}
    local look = {material = Look.material(material), parts = Look.partsOf(body, options), radius = options.radius or 3, spin = options.spin, thickness = options.thickness or 8}
    if type(body.data) ~= 'table' then
        body.data = {}
    end
    body.data.look = look
    return body
end

function Look.outlineWidth(size)
    return math.min(Look.outlinePixels * Look.pixel, size * 0.12)
end

function Look.drawShapeAt(kind, x, y, width, height, radius, rotation, color, border, layer)
    rect[1], rect[2], rect[3], rect[4] = x - width / 2, y - height / 2, width, height
    shape.kind, shape.radius, shape.rotation, shape.color = kind, radius, rotation, color
    shape.borderWidth, shape.layer = border, layer
    graphics2d.drawShape(rect, shape)
end

function Look.drawLine(x1, y1, x2, y2, width, color, layer)
    line[1], line[2], line[3], line[4] = x1, y1, x2, y2
    stroke.width, stroke.color, stroke.closed, stroke.layer = width, color, false, layer
    graphics2d.drawStroke(line, stroke)
end

function Look.drawDot(x, y, radius, color, layer)
    order.layer = layer
    graphics2d.drawCircle(x, y, radius, color, order)
end

-- The highlight lies along the edge that faces up, near its end toward the light, so it stays on top as the body turns.
function Look.boxHighlight(x, y, width, height, angle, k, color, layer)
    local best, bestY = 0, math.huge
    for side = 0, 3 do
        local a = angle + side * math.pi / 2
        local ny = math.sin(a - math.pi / 2)
        if ny < bestY then
            best, bestY = side, ny
        end
    end
    local a = angle + best * math.pi / 2
    local along = best % 2 == 0 and width or height
    local across = best % 2 == 0 and height or width
    local cos, sin = math.cos(a), math.sin(a)
    local nx, ny = math.cos(a - math.pi / 2), math.sin(a - math.pi / 2)
    local thickness = math.max(2 * Look.pixel, math.min(across * 0.09, 6))
    local length = math.min(along * 0.34, across * 0.8 + 24)
    local offset = across / 2 - k - thickness * 0.9
    local start = -along / 2 + k + thickness
    if cos < 0 then
        start = along / 2 - k - thickness - length
    end
    local cx = x + nx * offset + cos * (start + length / 2)
    local cy = y + ny * offset + sin * (start + length / 2)
    if length > thickness * 1.5 and offset > 0 then
        Look.drawShapeAt('rectangle', cx, cy, length, thickness, thickness / 2, a, color, 0, layer)
    end
end

function Look.partPoint(part, px, py, bx, by, cos, sin)
    return bx + (part.x + px) * cos - (part.y + py) * sin, by + (part.x + px) * sin + (part.y + py) * cos
end

function Look.boxPoint(part, u, v, bx, by, cos, sin)
    local ca, sa = math.cos(part.angle), math.sin(part.angle)
    return Look.partPoint(part, u * ca - v * sa, u * sa + v * ca, bx, by, cos, sin)
end

-- The details of a material on a box, in the space of the box, so they turn with it.
function Look.boxDetail(part, material, bx, by, cos, sin, angle, ow, layer)
    local detail = material.detail
    local w, h = part.width, part.height
    local size = part.size
    if detail == 'crate' and size >= 24 then
        local frame = math.max(size * 0.16, ow * 1.2)
        local x, y = Look.boxPoint(part, 0, 0, bx, by, cos, sin)
        local iw, ih = w - frame * 2, h - frame * 2
        shape.borderColor = material.shade
        Look.drawShapeAt('rectangle', x, y, iw, ih, 1, angle, material.panel, math.max(1.2, ow * 0.45), layer)
        shape.borderColor = Look.ink
        local diagonal = math.sqrt(iw * iw + ih * ih)
        local brace = math.atan(-ih, iw)
        Look.drawShapeAt('rectangle', x, y, diagonal - frame * 0.6, frame * 0.85, 1, angle + brace, material.fill, 0, layer)
        local nail = math.max(1.2, size * 0.035)
        for _, corner in ipairs({{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}) do
            local nx, ny = Look.boxPoint(part, corner[1] * (w / 2 - frame / 2), corner[2] * (h / 2 - frame / 2), bx, by, cos, sin)
            Look.drawDot(nx, ny, nail, material.shade, layer)
        end
    elseif detail == 'planks' then
        local long, short = math.max(w, h), math.min(w, h)
        local alongX = w >= h
        if short >= 12 then
            for index, share in ipairs({-0.2, 0.22}) do
                local from, to = -long / 2 + long * (0.12 + 0.18 * index), long / 2 - long * (0.38 - 0.16 * index)
                local u1, v1, u2, v2 = from, share * short, to, share * short
                if not alongX then
                    u1, v1, u2, v2 = v1, u1, v2, u2
                end
                local x1, y1 = Look.boxPoint(part, u1, v1, bx, by, cos, sin)
                local x2, y2 = Look.boxPoint(part, u2, v2, bx, by, cos, sin)
                Look.drawLine(x1, y1, x2, y2, math.max(1, short * 0.06), material.shade, layer)
            end
        end
        if long >= 60 and short >= 10 then
            local nail = math.max(1.2, short * 0.07)
            for _, side in ipairs({-1, 1}) do
                local u, v = side * (long / 2 - short * 0.45), 0
                if not alongX then
                    u, v = v, u
                end
                local x, y = Look.boxPoint(part, u, v, bx, by, cos, sin)
                Look.drawDot(x, y, nail, material.shade, layer)
            end
        end
    elseif detail == 'rivets' and size >= 20 then
        local rivet = math.max(1.5, size * 0.05)
        local inset = ow + rivet * 2.2
        for _, corner in ipairs({{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}) do
            local x, y = Look.boxPoint(part, corner[1] * (w / 2 - inset), corner[2] * (h / 2 - inset), bx, by, cos, sin)
            Look.drawDot(x, y, rivet, material.shade, layer)
            Look.drawDot(x - rivet * 0.3, y - rivet * 0.3, rivet * 0.45, material.light, layer)
        end
    elseif detail == 'cracks' and size >= 24 then
        local seed = Look.hash(w, h)
        local u = (seed - 0.5) * w * 0.4
        local x1, y1 = Look.boxPoint(part, u, -h / 2 + ow, bx, by, cos, sin)
        local x2, y2 = Look.boxPoint(part, u + w * 0.08, -h / 2 + h * 0.28, bx, by, cos, sin)
        local x3, y3 = Look.boxPoint(part, u - w * 0.04, -h / 2 + h * 0.42, bx, by, cos, sin)
        local width = math.max(1.2, size * 0.035)
        Look.drawLine(x1, y1, x2, y2, width, material.shade, layer)
        Look.drawLine(x2, y2, x3, y3, width, material.shade, layer)
        local x4, y4 = Look.boxPoint(part, w / 2 - ow - w * 0.18, h / 2 - ow - h * 0.2, bx, by, cos, sin)
        Look.drawDot(x4, y4, math.max(1.5, size * 0.05), material.shade, layer)
    elseif detail == 'streaks' and size >= 16 then
        local width = math.max(1.5, size * 0.06)
        for _, share in ipairs({-0.28, -0.08}) do
            local x1, y1 = Look.boxPoint(part, w * share - size * 0.12, h * 0.18, bx, by, cos, sin)
            local x2, y2 = Look.boxPoint(part, w * share + size * 0.12, -h * 0.18, bx, by, cos, sin)
            Look.drawLine(x1, y1, x2, y2, width, material.light, layer)
        end
    elseif detail == 'bevel' and size >= 18 then
        local x, y = Look.boxPoint(part, 0, 0, bx, by, cos, sin)
        local frame = size * 0.2
        material.face = material.face or Look.mix(material.fill, material.light, 0.4)
        Look.drawShapeAt('rectangle', x, y, w - frame * 2, h - frame * 2, size * 0.1, angle, material.face, 0, layer)
        Look.boxHighlight(x, y, w - frame * 2, h - frame * 2, angle, size * 0.07, material.light, layer)
    end
end

function Look.drawBox(part, material, look, bx, by, cos, sin, rotation, layer)
    local x, y = Look.partPoint(part, 0, 0, bx, by, cos, sin)
    local angle = rotation + part.angle
    local w, h, size = part.width, part.height, part.size
    local ow = Look.outlineWidth(size)
    local s = math.min(math.max(size * 0.05, 0.6), 3.5)
    local k = ow + s * 1.5 + 0.4 * Look.pixel
    local radius = math.min(look.radius, size * 0.2)
    Look.drawShapeAt('rectangle', x, y, w, h, radius, angle, material.shade, ow, layer)
    if w > k * 2 and h > k * 2 then
        Look.drawShapeAt('rectangle', x - s, y - s, w - k * 2, h - k * 2, math.max(0, radius - k), angle, material.fill, 0, layer)
    end
    Look.boxDetail(part, material, bx, by, cos, sin, angle, ow, layer)
    -- A bevel lights its raised face instead of the edge.
    if material.detail ~= 'bevel' or size < 18 then
        Look.boxHighlight(x - s, y - s, w, h, angle, k, material.light, layer)
    end
end

-- A round body is lit the same way however it turns, and only its detail, such as the hub of a wheel or the spots of a ball, turns with it.
function Look.drawCircle(part, material, look, bx, by, cos, sin, rotation, layer)
    local x, y = Look.partPoint(part, 0, 0, bx, by, cos, sin)
    local r = part.radius
    local ow = Look.outlineWidth(part.size)
    local s = math.min(math.max(r * 0.09, 0.6), 4)
    local k = ow + s * 1.5 + 0.4 * Look.pixel
    Look.drawShapeAt('ellipse', x, y, r * 2, r * 2, 0, 0, material.shade, ow, layer)
    order.layer = layer
    if r > k then
        graphics2d.drawCircle(x - s, y - s, r - k, material.fill, order)
    end
    if look.spin and r > 8 then
        for spot = 0, 2 do
            local a = rotation + spot * math.pi * 2 / 3
            Look.drawDot(x + math.cos(a) * r * 0.5, y + math.sin(a) * r * 0.5, r * 0.17, material.light, layer)
        end
    end
    if material.hub then
        local hub = r * 0.48
        Look.drawShapeAt('ellipse', x, y, hub * 2, hub * 2, 0, 0, material.hubShade, math.max(1.2, ow * 0.7), layer)
        Look.drawShapeAt('ellipse', x - hub * 0.12, y - hub * 0.12, hub * 1.5, hub * 1.5, 0, 0, material.hub, 0, layer)
        for bolt = 0, 4 do
            local a = rotation + bolt * math.pi * 2 / 5
            Look.drawDot(x + math.cos(a) * hub * 0.55, y + math.sin(a) * hub * 0.55, math.max(1, hub * 0.13), material.hubShade, layer)
        end
    end
    if r > 6 then
        Look.drawShapeAt('ellipse', x - r * 0.36, y - r * 0.4, r * 0.5, r * 0.26, 0, -0.75, material.light, 0, layer)
    end
end

function Look.drawCapsule(part, material, look, bx, by, cos, sin, rotation, layer)
    local x, y = Look.partPoint(part, 0, 0, bx, by, cos, sin)
    local angle = rotation + part.angle
    local w, h, size = part.width, part.height, part.size
    local ow = Look.outlineWidth(size)
    local s = math.min(math.max(size * 0.07, 0.6), 3.5)
    local k = ow + s * 1.5 + 0.4 * Look.pixel
    Look.drawShapeAt('rectangle', x, y, w, h, h / 2, angle, material.shade, ow, layer)
    if h > k * 2 then
        Look.drawShapeAt('rectangle', x - s, y - s, w - k * 2, h - k * 2, h / 2 - k, angle, material.fill, 0, layer)
    end
    Look.boxHighlight(x - s, y - s, w, h, angle, k + h * 0.12, material.light, layer)
end

function Look.transform(source, target, bx, by, cos, sin, dx, dy)
    for index = 1, #source do
        local p, q = source[index], target[index]
        q[1], q[2] = bx + p[1] * cos - p[2] * sin + dx, by + p[1] * sin + p[2] * cos + dy
    end
end

-- The highlight of a polygon lies along the edge of its lit face that looks up the most, near its end toward the light, as on a box.
function Look.polygonHighlight(points, size, color, layer)
    local count = #points
    local wound = Look.signedArea(points) > 0 and 1 or -1
    local best, bestUp = nil, 0.5
    for index = 1, count do
        local a, b = points[index], points[index % count + 1]
        local dx, dy = b[1] - a[1], b[2] - a[2]
        local length = math.sqrt(dx * dx + dy * dy)
        local up = length > 1e-3 and dx * wound / length or 0
        if up > bestUp then
            best, bestUp = index, up
        end
    end
    if not best then
        return
    end
    local a, b = points[best], points[best % count + 1]
    if b[1] < a[1] then
        a, b = b, a
    end
    local dx, dy = b[1] - a[1], b[2] - a[2]
    local length = math.sqrt(dx * dx + dy * dy)
    local ux, uy = dx / length, dy / length
    local thickness = math.max(2 * Look.pixel, math.min(size * 0.09, 6))
    local span = math.min(length * 0.34, size * 0.8 + 24)
    if span < thickness * 1.5 then
        return
    end
    local along, inward = thickness + span / 2, thickness * 0.9
    local cx, cy = a[1] + ux * along - uy * inward, a[2] + uy * along + ux * inward
    Look.drawShapeAt('rectangle', cx, cy, span, thickness, thickness / 2, math.atan(uy, ux), color, 0, layer)
end

function Look.drawPolygon(part, material, look, bx, by, cos, sin, layer)
    local ow = Look.outlineWidth(part.size)
    local s = math.min(math.max(part.size * 0.05, 0.6), 3.5)
    local k = ow + s * 1.5 + 0.4 * Look.pixel
    if not part.inset or part.insetWidth ~= k then
        part.inset, part.insetWidth = Look.insetPoints(part.points, k), k
    end
    order.layer = layer
    Look.transform(part.points, part.world, bx, by, cos, sin, 0, 0)
    graphics2d.drawPolygon(part.world, material.shade, order)
    if part.size > k * 2 then
        Look.transform(part.inset, part.lit, bx, by, cos, sin, -s, -s)
        graphics2d.drawPolygon(part.lit, material.fill, order)
        Look.polygonHighlight(part.lit, part.size, material.light, layer)
    end
    local flat = part.flat
    for index, p in ipairs(part.world) do
        flat[index * 2 - 1], flat[index * 2] = p[1], p[2]
    end
    stroke.width, stroke.color, stroke.closed, stroke.layer = ow, Look.ink, true, layer
    graphics2d.drawStroke(flat, stroke)
end

function Look.drawLinePart(part, material, look, bx, by, cos, sin, layer)
    local world = part.world
    for index = 1, #part.points, 2 do
        local px, py = part.points[index], part.points[index + 1]
        world[index], world[index + 1] = bx + px * cos - py * sin, by + px * sin + py * cos
    end
    local width = look.thickness
    stroke.closed, stroke.layer = false, layer
    stroke.width, stroke.color = width + Look.outlineWidth(width * 3) * 2, Look.ink
    graphics2d.drawStroke(world, stroke)
    stroke.width, stroke.color = width, material.fill
    graphics2d.drawStroke(world, stroke)
end

local picture = {width = 0, height = 0, rotation = 0, layer = 0}

-- A picture fits a box about as wide as tall and a round body, and stretches over it so its painted outline lies on the edge of the shape.
function Look.drawPicture(part, material, bx, by, cos, sin, rotation, layer)
    local kind = part.kind
    local width, height = part.width, part.height
    if kind == 'circle' then
        width, height = part.radius * 2, part.radius * 2
    elseif kind ~= 'box' or width > height * 1.45 or height > width * 1.45 then
        return false
    end
    local x, y = Look.partPoint(part, 0, 0, bx, by, cos, sin)
    picture.width, picture.height = width / material.cover[1], height / material.cover[2]
    picture.rotation, picture.layer = rotation + (part.angle or 0), layer
    graphics2d.draw(material.texture, x, y, picture)
    return true
end

function Look.drawPart(part, material, look, bx, by, cos, sin, rotation, layer)
    if material.texture then
        if Look.drawPicture(part, material, bx, by, cos, sin, rotation, layer) then
            return
        end
        material = material.material
    end
    local kind = part.kind
    if kind == 'box' then
        Look.drawBox(part, material, look, bx, by, cos, sin, rotation, layer)
    elseif kind == 'circle' then
        Look.drawCircle(part, material, look, bx, by, cos, sin, rotation, layer)
    elseif kind == 'capsule' then
        Look.drawCapsule(part, material, look, bx, by, cos, sin, rotation, layer)
    elseif kind == 'polygon' then
        Look.drawPolygon(part, material, look, bx, by, cos, sin, layer)
    else
        Look.drawLinePart(part, material, look, bx, by, cos, sin, layer)
    end
end

-- Draws a dressed body where it is, at the layer of `drawOrder`. Bodies that are gone or were never dressed draw nothing.
function Look.draw(body, drawOrder)
    if not body.valid or type(body.data) ~= 'table' or not body.data.look then
        return
    end
    local look = body.data.look
    local layer = drawOrder and drawOrder.layer or 0
    local bx, by, rotation = body.x, body.y, body.rotation
    local cos, sin = math.cos(rotation), math.sin(rotation)
    for _, part in ipairs(look.parts) do
        Look.drawPart(part, look.material, look, bx, by, cos, sin, rotation, layer)
    end
end

function Look.drawAll(bodies, drawOrder)
    for _, body in ipairs(bodies) do
        Look.draw(body, drawOrder)
    end
end

-- Draws a line with the bold outline of the art, such as a rope, a cable or a rod between two points.
function Look.line(x1, y1, x2, y2, width, color, layer)
    local ow = math.min(Look.outlinePixels * Look.pixel * 0.8, width * 0.5)
    Look.drawLine(x1, y1, x2, y2, width + ow * 2, Look.ink, layer or 0)
    Look.drawLine(x1, y1, x2, y2, width, color, layer or 0)
end

local ropeStroke = {width = 1, texture = nil, textureMode = 'tile', textureLength = 1, join = 'round', cap = 'round', layer = 0}

-- Draws a braided rope through `points`, a list `{x1, y1, x2, y2, ...}`, `width` units thick, with its painted braid repeating along it.
function Look.rope(points, width, layer)
    if not ropeStroke.texture then
        ropeStroke.texture = assets.texture('sprites/images/rope.png', {filter = 'linear', wrap = 'repeat'})
    end
    ropeStroke.width, ropeStroke.textureLength, ropeStroke.layer = width, width * 512 / 44, layer or 0
    graphics2d.drawStroke(points, ropeStroke)
end

local coil = {}
local coilStroke = {width = 1, color = '#FFFFFFFF', join = 'round', cap = 'round', count = 2, layer = 0}
local springShades = {}

-- Draws a coil spring from one point to another with `coils` turns, which stretches and squeezes with the distance between them. The wire runs behind in the shade of its color and turns in front in its color, so it reads as a coil.
function Look.spring(x1, y1, x2, y2, width, coils, color, layer)
    color = color or '#FFA9BCD3'
    layer = layer or 0
    local dx, dy = x2 - x1, y2 - y1
    local length = math.max(math.sqrt(dx * dx + dy * dy), 1e-3)
    local ux, uy = dx / length, dy / length
    local nx, ny = -uy, ux
    local lead = length * 0.12
    local steps = coils * 2
    coil[1], coil[2] = x1, y1
    coil[3], coil[4] = x1 + ux * lead, y1 + uy * lead
    for index = 1, steps do
        local along = lead + (length - lead * 2) * (index - 0.5) / steps
        local side = (index % 2 == 1 and 1 or -1) * width / 2
        coil[index * 2 + 3], coil[index * 2 + 4] = x1 + ux * along + nx * side, y1 + uy * along + ny * side
    end
    local count = steps + 4
    coil[count * 2 - 3], coil[count * 2 - 2] = x2 - ux * lead, y2 - uy * lead
    coil[count * 2 - 1], coil[count * 2] = x2, y2

    local thickness = math.max(3 * Look.pixel, width * 0.2)
    local outlined = thickness + math.min(Look.outlinePixels * Look.pixel * 0.7, thickness * 0.8) * 2
    springShades[color] = springShades[color] or Look.mix(color, Look.ink, 0.4)
    coilStroke.count, coilStroke.layer = count, layer
    coilStroke.width, coilStroke.color = outlined, Look.ink
    graphics2d.drawStroke(coil, coilStroke)
    coilStroke.width, coilStroke.color = thickness, springShades[color]
    graphics2d.drawStroke(coil, coilStroke)
    for index = 1, steps - 1, 2 do
        local ax, ay, bx, by = coil[index * 2 + 3], coil[index * 2 + 4], coil[index * 2 + 5], coil[index * 2 + 6]
        Look.drawLine(ax, ay, bx, by, outlined, Look.ink, layer)
        Look.drawLine(ax, ay, bx, by, thickness, color, layer)
    end
end

local dash = {0, 0, 0, 0}
local dashStroke = {width = 1, color = '#FFFFFFFF', cap = 'round', dashes = {1, 1}, layer = 0}

-- Draws a dashed guide line, such as the path of a character or the pull of a joint, whose dashes keep their size on the screen.
function Look.dashed(x1, y1, x2, y2, color, layer)
    dash[1], dash[2], dash[3], dash[4] = x1, y1, x2, y2
    local unit = Look.pixel
    dashStroke.width, dashStroke.color, dashStroke.layer = 3 * unit, color or '#CC2F3352', layer or 0
    dashStroke.dashes[1], dashStroke.dashes[2] = 10 * unit, 8 * unit
    graphics2d.drawStroke(dash, dashStroke)
end

-- Draws a pin, a bolt or a pivot: a small metal disc with the bold outline.
function Look.pin(x, y, radius, layer, color)
    local ow = math.min(Look.outlinePixels * Look.pixel * 0.8, radius * 0.4)
    Look.drawShapeAt('ellipse', x, y, radius * 2, radius * 2, 0, 0, color or '#FFA9BCD3', ow, layer or 0)
    Look.drawDot(x - radius * 0.25, y - radius * 0.25, radius * 0.35, '#FFE9F2FB', layer or 0)
end

local block = {kind = 'box', x = 0, y = 0, angle = 0, width = 0, height = 0, size = 0}
local blockLook = {radius = 3}

-- Draws a rounded block of a material that no body holds, such as a support, a bracket or a frame, with the look of a dressed box. A block of a material with a painted surface, such as stone, shows that surface like a large shape, and keeps the shape it made for the same place and size, so a block that stays still makes no table after its first frame.
function Look.block(x, y, width, height, material, layer, rotation)
    rotation = rotation or 0
    local look = Look.material(material)
    if look.surface and math.min(width, height) >= Look.blockSurfaceSize then
        local key = string.format('%s %.1f %.1f %.1f %.1f %.3f', tostring(material), x, y, width, height, rotation)
        local shape = Look.blockShapes[key]
        if not shape then
            local cos, sin, hw, hh = math.cos(rotation), math.sin(rotation), width / 2, height / 2
            local points = {}
            for index, corner in ipairs({{-hw, -hh}, {hw, -hh}, {hw, hh}, {-hw, hh}}) do
                points[index] = {x + corner[1] * cos - corner[2] * sin, y + corner[1] * sin + corner[2] * cos}
            end
            shape = Look.newShape(points, look)
            shape.surfaceSize = Look.blockSurfaceSize
            Look.blockShapes[key] = shape
        end
        Look.drawShape(shape, layer)
        return
    end
    block.width, block.height, block.size = width, height, math.min(width, height)
    Look.drawPart(block, look, blockLook, x, y, math.cos(rotation), math.sin(rotation), rotation, layer or 0)
end

local disc = {kind = 'circle', x = 0, y = 0, radius = 0, size = 0}
local discLook = {}

-- Draws a disc of a material that no body holds, such as a roller or a hub of a machine, turned by `rotation`.
function Look.disc(x, y, radius, material, layer, rotation)
    disc.radius, disc.size = radius, radius * 2
    rotation = rotation or 0
    Look.drawPart(disc, Look.material(material), discLook, x, y, math.cos(rotation), math.sin(rotation), rotation, layer or 0)
end

-- Shapes at least this many world units across take the painted surface of their material, and blocks this many.
Look.surfaceSize = 90
Look.blockSurfaceSize = 30
-- The shapes of the still blocks of a painted surface, by their place and size.
Look.blockShapes = setmetatable({}, {__mode = 'v'})

-- Returns a polygon of a material that no body holds, in world units, such as a ramp or a rock face, which `Look.drawShape` draws every frame.
function Look.newShape(points, material)
    return {part = Look.polygonPart(points), material = Look.material(material), look = {}}
end

-- A large shape of a material with a painted surface shows it inside its rim, under its outline. A shape may lower the size from which it does with its own `surfaceSize`.
function Look.drawShape(shape, layer)
    local part, material = shape.part, shape.material
    layer = layer or 0
    if not material.surface or part.size < (shape.surfaceSize or Look.surfaceSize) then
        Look.drawPart(part, material, shape.look, 0, 0, 1, 0, 0, layer)
        return
    end
    local ow = Look.outlineWidth(part.size)
    local k = ow + 3 * Look.pixel
    if not part.inset or part.insetWidth ~= k then
        part.inset, part.insetWidth = Look.insetPoints(part.points, k), k
    end
    order.layer = layer
    graphics2d.drawPolygon(part.points, material.shade, order)
    Scenery.drawSurface(part.inset, material.surface, material.surfaceColor, layer)
    local flat = part.flat
    for index, p in ipairs(part.points) do
        flat[index * 2 - 1], flat[index * 2] = p[1], p[2]
    end
    stroke.width, stroke.color, stroke.closed, stroke.layer = ow, Look.ink, true, layer
    graphics2d.drawStroke(flat, stroke)
end

return Look
