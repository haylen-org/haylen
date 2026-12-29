-- The rays of a lighthouse over the sea at dusk against everything that lies in it: the nearest hit on a raft, islands and breakwaters, the segments that a ray pierces, bounces, a fan of rays, a cast through the cells of a floating store and one through the boxes of boats in an AABB tree, all without a physics world.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local profiler = require('haylen.debug')
local spatial2d = require('haylen.spatial2d')
local ui = require('haylen.ui')

local AlgorithmTest = require('categories.algorithms.algorithm-test')
local Art = require('categories.algorithms.art')
local Cover = require('categories.algorithms.cover')
local Props = require('categories.algorithms.props')

local Raycasts = haylen.class('Raycasts', AlgorithmTest)

Raycasts.code = [[
local ray = m.ray2dBetween({-700, 0}, {900, 0})
local hit = ray:cast(m.circle2d({-180, 200}, 80))  -- A hit table or nil.
local pierced = ray:castSegmentsAll(walls, {limit = 4})  -- The first four segments it crosses.
local bounces, finish = m.ray2d(from, {1, -0.4}, 5000):bounce(walls, 10)
local fan = m.ray2d(from, {1, 0}, 1200):castFan(walls, math.rad(80), 41)  -- A hit or false per ray.
local cell = spatial2d.raycastGrid(cells, from, to, 32)  -- The hit also has its column and row.
local boxes = tree:raycast(m.ray2dBetween(from, to), {limit = 3})]]

local kOrigin = {-700, 0}
local kLength = 1600
local kRect = {-420, -300, 140, 90}
local kCircle = {center = {-180, 200}, radius = 80}
local kPolygon = {{-40, -220}, {60, -120}, {10, 0}, {-100, -60}}
local kChain = {{100, 380}, {200, 250}, {300, 330}, {400, 220}}
local kWalls = {{{-500, -400}, {-500, -120}}, {{-300, 100}, {-60, 360}}, {{150, -380}, {300, -150}}}
local kFrame = {-780, -420, 1560, 840}
-- Where the ray aims while the pointer is away from the play area: at the circle, past the rectangle.
local kAim = {-180, 200}
-- The boat in its image, whose bow points up.
local kBoat = {77, 14, 103, 228}
local kGrid = {columns = 12, rows = 16, cell = 32, x = 380, y = -256}
-- Every kind of shape has a caption by it, so each cast names what it reads.
local kCaptions = {
    {'Rectangle', -350, -184},
    {'Circle', -180, 308},
    {'Polygon', 10, 36},
    {'Chain', 250, 396},
    {'Walls', -500, -92},
    {'Grid of cells', 572, -284},
    {'Boxes of an AABB tree', -40, -384},
}
-- The breakwaters along the walls and the chain are this thick, and the grass of an island starts this far inside its beach.
local kBreakwater, kBeach = 18, 14
local kDusk = '#FF7C8CC4'
local kModes = {
    {id = 'closest', text = 'Closest of every shape'},
    {id = 'pierce', text = 'Pierce four segments'},
    {id = 'bounce', text = 'Bounce off everything'},
    {id = 'fan', text = 'Fan of rays'},
    {id = 'grid', text = 'Through grid cells'},
    {id = 'tree', text = 'Boxes of an AABB tree'},
}

-- Every shape as the segments of its outline, inside the walls of the stage, which the segment casts, bounces and fans read.
function Raycasts.outline(points, closed, segments)
    for index = 1, #points - (closed and 0 or 1) do
        segments[#segments + 1] = {points[index], points[index % #points + 1]}
    end
end

function Raycasts.allSegments()
    local segments = {}
    local x, y, w, h = kFrame[1], kFrame[2], kFrame[3], kFrame[4]
    Raycasts.outline({{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}}, true, segments)
    for _, wall in ipairs(kWalls) do
        segments[#segments + 1] = wall
    end
    x, y, w, h = kRect[1], kRect[2], kRect[3], kRect[4]
    Raycasts.outline({{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}}, true, segments)
    local circle = {}
    for index = 0, 23 do
        local angle = index / 24 * math.pi * 2
        circle[#circle + 1] = {kCircle.center[1] + math.cos(angle) * kCircle.radius, kCircle.center[2] + math.sin(angle) * kCircle.radius}
    end
    Raycasts.outline(circle, true, segments)
    Raycasts.outline(kPolygon, true, segments)
    Raycasts.outline(kChain, false, segments)
    return segments
end

function Raycasts:enter()
    self:frame{
        hint = 'Aim the light of the lighthouse with the pointer. Q and E or the shoulder buttons switch the cast. The closest cast asks every shape and keeps the nearest hit.',
        code = Raycasts.code,
        controls = {
            ui.radioGroup{id = 'mode', items = kModes, selected = 'closest', onChange = function(event) self.mode = event.selected end},
        },
        focus = 'mode',
    }
    self.mode = 'closest'
    self.segments = Raycasts.allSegments()
    self.frameSegments = {}
    local x, y, w, h = kFrame[1], kFrame[2], kFrame[3], kFrame[4]
    Raycasts.outline({{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}}, true, self.frameSegments)
    self.random = m.random(109)
    self.cells = spatial2d.newCellGrid(kGrid.columns, kGrid.rows)
    for _ = 1, 50 do
        self.cells:set(self.random:integer(0, kGrid.columns - 1), self.random:integer(0, kGrid.rows - 1), 1)
    end
    self.tree = spatial2d.newAabbTree()
    for index = 1, 12 do
        local x, y = -250 + (index % 4) * 110 + self.random:range(-20, 20), -340 + (index // 4) * 40 + self.random:range(-10, 10)
        local length = self.random:range(36, 70)
        local box = {x, y, length, length * kBoat[3] / kBoat[4]}
        self.tree:set({id = index, box = box}, box)
    end
    self.cast = {rays = {}}
    self.art, self.props = Art(), Props()
    self.boat = assets.texture('interface/images/boat-top.png', {filter = 'linear', mipmaps = true})
    self.crate = assets.texture('physics-2d/crate.png', {filter = 'linear', mipmaps = true})
    self:buildSea()
end

-- Gives the shapes that the rays read their ground: the circle and the polygon are islands, the walls and the chain breakwaters of stone and the rectangle a raft of planks.
function Raycasts:buildSea()
    self.sea, self.beach, self.grass = Cover('water'), Cover('sand'), Cover('lawn')
    self.breakwaters, self.raft = Cover('rock'), Cover('planks')
    local circle = {}
    for index = 0, 47 do
        local angle = index / 48 * m.tau
        circle[#circle + 1] = {kCircle.center[1] + math.cos(angle) * kCircle.radius, kCircle.center[2] + math.sin(angle) * kCircle.radius}
    end
    for _, island in ipairs({circle, kPolygon}) do
        self.beach:addOutlines(m.polygon.offset(island, 0))
        self.grass:addOutlines(m.polygon.offset(island, -kBeach))
    end
    for _, line in ipairs({kWalls[1], kWalls[2], kWalls[3], kChain}) do
        self.breakwaters:addOutlines(m.polygon.stroke(line, kBreakwater, {join = 'round', cap = 'round'}))
    end
    self.raft:addOutlines(Cover.rounded(kRect, 1))
end

function Raycasts:ends()
    local x, y = self:aim(kAim[1], kAim[2])
    local dx, dy = x - kOrigin[1], y - kOrigin[2]
    local length = math.max(math.sqrt(dx * dx + dy * dy), 1)
    local to = {kOrigin[1] + dx / length * kLength, kOrigin[2] + dy / length * kLength}
    local edge = m.ray2dBetween(kOrigin, to):castSegments(self.frameSegments)
    return kOrigin, edge and {edge.point.x, edge.point.y} or to, {dx / length, dy / length}
end

-- Each mode returns the rays to draw, as a start, an end and an optional hit, the hit points and a summary.
local casts = {}

function casts.closest(test)
    local from, to = test:ends()
    local best, name
    local ray = m.ray2dBetween(from, to)
    local hits = {rectangle = ray:cast(m.rect2d(kRect)), circle = ray:cast(m.circle2d(kCircle.center, kCircle.radius)), polygon = ray:castPolygon(kPolygon), chain = ray:castChain(kChain), wall = ray:castSegments(kWalls)}
    for shape, hit in pairs(hits) do
        if best == nil or hit.distance < best.distance then
            best, name = hit, shape
        end
    end
    return {rays = {{from, to, best}}, summary = best and string.format('The ray hits the %s %.0f units away', name, best.distance) or 'The ray reaches the frame without a hit'}
end

function casts.pierce(test)
    local from, to = test:ends()
    local hits = m.ray2dBetween(from, to):castSegmentsAll(test.segments, {limit = 4})
    return {rays = {{from, to}}, points = hits, summary = string.format('The ray pierces %d segments', #hits)}
end

function casts.bounce(test)
    local _, _, direction = test:ends()
    local hits, finish = m.ray2d(kOrigin, direction, 5000):bounce(test.segments, 10)
    local rays, start = {}, kOrigin
    for _, hit in ipairs(hits) do
        rays[#rays + 1] = {start, {hit.point.x, hit.point.y}, hit}
        start = {hit.point.x, hit.point.y}
    end
    rays[#rays + 1] = {start, {finish.x, finish.y}}
    return {rays = rays, summary = string.format('The ray bounces %d times', #hits)}
end

function casts.fan(test)
    local _, _, direction = test:ends()
    local angle = math.atan(direction[2], direction[1])
    local fan = m.ray2d(kOrigin, direction, 1200):castFan(test.segments, math.rad(80), 41)
    local rays, count = {}, 0
    for index, hit in ipairs(fan) do
        local rayAngle = angle + math.rad(80) * ((index - 1) / 40 - 0.5)
        rays[index] = {kOrigin, {kOrigin[1] + math.cos(rayAngle) * 1200, kOrigin[2] + math.sin(rayAngle) * 1200}, hit or nil}
        count = count + (hit and 1 or 0)
    end
    return {rays = rays, summary = string.format('%d of the 41 rays hit something', count)}
end

-- The grid cast walks the cells from the pointer toward the lower right, in the coordinates of the grid.
function casts.grid(test)
    local x, y = test:aim(kGrid.x - 120, kGrid.y + 40)
    local from = {x - kGrid.x, y - kGrid.y}
    local to = {from[1] + 900, from[2] + 300}
    local hit = spatial2d.raycastGrid(test.cells, from, to, kGrid.cell)
    local start, finish = {from[1] + kGrid.x, from[2] + kGrid.y}, {to[1] + kGrid.x, to[2] + kGrid.y}
    local drawn = hit and {point = hit.point + m.vec2(kGrid.x, kGrid.y), normal = hit.normal}
    return {rays = {{start, finish, drawn}}, summary = hit and string.format('The ray stops in the cell of column %d and row %d', hit.column, hit.row) or 'The ray leaves the grid without a hit'}
end

function casts.tree(test)
    local from, to = test:ends()
    local hits = test.tree:raycast(m.ray2dBetween(from, to), {limit = 3})
    return {rays = {{from, to}}, points = hits, summary = string.format('The ray crosses %d of the %d boxes', #hits, test.tree.size)}
end

function Raycasts:update(dt)
    Raycasts.super.update(self, dt)
    if input.pressed('next') or input.pressed('previous') then
        local step = input.pressed('next') and 1 or -1
        for index, mode in ipairs(kModes) do
            if mode.id == self.mode then
                self.mode = kModes[(index - 1 + step) % #kModes + 1].id
                self:set('mode', {selected = self.mode})
                break
            end
        end
    end
    profiler.beginScope('mathCasts')
    self.cast = casts[self.mode](self)
    profiler.endScope()
    self:status(string.format('%s, cast in %s.', self.cast.summary, AlgorithmTest.milliseconds(self:timing('mathCasts'))))
end

-- Draws the sea at dusk with everything that lies in it.
function Raycasts:drawSea()
    self.sea:paint(kFrame[1], kFrame[2], kFrame[3], kFrame[4], -20, kDusk)
    Art.frame(kFrame, 30)
    self.beach:draw(-18, {lineWidth = 5, line = '#90C8F0FF', color = '#FFD0C4DC'})
    self.grass:draw(-15, {lineWidth = 2, line = '#FF35603A', color = '#FFB0BCDC'})
    self.breakwaters:draw(-12, {lineWidth = 3, line = Art.outline, height = 6, side = '#FF55507A', color = '#FFC4C0E4'})
    self.raft:draw(-12, {lineWidth = 4, line = Art.outline, height = 6, side = '#FF6B3F1D', color = '#FFD8CCE4'})
    self.props:draw('tree', kCircle.center[1] + 8, kCircle.center[2] + 24, 100, -5, false, '#FFC0C8E8')

    for row = 0, kGrid.rows - 1 do
        for column = 0, kGrid.columns - 1 do
            local x, y = kGrid.x + column * kGrid.cell, kGrid.y + row * kGrid.cell
            graphics2d.drawShape({x + 1, y + 1, kGrid.cell - 2, kGrid.cell - 2}, {radius = 4, color = '#28101840', borderWidth = 1.5, borderColor = '#50C8F0FF', layer = -10})
            if self.cells:get(column, row) == 1 then
                graphics2d.draw(self.crate, x + kGrid.cell / 2, y + kGrid.cell / 2, {source = {4, 4, 152, 143}, width = kGrid.cell, height = kGrid.cell, color = '#FFE0D4F0', layer = -9})
            end
        end
    end
    -- The boats lie along their boxes, whose bows point up in the image.
    for _, value in ipairs(self.tree:query({-2000, -2000, 4000, 4000})) do
        local box = value.box
        graphics2d.draw(self.boat, box[1] + box[3] / 2, box[2] + box[4] / 2, {source = kBoat, width = box[4], height = box[3], rotation = math.pi / 2, layer = -9})
        graphics2d.drawShape(box, {radius = 3, color = '#00000000', borderWidth = 2, borderColor = '#FFFFD84A', layer = -8})
    end
end

function Raycasts.drawBeam(from, x, y)
    graphics2d.drawStroke({from[1], from[2], x, y}, {width = 18, color = '#48FFE27A', cap = 'round', layer = 5})
    graphics2d.drawStroke({from[1], from[2], x, y}, {width = 6, color = '#FFFFF2B0', cap = 'round', layer = 6})
end

-- Draws a ray as a beam of light: faint to its end and bright to its hit, where the normal points away from the surface. A ray that pierces what it hits is bright to its end.
function Raycasts:drawRay(ray)
    local from, to, hit = ray[1], ray[2], ray[3]
    graphics2d.drawStroke({from[1], from[2], to[1], to[2]}, {width = 4, color = '#70FFF0A8', cap = 'round', layer = 4})
    if self.cast.points then
        Raycasts.drawBeam(from, to[1], to[2])
    end
    if hit then
        local point, normal = hit.point, hit.normal
        Raycasts.drawBeam(from, point.x, point.y)
        graphics2d.drawStroke({point.x, point.y, point.x + normal.x * 48, point.y + normal.y * 48}, {width = 6, color = '#FF6FFFA8', cap = 'round', layer = 7})
        graphics2d.drawShape({point.x - 11, point.y - 11, 22, 22}, {kind = 'ellipse', color = '#FFFFFFFF', borderWidth = 4, borderColor = '#FFF0473E', layer = 8})
    end
end

function Raycasts:draw(area)
    self:drawSea()
    graphics2d.pushClip(kFrame)
    for _, ray in ipairs(self.cast.rays) do
        self:drawRay(ray)
    end
    graphics2d.popClip()
    for index, hit in ipairs(self.cast.points or {}) do
        local point = hit.point
        graphics2d.drawShape({point.x - 11, point.y - 11, 22, 22}, {kind = 'ellipse', color = '#FFFFC93C', borderWidth = 3, borderColor = Art.outline, layer = 9})
        self.art:label(tostring(index), point.x + 24, point.y - 24, 24, '#FFFFFFFF', 10)
    end
    -- The rays leave the lamp of the lighthouse, which stands under it, but the grid cast leaves the lamp of a buoy at the pointer.
    if self.mode == 'grid' then
        local start = self.cast.rays[1][1]
        self.props:draw('buoy', start[1], start[2] + 58, 96, 12)
    end
    self.props:draw('lighthouse', kOrigin[1], kOrigin[2] + 150, 200, 12)
    for _, caption in ipairs(kCaptions) do
        self.art:label(caption[1], caption[2], caption[3], 22, '#FFFFFFFF', 3)
    end
end

return Raycasts
