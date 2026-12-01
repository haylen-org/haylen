-- The base of the tests of 3D physics, which draw their worlds from the side in 2D: the camera looks along negative z, so the x of a body runs to the right and its y up, and a body draws as the outline of its turned bounds, or as a circle for a sphere. Most tests show a problem in a world on the left next to its solution in a world on the right, each world drawn around its own origin.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')

local Results = require('harness.results')
local Test = require('harness.test')

local SideView = haylen.class('SideView', Test)

-- The world the camera fits into the play area, in pixels, and how many pixels a meter takes unless a test sets its own `scale`.
SideView.view = {1600, 760}
SideView.scale = 80
SideView.halfOffset = 400

-- The height of the view, in pixels down from its middle, where the height 0 of a world draws, unless a test sets its own `lift`.
SideView.lift = 300

SideView.colors = {
    static = '#FF3A4258',
    body = '#FF8FB0FF',
    resting = '#FF6A7FB8',
    hot = '#FFF2B23A',
    good = '#FF6FDCA0',
    bad = '#FFFF8A84',
    soft = '#FFC9A0FF',
    water = '#AA3C7FD8',
    air = '#FF262B3D',
    edge = '#FF15172A',
}

SideView.problemPlate = '#F2C2362F'
SideView.solutionPlate = '#F2278A4F'

-- The eight corners of a box, as the choice of the lowest or highest bound along each axis.
SideView.corners = {
    {false, false, false}, {true, false, false}, {false, true, false}, {true, true, false},
    {false, false, true}, {true, false, true}, {false, true, true}, {true, true, true},
}

function SideView:frame(options)
    options.view = options.view or SideView.view
    SideView.super.frame(self, options)
end

-- The point of the side view of a position of a world drawn with its origin at `offset` pixels.
function SideView:project(position, offset)
    local scale = self.scale or SideView.scale
    return position.x * scale + (offset or 0), -position.y * scale + (self.lift or SideView.lift)
end

-- The convex hull of points of the plane, counter-clockwise, by the monotone chain.
function SideView.hull(points)
    table.sort(points, function(a, b) return a[1] < b[1] or (a[1] == b[1] and a[2] < b[2]) end)
    local function cross(o, a, b)
        return (a[1] - o[1]) * (b[2] - o[2]) - (a[2] - o[2]) * (b[1] - o[1])
    end
    local lower, upper = {}, {}
    for _, point in ipairs(points) do
        while #lower >= 2 and cross(lower[#lower - 1], lower[#lower], point) <= 0 do
            lower[#lower] = nil
        end
        lower[#lower + 1] = point
    end
    for index = #points, 1, -1 do
        local point = points[index]
        while #upper >= 2 and cross(upper[#upper - 1], upper[#upper], point) <= 0 do
            upper[#upper] = nil
        end
        upper[#upper + 1] = point
    end
    lower[#lower] = nil
    upper[#upper] = nil
    for _, point in ipairs(upper) do
        lower[#lower + 1] = point
    end
    return lower
end

-- Draws a body of a world drawn with its origin at `offset` pixels, in the color, with a dark edge.
function SideView:drawBody(body, color, offset)
    if not body.valid then
        return
    end
    local scale = self.scale or SideView.scale
    local shape = body.shape
    local bounds = shape.bounds
    if shape.kind == 'sphere' then
        local x, y = self:project(body.position, offset)
        local radius = bounds.max.x * scale
        graphics2d.drawCircle(x, y, radius, color, {layer = 2})
        graphics2d.drawRing(x, y, radius, 2, SideView.colors.edge, {layer = 3})
        local mark = body.rotation:rotate(m.vec3(radius * 0.7 / scale, 0, 0))
        graphics2d.drawLine(x, y, x + mark.x * scale, y - mark.y * scale, 2, SideView.colors.edge, {layer = 3})
        return
    end
    self:drawBox(body, bounds.min, bounds.max, color, offset, 2)
end

-- Draws the box from `min` to `max` in the space of the body, such as its bounds or one part of a compound, as the outline of its turned corners on the layer, with a dark edge on the layer above.
function SideView:drawBox(body, min, max, color, offset, layer)
    local position, rotation = body.position, body.rotation
    local points = {}
    for index, corner in ipairs(SideView.corners) do
        local point = m.vec3(corner[1] and max.x or min.x, corner[2] and max.y or min.y, corner[3] and max.z or min.z)
        local placed = position + rotation:rotate(point)
        local x, y = self:project(placed, offset)
        points[index] = {x, y}
    end
    local outline = SideView.hull(points)
    graphics2d.drawPolygon(outline, color, {layer = layer})
    graphics2d.drawPolyline(outline, 2, SideView.colors.edge, true, {layer = layer + 1})
end

-- Draws every body of the list in the color that `paint` gives it, or in the color of moving bodies.
function SideView:drawBodies(bodies, offset, paint)
    for _, body in ipairs(bodies) do
        local color = paint and paint(body) or (body.type == 'static' and SideView.colors.static or SideView.colors.body)
        self:drawBody(body, color, offset)
    end
end

-- Draws the edges of the faces of a soft body as lines, or a line through its vertices in turn for a rope, which has no faces, from the positions that the buffer holds.
function SideView:drawSoft(softBody, positions, offset, color)
    softBody:readPositions(positions)
    local faces = softBody.shape:faces()
    local scale = self.scale or SideView.scale
    local lift = self.lift or SideView.lift
    if #faces == 0 then
        for vertex = 1, softBody.vertexCount - 1 do
            local x1, y1 = positions[vertex * 3 - 2] * scale + offset, -positions[vertex * 3 - 1] * scale + lift
            local x2, y2 = positions[vertex * 3 + 1] * scale + offset, -positions[vertex * 3 + 2] * scale + lift
            graphics2d.drawLine(x1, y1, x2, y2, 4, color, {layer = 2})
        end
        return
    end
    for base = 1, #faces, 3 do
        for corner = 0, 2 do
            local first, second = faces[base + corner], faces[base + (corner + 1) % 3]
            local x1, y1 = positions[first * 3 - 2] * scale + offset, -positions[first * 3 - 1] * scale + lift
            local x2, y2 = positions[second * 3 - 2] * scale + offset, -positions[second * 3 - 1] * scale + lift
            graphics2d.drawLine(x1, y1, x2, y2, 1.5, color, {layer = 2})
        end
    end
end

-- Settles the check of `key` as passed or failed with its sentence, so a run of every test fails on a world that does not behave as the test shows. The checks go to the log with the code of the test.
function SideView:check(key, passed, name, detail)
    self.results = self.results or Results(self.entry.code)
    self.results:set(key, passed and 'pass' or 'fail', name, detail)
end

-- Draws the titles of the problem on the left half and the solution on the right one, with a dashed line between the halves.
function SideView:compare(problem, solution, y)
    local bounds = graphics2d.canvasBounds()
    graphics2d.drawStroke({0, bounds.y, 0, bounds.y + bounds.height}, {width = 3, color = '#B3FFFFFF', dashes = {14, 10}, cap = 'round', layer = 35})
    self:plate(problem, -SideView.halfOffset, y, SideView.problemPlate)
    self:plate(solution, SideView.halfOffset, y, SideView.solutionPlate)
end

-- Draws a line of text on a plate of the color, centered on the point of the view, about as wide as the letters of the text.
function SideView:plate(text, x, y, color)
    local width = #text * 11 + 24
    graphics2d.drawShape({x - width / 2, y - 20, width, 40}, {kind = 'rectangle', radius = 10, color = color, layer = 40})
    graphics2d.drawText(nil, text, x, y, {size = 22, color = '#FFFFFFFF', anchor = {0.5, 0.5}, layer = 41})
end

-- Draws the line of the ground of a half at the height in meters.
function SideView:ground(offset, height, width)
    local scale = self.scale or SideView.scale
    local y = -height * scale + (self.lift or SideView.lift)
    graphics2d.drawRect({offset - width * scale / 2, y, width * scale, 400}, SideView.colors.static, {layer = 1})
end

return SideView
