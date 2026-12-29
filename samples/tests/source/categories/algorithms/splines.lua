-- The track of a race car as a Catmull-Rom, Bezier or B-spline curve through control points that the player drags, with points at even distances along it and the car at a steady speed.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local AlgorithmTest = require('categories.algorithms.algorithm-test')
local Art = require('categories.algorithms.art')
local Cover = require('categories.algorithms.cover')

local Splines = haylen.class('Splines', AlgorithmTest)

Splines.code = [[
local track = m.spline2d(points, {kind = 'catmullRom', closed = true})  -- Or 'bezier' and 'bSpline'.
local curve = track:sample(160)
local even = track:sampleByDistance(60)  -- A point every 60 units.
traveled = (traveled + 380 * dt) % track.length
local position, direction = track:pointAtDistance(traveled), track:tangentAtDistance(traveled)]]

local kPoints = {{-640, 90}, {-520, -250}, {-150, -250}, {-20, 80}, {230, -190}, {610, -220}, {520, 270}}
-- The road is this wide between its curbs, and the car this long.
local kRoad, kCurb, kCar = 92, 11, 104
-- The start line crosses the road this far along the curve, clear of the first control point.
local kStartLine = 130
local kPickDistance = 40
local kSpeed = 380

function Splines:enter()
    self:frame{
        hint = 'Drag the numbered control points to bend the track. The white dots lie at even distances along it. Bezier curves pass through every third point and bend toward the others, and a closed Bezier uses the first six points.',
        code = Splines.code,
        controls = {
            ui.formField{label = 'Curve', ui.radioGroup{id = 'kind', items = {{id = 'catmullRom', text = 'Catmull-Rom'}, {id = 'bezier', text = 'Bezier'}, {id = 'bSpline', text = 'B-spline'}}, selected = 'catmullRom', onChange = function(event) self:change('kind', event.selected) end}},
            ui.checkbox{id = 'closed', text = 'Closed curve', checked = true, onChange = function(event) self:change('closed', event.checked) end},
            ui.formField{label = 'Sample spacing', ui.slider{id = 'spacing', value = 60, min = 20, max = 200, step = 5, showValue = true, decimals = 0, onChange = function(event) self:change('spacing', event.value) end}},
        },
        focus = 'kind',
    }
    self.options = {kind = 'catmullRom', closed = true, spacing = 60}
    self.lawn, self.road = Cover('lawn'), Cover('asphalt')
    self.car = assets.texture('physics-2d/race-car.png', {filter = 'linear', mipmaps = true})
    self.points = {}
    for index, point in ipairs(kPoints) do
        self.points[index] = {point[1], point[2]}
    end
    self.traveled = 0
    self:rebuild()
end

function Splines:change(name, value)
    self.options[name] = value
    self:rebuild()
end

function Splines:rebuild()
    local options = self.options
    local points = self.points
    if options.kind == 'bezier' and options.closed then
        points = {table.unpack(self.points, 1, 6)}
    end
    self.spline = m.spline2d(points, {kind = options.kind, closed = options.closed})
    self.curve = self.spline:sample(160)
    self.samples = self.spline:sampleByDistance(options.spacing)

    -- The road is the curve grown to its width, closed when the curve is.
    local line = {}
    for index, point in ipairs(self.curve) do
        line[index] = point
    end
    if options.closed then
        line[#line + 1] = self.curve[1]
    end
    self.road:clear()
    self.road:addOutlines(m.polygon.stroke(line, kRoad, {join = 'round', cap = 'round'}))
end

function Splines:update(dt)
    Splines.super.update(self, dt)
    local pointer = self.pointer
    if pointer.pressed then
        self.dragged = nil
        for index, point in ipairs(self.points) do
            if math.abs(point[1] - pointer.worldX) < kPickDistance and math.abs(point[2] - pointer.worldY) < kPickDistance then
                self.dragged = index
            end
        end
    elseif not pointer.down then
        self.dragged = nil
    end
    if self.dragged then
        self.points[self.dragged] = {pointer.worldX, pointer.worldY}
        self:rebuild()
    end
    self.traveled = (self.traveled + kSpeed * dt) % self.spline.length
    self:status(string.format('The "%s" curve has %d segments, is %.0f units long and holds %d even samples.', self.spline.kind, self.spline.segmentCount, self.spline.length, #self.samples))
end

-- The track lies on the lawn with red and white curbs, the points at even distances as white dots along its middle and a line across its start.
function Splines:drawTrack()
    self.lawn:spread(-5)
    self.road.path:stroke(0, 0, {width = kCurb * 2 + 8, color = Art.outline, join = 'round', layer = 0})
    self.road.path:stroke(0, 0, {width = kCurb * 2, color = '#FFFFFFFF', join = 'round', layer = 1})
    self.road.path:stroke(0, 0, {width = kCurb * 2, color = '#FFF0473E', join = 'round', dashes = {30, 30}, layer = 2})
    self.road:draw(3, {})

    local start = self.spline:pointAtDistance(kStartLine)
    local across = self.spline:tangentAtDistance(kStartLine):perpendicular() * (kRoad / 2)
    local line = {start.x - across.x, start.y - across.y, start.x + across.x, start.y + across.y}
    graphics2d.drawStroke(line, {width = 20, color = '#FFFFFFFF', layer = 6})
    graphics2d.drawStroke(line, {width = 20, color = '#FF1E1B33', dashes = {kRoad / 8, kRoad / 8}, layer = 7})

    local samples = Cover.flat(self.samples)
    if #samples > 0 then
        graphics2d.drawPoints(samples, {radius = 7, color = '#FFFFFFFF', layer = 8})
    end
end

function Splines:draw(area)
    self:drawTrack()
    local polygon = Cover.flat(self.points)
    graphics2d.drawStroke(polygon, {width = 7, color = '#70301A10', closed = self.options.closed, join = 'round', layer = 9})
    graphics2d.drawStroke(polygon, {width = 4, color = '#FFFFD84A', closed = self.options.closed, join = 'round', dashes = {14, 10}, layer = 10})

    -- The car keeps a steady speed along the curve and points along it.
    local position = self.spline:pointAtDistance(self.traveled)
    local direction = self.spline:tangentAtDistance(self.traveled)
    local turn = math.atan(direction.y, direction.x)
    local height = kCar * self.car.height / self.car.width
    graphics2d.draw(self.car, position.x + 5, position.y + 8, {width = kCar, height = height, rotation = turn, color = '#60000010', layer = 11})
    graphics2d.draw(self.car, position.x, position.y, {width = kCar, height = height, rotation = turn, layer = 12})

    for index, point in ipairs(self.points) do
        local color = index == self.dragged and '#FFFFC93C' or '#FF2F86F6'
        graphics2d.drawShape({point[1] - 24, point[2] - 24, 48, 48}, {kind = 'ellipse', color = color, borderWidth = 5, borderColor = '#FFFFFFFF', layer = 13})
        graphics2d.drawText(nil, tostring(index), point[1], point[2], {size = 28, color = '#FFFFFFFF', anchor = {0.5, 0.5}, layer = 14})
    end
end

return Splines
