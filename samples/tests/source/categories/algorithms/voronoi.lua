-- A kingdom of Voronoi cells: every house owns the land that lies nearer to it than to any other, the Delaunay triangulation links the houses whose lands touch, and Lloyd relaxation, which glides every house to the middle of its land, evens the lands out.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local procedural2d = require('haylen.procedural2d')
local profiler = require('haylen.debug')
local ui = require('haylen.ui')

local AlgorithmTest = require('categories.algorithms.algorithm-test')
local Art = require('categories.algorithms.art')
local Cover = require('categories.algorithms.cover')
local Props = require('categories.algorithms.props')

local Voronoi = haylen.class('Voronoi', AlgorithmTest)

-- The lands take soft tones over the lawn in turn, so neighbors read apart.
Voronoi.tones = {'#70FFE27A', '#701F8F5A', '#70FF9A5C', '#7068C8F0', '#40FFFFFF', '#70F08AB0', '#60307A30', '#70B490F0'}
-- The houses of the lands in turn, and how tall each draws.
Voronoi.houses = {{'cabin', 74}, {'tavern', 74}, {'cottage', 64}, {'keep-blue', 72}, {'cabin', 74}, {'well', 58}, {'keep-red', 72}, {'cottage', 64}}

Voronoi.code = [[
local mesh = procedural2d.delaunay(points)  -- Three point positions per triangle in mesh.triangles.
local cells = procedural2d.voronoiAsync(points, {-740, -400, 1480, 800}):await()
local relaxed = procedural2d.relaxAsync(points, {-740, -400, 1480, 800}, 1):await()  -- Lloyd relaxation.
local cell = mesh:findNearest({120, 40})  -- The cell that holds a position.]]

local kBounds = {-740, -400, 1480, 800}
local kGlide = 0.35
-- Points keep this far inside the bounds, so none sits on the frame.
local kInset = 48
-- A new kingdom starts with this many houses, this far from each other at least, so none stands on another.
local kHouses, kApart = 44, 92

function Voronoi:enter()
    self:frame{
        hint = 'Tap or click to build a house. Its land is the cell of everything nearer to it than to any other house. Relax moves every house to the center of its cell, which evens the lands out after a few steps. R or the X button relaxes once.',
        code = Voronoi.code,
        controls = {
            ui.button{id = 'relax', text = 'Relax once', onClick = function() self:relax() end},
            ui.checkbox{id = 'cells', text = 'Voronoi cells', checked = true, onChange = function(event) self.showCells = event.checked end},
            ui.checkbox{id = 'triangles', text = 'Delaunay triangles', checked = true, onChange = function(event) self.showTriangles = event.checked end},
            ui.button{id = 'scatter', text = 'New houses', onClick = function() self:scatter() end},
        },
        focus = 'relax',
    }
    self.showCells, self.showTriangles = true, true
    self.random = m.random(89)
    self.lawn, self.props = Cover('lawn'), Props()
    self:scatter()
end

function Voronoi:scatter()
    self.points = {}
    while #self.points < kHouses do
        local x, y = self.random:range(kBounds[1] + kInset, kBounds[1] + kBounds[3] - kInset), self.random:range(kBounds[2] + kInset, kBounds[2] + kBounds[4] - kInset)
        local free = true
        for _, point in ipairs(self.points) do
            free = free and m.vec2(x, y):distance(point) > kApart
        end
        if free then
            self.points[#self.points + 1] = {x, y}
        end
    end
    self.moves, self.relaxations = nil, 0
    self:rebuild()
end

-- The triangulation is quick enough to run at once, while the cells come from a worker thread.
function Voronoi:rebuild()
    profiler.beginScope('delaunay')
    self.mesh = procedural2d.delaunay(self.points)
    profiler.endScope()
    self.request = (self.request or 0) + 1
    local request, points = self.request, self.points
    haylen.spawn(function()
        local cells = procedural2d.voronoiAsync(points, kBounds):await()
        if cells and request == self.request then
            self.cells = cells
        end
    end, {owner = self})
end

function Voronoi:relax()
    if self.moves then
        return
    end
    local from = self.points
    haylen.spawn(function()
        local to = procedural2d.relaxAsync(from, kBounds, 1):await()
        -- A point that the person added while the worker ran has no relaxed place, so that relaxation is dropped.
        if to and self.points == from and #to == #from then
            self.moves = {from = from, to = to, time = 0}
        end
    end, {owner = self})
end

-- Points glide to their relaxed places, and the diagram follows them every frame.
function Voronoi:glide(dt)
    local moves = self.moves
    moves.time = math.min(kGlide, moves.time + dt)
    local t = m.ease('quadInOut', moves.time / kGlide)
    local points = {}
    for index, point in ipairs(moves.from) do
        local target = moves.to[index]
        points[index] = {m.lerp(point[1], target.x, t), m.lerp(point[2], target.y, t)}
    end
    self.points = points
    if moves.time >= kGlide then
        self.moves = nil
        self.relaxations = self.relaxations + 1
    end
    self:rebuild()
end

function Voronoi:update(dt)
    Voronoi.super.update(self, dt)
    if input.pressed('reset') then
        self:relax()
    end
    if self.moves then
        self:glide(dt)
    elseif self.pointer.pressed then
        self.points[#self.points + 1] = {m.clamp(self.pointer.worldX, kBounds[1] + kInset, kBounds[1] + kBounds[3] - kInset), m.clamp(self.pointer.worldY, kBounds[2] + kInset, kBounds[2] + kBounds[4] - kInset)}
        self:rebuild()
    end
    self:status(string.format('%d houses make %d triangles after %d relaxations, triangulated in %s.', #self.points, #self.mesh.triangles // 3, self.relaxations, AlgorithmTest.milliseconds(self:timing('delaunay'))))
end

function Voronoi:draw(area)
    self.lawn:paint(kBounds[1], kBounds[2], kBounds[3], kBounds[4], 0)
    Art.frame(kBounds, 2000)
    if self.showCells and self.cells then
        for index, cell in ipairs(self.cells) do
            if #cell >= 3 then
                local border = Cover.flat(cell)
                graphics2d.drawPolygon(cell, Voronoi.tones[(index - 1) % #Voronoi.tones + 1], {layer = 1})
                graphics2d.drawStroke(border, {width = 13, color = '#FF6B3F1D', closed = true, join = 'round', layer = 2})
                graphics2d.drawStroke(border, {width = 7, color = '#FFF3D58D', closed = true, join = 'round', layer = 3})
            end
        end
    end
    if self.showTriangles then
        local triangles = self.mesh.triangles
        for index = 1, #triangles, 3 do
            local a, b, c = self.points[triangles[index]], self.points[triangles[index + 1]], self.points[triangles[index + 2]]
            graphics2d.drawStroke({a[1], a[2], b[1], b[2], c[1], c[2]}, {width = 3.5, color = '#FFFFFFFF', closed = true, join = 'round', layer = 4})
        end
    end

    -- Each house stands on its point, and the ones lower on the map cover the ones behind them.
    for index, point in ipairs(self.points) do
        local house = Voronoi.houses[(index - 1) % #Voronoi.houses + 1]
        Art.shadow(point[1], point[2] + 14, house[2] * 1.1, 5)
        self.props:draw(house[1], point[1], point[2] + 18, house[2], Art.depth(point[2]))
    end
end

return Voronoi
