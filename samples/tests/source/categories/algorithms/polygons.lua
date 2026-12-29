-- Polygon booleans and offsets on cookie dough: a ring you drag over a star, combined by union, difference, intersection or exclusion, grown or shrunk with a corner style and split into convex pieces.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')
local profiler = require('haylen.debug')
local ui = require('haylen.ui')

local AlgorithmTest = require('categories.algorithms.algorithm-test')
local Art = require('categories.algorithms.art')
local Cover = require('categories.algorithms.cover')

local Polygons = haylen.class('Polygons', AlgorithmTest)

Polygons.code = [[
local ring = {outside, inside}  -- An outline and a hole wound the other way.
local result = m.polygon.subtract(star, ring)  -- Or unite, intersect and exclude.
result = m.polygon.offset(result, -12, {join = 'miter'})  -- Shrinking can split it apart.
local pieces = m.polygon.decompose(result)  -- Convex pieces of at most 8 points.
local area = m.polygon.area(result)
graphics2d.drawPolygon(result, fill)  -- The holes stay open, and only the outlines fade.]]

local kOperations = {{id = 'unite', text = 'Union'}, {id = 'subtract', text = 'Difference'}, {id = 'intersect', text = 'Intersection'}, {id = 'exclude', text = 'Exclusion'}}
local kJoins = {{id = 'round', text = 'Round corners'}, {id = 'miter', text = 'Miter corners'}, {id = 'square', text = 'Square corners'}, {id = 'bevel', text = 'Bevel corners'}}

function Polygons.star(x, y, points, outer, inner)
    local outline = {}
    for index = 0, points * 2 - 1 do
        local radius = index % 2 == 0 and outer or inner
        local angle = index * math.pi / points - math.pi / 2
        outline[#outline + 1] = m.vec2(x + math.cos(angle) * radius, y + math.sin(angle) * radius)
    end
    return outline
end

-- A ring is an outline with a hole wound the other way.
function Polygons.ring(x, y, outer, inner)
    local outside, inside = {}, {}
    for index = 0, 47 do
        local angle = index / 48 * math.pi * 2
        outside[#outside + 1] = m.vec2(x + math.cos(angle) * outer, y + math.sin(angle) * outer)
        inside[#inside + 1] = m.vec2(x + math.cos(-angle) * inner, y + math.sin(-angle) * inner)
    end
    return {outside, inside}
end

function Polygons:enter()
    self:frame{
        hint = 'Drag with the pointer to move the ring over the star, whose outlines show dashed. The dough is the result of the operation, with white outlines around it and blue ones around its holes. The offset grows it or shrinks it, and shrinking can split it apart.',
        code = Polygons.code,
        controls = {
            ui.formField{label = 'Operation', ui.radioGroup{id = 'operation', items = kOperations, selected = 'subtract', onChange = function(event) self:change('operation', event.selected) end}},
            ui.formField{label = 'Offset', ui.slider{id = 'offset', value = 0, min = -40, max = 40, step = 2, showValue = true, decimals = 0, onChange = function(event) self:change('offset', event.value) end}},
            ui.formField{label = 'Corners of the offset', ui.combo{id = 'join', items = kJoins, selected = 'round', onChange = function(event) self:change('join', event.selected) end}},
            ui.checkbox{id = 'pieces', text = 'Convex pieces', onChange = function(event) self:change('pieces', event.checked) end},
        },
        focus = 'operation',
    }
    self.options = {operation = 'subtract', offset = 0, join = 'round', pieces = false}
    self.art = Art()
    self.table, self.dough = Cover('planks'), Cover('dough')
    self.star = Polygons.star(-130, 0, 7, 372, 186)
    self.starStroke = Cover.flat(self.star)
    self.center = {210, 40}
    self:combine()
end

function Polygons:change(name, value)
    self.options[name] = value
    self:combine()
end

function Polygons:combine()
    local options = self.options
    self.ring = Polygons.ring(self.center[1], self.center[2], 250, 124)
    self.ringStrokes = {Cover.flat(self.ring[1]), Cover.flat(self.ring[2])}
    profiler.beginScope('polygonBooleans')
    local result = m.polygon[options.operation](self.star, self.ring)
    if options.offset ~= 0 then
        result = m.polygon.offset(result, options.offset, {join = options.join})
    end
    self.result = result
    self.dough:clear()
    self.dough:addOutlines(result)
    self.pieces = #result > 0 and m.polygon.decompose(result) or {}
    profiler.endScope()
    self.pieceColors = {}
    for index in ipairs(self.pieces) do
        self.pieceColors[index] = m.fromHsv(index * 0.618 % 1 * m.tau, 0.55, 1, 0.55)
    end
    self.outlines = {}
    for index, outline in ipairs(self.result) do
        self.outlines[index] = {points = Cover.flat(outline), hole = m.polygonSignedArea(outline) < 0}
    end
end

function Polygons:update(dt)
    Polygons.super.update(self, dt)
    if self.pointer.down then
        self.center = {self.pointer.worldX, self.pointer.worldY}
        self:combine()
    end
    self:status(string.format('The result has %d outlines, an area of %.0f square units and %d convex pieces, combined in %s.', #self.result, m.polygon.area(self.result), #self.pieces, AlgorithmTest.milliseconds(self:timing('polygonBooleans'))))
end

-- The result lies on the kitchen table as one sheet of dough with its holes open, tinted by its convex pieces when they show, under the dashed outlines of the two shapes it comes from.
function Polygons:draw(area)
    self.table:spread(-10)
    self.dough:draw(0, {height = 12, side = '#FFC98F4E', lineWidth = 4, line = '#FF6B3A1A', shadow = 12})
    if self.options.pieces then
        for index, piece in ipairs(self.pieces) do
            graphics2d.drawPolygon(piece, self.pieceColors[index], {layer = 3})
            graphics2d.drawStroke(Cover.flat(piece), {width = 3, color = Art.outline, closed = true, join = 'round', layer = 4})
        end
    end
    for _, outline in ipairs(self.outlines) do
        graphics2d.drawStroke(outline.points, {width = 5, color = outline.hole and '#FF2F9BFF' or '#FFFFFFFF', closed = true, join = 'round', layer = 5})
    end

    self:drawShape(self.starStroke, '#FFF0473E')
    for _, outline in ipairs(self.ringStrokes) do
        self:drawShape(outline, '#FF1F6FE0')
    end
    self.art:label('Star', -130, -398, 28, '#FFFFB0A8', 8)
    self.art:label('Ring', self.center[1], self.center[2] - 250, 28, '#FFA8D0FF', 8)
end

-- Draws the dashed outline of a shape that the operation takes, over a pale line that sets it apart from the dough and the table.
function Polygons:drawShape(points, color)
    graphics2d.drawStroke(points, {width = 9, color = '#90FFF6E0', closed = true, join = 'round', layer = 6})
    graphics2d.drawStroke(points, {width = 5, color = color, closed = true, join = 'round', cap = 'round', dashes = {18, 14}, layer = 7})
end

return Polygons
