-- The images of the buttons that the car draws over the map of the car display, which the engine renders in the look of the app, for the day and the night of the car, and the plugin `rides-car` hands to the map template. CarPlay takes buttons only from its templates, so these images are the one part of the buttons that the app draws.
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')
local scene = require('haylen.scene')

local Style = require('style')

local CarButtons = haylen.class('CarButtons')

-- The kinds of buttons with the side of their images in points. CarPlay shows a map button as its image whole, so its image is a round badge in the colors of the map, and tints the image of a button of its navigation bar like its own symbols, so that image is the glyph alone, whose shape is all that shows. Android Auto and Android Automotive OS draw every button themselves and tint every image, so there a map button is its glyph alone too.
CarButtons.kinds = {
    map = {points = 30, glyph = 0.71, badge = haylen.platform ~= 'android'},
    bar = {points = 24, glyph = 0.85, badge = false},
}
-- Every button with its kind and the glyph it shows.
CarButtons.buttons = {
    {name = 'zoomIn', kind = 'map', glyph = 'plus'},
    {name = 'zoomOut', kind = 'map', glyph = 'minus'},
    {name = 'pan', kind = 'map', glyph = 'pan'},
    {name = 'routes', kind = 'bar', glyph = 'routes'},
    {name = 'close', kind = 'bar', glyph = 'cross'},
    {name = 'recenter', kind = 'bar', glyph = 'arrow'},
    {name = 'end', kind = 'bar', glyph = 'stop'},
}
CarButtons.styles = {'light', 'dark'}
-- The colors of the badges and the glyphs, which follow the look of the app and the palettes of the map: a white badge with an ink outline and an ink glyph by day, and a dark badge with a yellow glyph by night.
CarButtons.palettes = {
    light = {badge = '#FFFFFFFF', outline = Style.color.ink, glyph = Style.color.ink, bar = '#FFFFFFFF', shadow = '#5515161A'},
    dark = {badge = '#FF24262C', outline = '#FF4A4D56', glyph = Style.color.yellow, bar = '#FFFFFFFF', shadow = '#99000000'},
}

-- The arrow of the car on the map, in sizes from its middle.
CarButtons.arrowShape = {{0, -0.62}, {0.46, 0.48}, {0, 0.24}, {-0.46, 0.48}}

-- The outline of a cross turned by an eighth of a turn, in points from its middle, which the glyph of the end of the guidance cuts out of its disc.
CarButtons.cross = {}
for arm = 0, 3 do
    local angle = math.pi * 0.25 + arm * math.pi * 0.5
    local cosine, sine = math.cos(angle), math.sin(angle)
    for _, corner in ipairs({{1.6, -1.6}, {6.4, -1.6}, {6.4, 1.6}}) do
        CarButtons.cross[#CarButtons.cross + 1] = {corner[1] * cosine - corner[2] * sine, corner[1] * sine + corner[2] * cosine}
    end
end

-- Makes the images of the buttons of the plugin `car`, whose reads and encodings live as long as `owner`.
function CarButtons:init(owner, car)
    self.owner, self.car = owner, car
    self.scale, self.pending, self.camera = nil, nil, graphics2d.newCamera()
    self.shape = {kind = 'ellipse', borderWidth = 0}
    self.bar = {radius = 0, rotation = 0}
    self.rect = {0, 0, 0, 0}
    self.points = {}
    for index = 1, #CarButtons.arrowShape do
        self.points[index] = {0, 0}
    end
    self.triangle = {{0, 0}, {0, 0}, {0, 0}}
    self.path = graphics2d.newPath()
    self.stroke = {width = 0, cap = 'round', join = 'round'}
    self.fill = {fillRule = 'evenOdd'}
    self.colors = {}
    for style, palette in pairs(CarButtons.palettes) do
        self.colors[style] = {}
        for name, value in pairs(palette) do
            self.colors[style][name] = m.color(value)
        end
    end
end

-- Asks for the images at `scale` pixels in a point, the scale of the car display, which the next frame renders once.
function CarButtons:request(scale)
    if scale ~= self.scale then
        self.scale, self.pending = scale, scale
    end
end

-- Returns the side of the images of a kind in pixels.
function CarButtons:imageSize(kind)
    return math.ceil(CarButtons.kinds[kind].points * self.scale)
end

-- Renders every image of every style into one target, a row for each style, reads it back and hands the plugin one PNG file for each image. It runs in the render of the scene, once after each request.
function CarButtons:render()
    if not self.pending then
        return
    end

    self.pending = nil
    local cell = self:imageSize('map')
    local target = graphics.newRenderTarget(cell * #CarButtons.buttons, cell * #CarButtons.styles, {filter = 'linear'})
    local camera = self.camera
    camera.x, camera.y = target.width * 0.5, target.height * 0.5
    graphics2d.beginTarget(target, camera)
    for row, style in ipairs(CarButtons.styles) do
        for column, button in ipairs(CarButtons.buttons) do
            self:drawButton(button, self.colors[style], (column - 1) * cell, (row - 1) * cell)
        end
    end

    local read = graphics.readTargetAsync(target)
    local scale = self.scale
    scene.spawn(self.owner, function()
        local atlas = read:await()
        local images = {}
        for row, style in ipairs(CarButtons.styles) do
            for column, button in ipairs(CarButtons.buttons) do
                local size = self:imageSize(button.kind)
                local image = atlas:crop({(column - 1) * cell, (row - 1) * cell, size, size})
                images[#images + 1] = {name = button.name, style = style, png = image:encodePngAsync():await()}
            end
        end
        self.car.setButtonImagesAsync(scale, images)
    end)
end

-- Draws one button in its cell, in points of the cell: a map button as a round badge with a soft shadow and a bold outline under its glyph, and a button of the bar as its glyph alone.
function CarButtons:drawButton(button, colors, left, top)
    local scale, kind = self.scale, CarButtons.kinds[button.kind]
    local half = kind.points * 0.5 * scale
    local x, y = left + half, top + half
    local glyph = colors.bar
    if kind.badge then
        local radius = half - 1.5 * scale
        local shape, rect = self.shape, self.rect
        rect[1], rect[2], rect[3], rect[4] = x - radius, y - radius + scale, radius * 2, radius * 2
        shape.color, shape.borderWidth, shape.softness = colors.shadow, 0, 2 * scale
        graphics2d.drawShape(rect, shape)
        rect[2] = y - radius
        shape.color, shape.softness = colors.badge, 0
        shape.borderWidth, shape.borderColor = 1.5 * scale, colors.outline
        graphics2d.drawShape(rect, shape)
        glyph = colors.glyph
    end

    local unit = scale * kind.glyph
    if button.glyph == 'plus' then
        self:drawBar(x, y, 17, 0, unit, glyph)
        self:drawBar(x, y, 17, math.pi * 0.5, unit, glyph)
    elseif button.glyph == 'minus' then
        self:drawBar(x, y, 17, 0, unit, glyph)
    elseif button.glyph == 'cross' then
        self:drawBar(x, y, 20, math.pi * 0.25, unit, glyph)
        self:drawBar(x, y, 20, -math.pi * 0.25, unit, glyph)
    elseif button.glyph == 'stop' then
        self:drawStop(x, y, unit, glyph)
    elseif button.glyph == 'pan' then
        self:drawPan(x, y, unit, glyph)
    elseif button.glyph == 'arrow' then
        self:drawArrow(x, y + unit, 24, unit, glyph)
    else
        self:drawRoute(x, y, unit, glyph)
    end
end

-- A rounded bar of `length` points through the middle, turned by `angle`.
function CarButtons:drawBar(x, y, length, angle, scale, color)
    local rect, bar = self.rect, self.bar
    local thick = 4.5 * scale
    rect[1], rect[2], rect[3], rect[4] = x - length * 0.5 * scale, y - thick * 0.5, length * scale, thick
    bar.radius, bar.rotation, bar.color = thick * 0.5, angle, color
    graphics2d.drawShape(rect, bar)
end

-- Four arrowheads that point away from a dot, the sign of moving the map.
function CarButtons:drawPan(x, y, scale, color)
    local triangle = self.triangle
    for side = 0, 3 do
        local angle = side * math.pi * 0.5
        local dx, dy = math.cos(angle), math.sin(angle)
        triangle[1][1], triangle[1][2] = x + dx * 13 * scale, y + dy * 13 * scale
        triangle[2][1], triangle[2][2] = x + (dx * 7.5 - dy * 5) * scale, y + (dy * 7.5 + dx * 5) * scale
        triangle[3][1], triangle[3][2] = x + (dx * 7.5 + dy * 5) * scale, y + (dy * 7.5 - dx * 5) * scale
        graphics2d.drawPolygon(triangle, color)
    end
    graphics2d.drawCircle(x, y, 2.6 * scale, color)
end

-- The arrow of the car on the map, pointing up, the sign of following the car again.
function CarButtons:drawArrow(x, y, size, scale, color)
    local points = self.points
    for index, point in ipairs(CarButtons.arrowShape) do
        points[index][1], points[index][2] = x + point[1] * size * scale, y + point[2] * size * scale
    end
    graphics2d.drawPolygon(points, color)
end

-- A road that winds from a dot to a pin, the sign of the routes, with the hole of the pin cut out.
function CarButtons:drawRoute(x, y, scale, color)
    local path = self.path
    path:clear()
    path:moveTo(-9 * scale, 10 * scale)
    path:cubicTo(-9 * scale, -1 * scale, 7 * scale, 9 * scale, 7 * scale, -2 * scale)
    self.stroke.width, self.stroke.color = 3.5 * scale, color
    path:stroke(x, y, self.stroke)
    graphics2d.drawCircle(x - 9 * scale, y + 10 * scale, 3.4 * scale, color)

    path:clear()
    path:moveTo(7 * scale, 2 * scale)
    path:lineTo(1.6 * scale, -6.4 * scale)
    path:arc(7 * scale, -9 * scale, 6 * scale, math.pi * 0.86, math.pi * 1.28)
    path:close()
    path:arc(7 * scale, -9 * scale, 2.3 * scale, 0, math.pi * 2)
    path:close()
    self.fill.color = color
    path:fill(x, y, self.fill)
end

-- A disc with a cross cut out, the sign of ending the guidance.
function CarButtons:drawStop(x, y, scale, color)
    local path = self.path
    path:clear()
    path:arc(0, 0, 12 * scale, 0, math.pi * 2)
    path:close()
    for index, corner in ipairs(CarButtons.cross) do
        local px, py = corner[1] * scale, corner[2] * scale
        if index == 1 then
            path:moveTo(px, py)
        else
            path:lineTo(px, py)
        end
    end
    path:close()
    self.fill.color = color
    path:fill(x, y, self.fill)
end

return CarButtons
