-- Lines and points in the world: a chart whose line shows its joints and its caps, with a pin at each corner, a globe of points inside a dashed orbit that marches, and a rope in meters that swings between two posts, whose points the test writes again in every frame. The person sets the width of the chart, how it joins and ends, its dashes and whether its width is in points of the screen or in meters, and a tap near a line, a pin or a point of the globe finds it by a threshold in points of the screen.
local collections = require('haylen.collections')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Stage3D = require('harness.stage3d')

local LinesAndPoints = haylen.class('LinesAndPoints', Stage3D)

LinesAndPoints.bounds = m.box3d({-2.3, 0, -0.7}, {2.3, 1.75, 0.7})
LinesAndPoints.yaw = math.rad(-14)
LinesAndPoints.pitch = math.rad(14)

LinesAndPoints.joins = {{id = 'round', text = 'Round'}, {id = 'miter', text = 'Miter'}, {id = 'bevel', text = 'Bevel'}}
LinesAndPoints.caps = {{id = 'round', text = 'Round'}, {id = 'butt', text = 'Butt'}, {id = 'square', text = 'Square'}}

-- The corners of the chart, which stands over the middle of the plinth, and the widths that the slider starts at, in points of the screen.
LinesAndPoints.corners = {m.vec3(-0.6, 0.45, 0), m.vec3(-0.35, 1.25, 0), m.vec3(-0.1, 0.75, 0), m.vec3(0.15, 1.5, 0), m.vec3(0.4, 0.6, 0), m.vec3(0.65, 1.05, 0)}
LinesAndPoints.width = 8

-- One point of the width stands for this many meters once the chart takes its width in meters.
LinesAndPoints.metersPerPoint = 0.008

-- The globe, the count of its points and the radius of the orbit around it.
LinesAndPoints.globe = {center = m.vec3(-1.6, 0.95, 0), radius = 0.45, count = 700, orbit = 0.6}

-- The rope hangs between the tops of two posts, sags in its middle and swings toward the camera and back.
LinesAndPoints.rope = {from = m.vec3(1.1, 1.35, 0), to = m.vec3(2.15, 1.35, 0), sag = 0.6, swing = 0.3, count = 33, width = 0.05}

-- How far a tap may land from the edge of a line or a point, in points of the screen.
LinesAndPoints.reach = 14

-- What the card shows after the line of the chart, which follows the controls.
LinesAndPoints.code = [[
local pins = world:addPoints({points = corners, size = 18, pickable = true})
local orbit = world:addLines({points = circle, closed = true, width = 2, dashes = {8, 6}})
local rope = world:addLines({width = 0.05, screenSize = false, lit = true, castsShadows = true})
orbit.dashOffset = -time * 14         -- The dashes march.
rope:setData({points = positions})    -- A float buffer, written in every frame.
local hit = world:raycast(camera:ray(x, y), {camera = camera, screenThreshold = 14})
if hit and hit.part == chart then print('Segment ' .. hit.triangle) end]]

function LinesAndPoints:enter()
    self.time = 0
    self.style = {width = LinesAndPoints.width, join = 'round', cap = 'round', dashed = false, inMeters = false}
    self.foundText = 'Tap a line or a point to find it'
    self:look({bounds = LinesAndPoints.bounds, yaw = LinesAndPoints.yaw, pitch = LinesAndPoints.pitch})
    self:ground()
    self.world = self:renderWorld()
    self:buildGlobe()
    self:buildChart()
    self:buildRope()
    self.mark = self.world:addPoints({points = {m.vec3(0, 0, 0)}, size = 16, color = Stage3D.palette.bad.color, depthTest = false, visible = false})

    self:styleChart({})
    self:legend({{'accent', 'In points of the screen'}, {'wood', 'In meters'}, {'bad', 'Found'}})
    self:frame({
        hint = 'Zoom in and out: a width in points of the screen stays the same at any distance, as the lines of a map do, and a width in meters grows as you come closer, as the rope does.',
        act = 'Find a line or a point',
        controls = {
            ui.formField{label = 'Width of the chart', ui.slider{id = 'width', min = 1, max = 24, step = 1, value = LinesAndPoints.width, showValue = true, onChange = function(event) self:styleChart({width = event.value}) end}},
            ui.formField{label = 'Joints', ui.stepper{id = 'join', items = LinesAndPoints.joins, selected = 'round', wrap = true, onChange = function(event) self:styleChart({join = event.selected}) end}},
            ui.formField{label = 'Ends', ui.stepper{id = 'cap', items = LinesAndPoints.caps, selected = 'round', wrap = true, onChange = function(event) self:styleChart({cap = event.selected}) end}},
            ui.toggle{id = 'dashes', text = 'Dash the chart', onChange = function(event) self:styleChart({dashed = event.checked}) end},
            ui.toggle{id = 'meters', text = 'Width in meters', onChange = function(event) self:styleChart({inMeters = event.checked}) end},
        },
        focus = 'width',
    })
end

-- The points lie on a sphere in even steps of height along a spiral, so they cover it evenly, and their colors blend from the foot to the top.
function LinesAndPoints:buildGlobe()
    local globe = LinesAndPoints.globe
    local low, high = m.color(Stage3D.palette.body.color), m.color(Stage3D.palette.good.color)
    local turn = math.pi * (3 - math.sqrt(5))
    local points, colors, sizes = {}, {}, {}
    for index = 1, globe.count do
        local share = (index - 0.5) / globe.count
        local y = 1 - 2 * share
        local ring = math.sqrt(1 - y * y)
        points[index] = m.vec3(math.cos(index * turn) * ring, y, math.sin(index * turn) * ring) * globe.radius
        colors[index] = {r = high.r + (low.r - high.r) * share, g = high.g + (low.g - high.g) * share, b = high.b + (low.b - high.b) * share, a = 1}
        sizes[index] = index % 7 == 0 and 7 or 4
    end
    self.points = self.world:addPoints({points = points, colors = colors, sizes = sizes, pickable = true, transform = m.compose(globe.center)})

    local circle = {}
    for index = 1, 72 do
        local angle = (index - 1) / 72 * math.pi * 2
        circle[index] = m.vec3(math.cos(angle) * globe.orbit, 0, math.sin(angle) * globe.orbit)
    end
    self.orbitLine = self.world:addLines({points = circle, closed = true, width = 2.5, dashes = {8, 6}, color = Stage3D.palette.accent.color, pickable = true, transform = m.compose(globe.center, m.fromAxisAngle(m.vec3(0, 0, 1), 0.35))})

    local height = globe.center.y - globe.radius - 0.03
    local stand = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = 0.05, bottomRadius = 0.16, height = height, radialSegments = 48}))
    self.world:add({mesh = stand, materials = {self:material('scenery')}, transform = m.compose({globe.center.x, height / 2, globe.center.z})})
end

function LinesAndPoints:buildChart()
    self.chart = self.world:addLines({points = LinesAndPoints.corners, width = LinesAndPoints.width, join = 'round', cap = 'round', color = Stage3D.palette.accent.color, pickable = true})
    self.pins = self.world:addPoints({points = LinesAndPoints.corners, size = 18, color = Stage3D.palette.soft.color, pickable = true, renderOrder = 1})
end

function LinesAndPoints:buildRope()
    local rope = LinesAndPoints.rope
    local post = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = 0.045, bottomRadius = 0.06, height = rope.from.y + 0.08, radialSegments = 32}))
    for _, top in ipairs({rope.from, rope.to}) do
        self.world:add({mesh = post, materials = {self:material('scenery')}, transform = m.compose({top.x, (top.y + 0.08) / 2, top.z})})
    end
    self.positions = collections.newFloatBuffer(rope.count * 3)
    self.ropeLine = self.world:addLines({width = rope.width, screenSize = false, lit = true, castsShadows = true, color = Stage3D.palette.wood.color, pickable = true})
    self:swingRope()
end

-- Writes the points of the rope as they hang now. The rope swings around the line between its ends, so it keeps its length.
function LinesAndPoints:swingRope()
    local rope = LinesAndPoints.rope
    local angle = math.sin(self.time * 1.7) * rope.swing
    local down, toward = -math.cos(angle) * rope.sag, math.sin(angle) * rope.sag
    for index = 0, rope.count - 1 do
        local share = index / (rope.count - 1)
        local depth = 4 * share * (1 - share)
        self.positions[index * 3 + 1] = rope.from.x + (rope.to.x - rope.from.x) * share
        self.positions[index * 3 + 2] = rope.from.y + down * depth
        self.positions[index * 3 + 3] = rope.from.z + toward * depth
    end
    self.ropeLine:setData({points = self.positions})
end

-- Takes the changes of the person, and gives the chart its joints, its ends, its width and its dashes in the unit that it shows, with the color of that unit in the legend, while the card shows the same options.
function LinesAndPoints:styleChart(changes)
    local style = self.style
    for key, value in pairs(changes) do
        style[key] = value
    end
    local unit = style.inMeters and LinesAndPoints.metersPerPoint or 1
    self.chart.join = style.join
    self.chart.cap = style.cap
    self.chart.screenSize = not style.inMeters
    self.chart.width = style.width * unit
    self.chart.dashes = style.dashed and {24 * unit, 12 * unit} or {}
    self.chart.color = Stage3D.palette[style.inMeters and 'wood' or 'accent'].color

    local options = string.format("points = corners, width = %g, join = '%s', cap = '%s'", style.width * unit, style.join, style.cap)
    options = style.dashed and string.format('%s, dashes = {%g, %g}', options, 24 * unit, 12 * unit) or options
    options = style.inMeters and options .. ', screenSize = false' or options
    self:setCode(string.format('local chart = world:addLines({%s, pickable = true})\n%s', options, LinesAndPoints.code))
end

-- A ray that passes beside the middle of the first segment of the chart meets it only with a threshold that reaches it. A ray meets lines where the last frame drew them, so the check waits for the first frame that draws the view.
function LinesAndPoints:check()
    if self.results or not self:hasDrawn() then
        return
    end
    self.results = Results(self.entry.code)
    local from, to = LinesAndPoints.corners[1], LinesAndPoints.corners[2]
    local along = (to - from):normalized()
    local beside = (from + to) * 0.5 + m.vec3(-along.y, along.x, 0) * 0.12
    local ray = m.ray3d(beside + m.vec3(0, 0, 2), m.vec3(0, 0, -1))
    local alone, near = self.world:raycast(ray), self.world:raycast(ray, {threshold = 0.2})
    local found = not alone and near and near.part == self.chart and near.triangle == 1
    self.results:set('threshold', found and 'pass' or 'fail', 'A threshold finds the line beside the ray', found and 'The ray alone passes the chart, and a threshold of 0.2 meters finds its first segment.' or 'The ray should find the first segment of the chart only with its threshold.')
end

-- The automatic run waits for the check.
function LinesAndPoints:hasPendingSteps()
    return self.results == nil
end

-- The name of what a ray found, with the number of the segment or of the point.
function LinesAndPoints:nameOf(hit)
    if hit.part == self.chart then
        return string.format('segment %d of the chart', hit.triangle)
    elseif hit.part == self.pins then
        return string.format('pin %d', hit.triangle)
    elseif hit.part == self.points then
        return string.format('point %d of the globe', hit.triangle)
    elseif hit.part == self.orbitLine then
        return string.format('segment %d of the orbit', hit.triangle)
    end
    return string.format('segment %d of the rope', hit.triangle)
end

function LinesAndPoints:act(ray)
    local hit = self.world:raycast(ray, {camera = self:eye(), screenThreshold = LinesAndPoints.reach})
    self.mark.visible = hit ~= nil and hit.part ~= nil
    if self.mark.visible then
        self.mark.transform = m.compose(hit.point)
        self.foundText = string.format('Found %s at %.2f m', self:nameOf(hit), hit.distance)
    else
        self.foundText = string.format('Nothing lies within %d points of the tap', LinesAndPoints.reach)
    end
end

function LinesAndPoints:update(dt)
    LinesAndPoints.super.update(self, dt)
    self:check()
    self.time = self.time + dt
    self.points.transform = m.compose(LinesAndPoints.globe.center, m.fromAxisAngle(m.up(), self.time * 0.25))
    self.orbitLine.dashOffset = -self.time * 14
    self:swingRope()
    self:status(self.foundText)
end

return LinesAndPoints
