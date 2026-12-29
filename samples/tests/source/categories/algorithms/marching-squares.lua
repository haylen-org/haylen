-- The coasts of a land that you raise from the sea: marching squares trace the outlines of the heights above the sea level, or of the same heights as a bitmap, and Ramer-Douglas-Peucker simplifies them.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local profiler = require('haylen.debug')
local ui = require('haylen.ui')

local AlgorithmTest = require('categories.algorithms.algorithm-test')
local Art = require('categories.algorithms.art')
local Board = require('categories.algorithms.board')
local Cover = require('categories.algorithms.cover')
local picture = require('categories.algorithms.picture')

local MarchingSquares = haylen.class('MarchingSquares', AlgorithmTest)

MarchingSquares.code = [[
local outlines = m.marchingSquares.trace(heights, 80, 44, {threshold = 0.5, spacing = 18})
local solid = m.marchingSquares.traceBitmap(pixels, 80, 44, {spacing = 18})  -- Pixels that are not zero are solid.
local simpler = m.polygon.simplify(outlines[1], 4)  -- Ramer-Douglas-Peucker.]]

local kColumns, kRows, kSpacing = 80, 44, 18
local kBrush = 3.5
-- The grass starts this many units inside the coast, and the rocks this much above the sea level.
local kBeach, kPeak = 13, 0.25

function MarchingSquares:enter()
    self:frame{
        hint = 'Hold on the map to raise land from the sea, or to sink it with the other brush. The coasts follow the sea level between the samples of the heights. R or the X button makes a new land.',
        code = MarchingSquares.code,
        controls = {
            ui.formField{label = 'Brush', ui.segmentedControl{id = 'brush', items = {{id = 'raise', text = 'Raise'}, {id = 'lower', text = 'Sink'}}, selected = 'raise', onChange = function(event) self.brush = event.selected end}},
            ui.formField{label = 'What to trace', ui.radioGroup{id = 'source', items = {{id = 'field', text = 'Trace the heights'}, {id = 'bitmap', text = 'Trace the bitmap'}}, selected = 'field', onChange = function(event) self:change('source', event.selected) end}},
            ui.formField{label = 'Threshold, the sea level', ui.slider{id = 'threshold', value = 0.5, min = 0.2, max = 0.8, step = 0.02, showValue = true, onChange = function(event) self:change('threshold', event.value) end}},
            ui.formField{label = 'Simplify tolerance', ui.slider{id = 'tolerance', value = 0, min = 0, max = 12, step = 0.5, showValue = true, decimals = 1, onChange = function(event) self:change('tolerance', event.value) end}},
            ui.label{text = 'White outlines go around the land above the threshold, and blue outlines around the lakes inside it, wound the other way.', color = 'textMuted', font = 'caption'},
            ui.button{id = 'reset', text = 'New land', onClick = function() self:build() end},
        },
        focus = 'brush',
    }
    self.brush = 'raise'
    self.options = {source = 'field', threshold = 0.5, tolerance = 0}
    self.random = m.random(101)
    self.board = Board(kColumns, kRows, kSpacing)
    self.sea, self.beach, self.grass, self.rock = Cover('water'), Cover('sand'), Cover('lawn'), Cover('rock')
    self:build()
end

function MarchingSquares:build()
    local noise = m.noise2d(self.random:integer(1, 9999))
    self.values = {}
    for row = 0, kRows - 1 do
        for column = 0, kColumns - 1 do
            self.values[row * kColumns + column + 1] = m.saturate(0.5 + noise:fractal(column / 16, row / 16, {octaves = 4}) * 0.8)
        end
    end
    self:trace()
end

function MarchingSquares:change(name, value)
    self.options[name] = value
    self:trace()
end

-- Samples sit on the corners of the board cells, so the outlines line up with the picture of the field.
function MarchingSquares:trace()
    local options = self.options
    local origin = {self.board.left + kSpacing / 2, self.board.top + kSpacing / 2}
    profiler.beginScope('marchingSquares')
    local outlines
    if options.source == 'field' then
        outlines = m.marchingSquares.trace(self.values, kColumns, kRows, {threshold = options.threshold, spacing = kSpacing, origin = origin})
    else
        local pixels = {}
        for index, value in ipairs(self.values) do
            pixels[index] = value >= options.threshold and 1 or 0
        end
        outlines = m.marchingSquares.traceBitmap(pixels, kColumns, kRows, {spacing = kSpacing, origin = {self.board.left, self.board.top}})
    end
    if options.tolerance > 0 then
        for index, outline in ipairs(outlines) do
            outlines[index] = m.polygon.simplify(outline, options.tolerance)
        end
    end
    profiler.endScope()
    self.outlines = outlines
    self.points = 0
    for _, outline in ipairs(outlines) do
        self.points = self.points + #outline
    end
    self:shape(origin)
end

-- Fills the outlines with land: a beach along every coast, grass inside it and rocks where the heights rise well above the sea, and shades the sea by its depth.
function MarchingSquares:shape(origin)
    self.beach:clear()
    self.beach:addOutlines(self.outlines)
    self.grass:clear()
    self.grass:addOutlines(m.polygon.offset(self.outlines, -kBeach))
    self.rock:clear()
    self.rock:addOutlines(m.marchingSquares.trace(self.values, kColumns, kRows, {threshold = self.options.threshold + kPeak, spacing = kSpacing, origin = origin}))
    self.depths = picture.cells(kColumns, kRows, function(column, row)
        local depth = m.saturate((self.options.threshold - self.values[row * kColumns + column + 1]) * 3.2)
        return m.color(0.02, 0.16, 0.36, math.floor(depth * 24) / 24 * 0.72):toHex()
    end, true)
end

-- The brush raises or lowers the samples around the pointer, most at its center.
function MarchingSquares:paint(dt)
    local column, row = self.board:cellAt(self.pointer.worldX, self.pointer.worldY)
    if column == nil then
        return
    end
    local sign = self.brush == 'raise' and 1 or -1
    for y = math.max(0, row - 4), math.min(kRows - 1, row + 4) do
        for x = math.max(0, column - 4), math.min(kColumns - 1, column + 4) do
            local distance = math.sqrt((x - column) ^ 2 + (y - row) ^ 2)
            if distance < kBrush then
                local index = y * kColumns + x + 1
                self.values[index] = m.saturate(self.values[index] + sign * (1 - distance / kBrush) * 2.5 * dt)
            end
        end
    end
    self:trace()
end

function MarchingSquares:update(dt)
    MarchingSquares.super.update(self, dt)
    if input.pressed('reset') then
        self:build()
    end
    if self.pointer.down then
        self:paint(dt)
    end
    self:status(string.format('%d samples traced into %d outlines of %d points in %s.', kColumns * kRows, #self.outlines, self.points, AlgorithmTest.milliseconds(self:timing('marchingSquares'))))
end

function MarchingSquares:draw(area)
    local board = self.board
    self.sea:paint(board.left, board.top, board.width, board.height, 0)
    board:drawPicture(self.depths, {layer = 1})
    self.beach:draw(2, {})
    self.grass:draw(5, {lineWidth = 2, line = '#FF4F9A3A'})
    self.rock:draw(8, {height = 8, side = '#FF6E6892', lineWidth = 2, line = Art.outline})
    for _, outline in ipairs(self.outlines) do
        if #outline >= 2 then
            local points, hole = Cover.flat(outline), m.polygonSignedArea(outline) < 0
            graphics2d.drawStroke(points, {width = 9, color = '#C01E1B33', closed = true, join = 'round', layer = 12})
            graphics2d.drawStroke(points, {width = 5, color = hole and '#FF4FC3FF' or '#FFFFFFFF', closed = true, join = 'round', layer = 13})
        end
    end
    Art.frame(board:bounds(), 20)
end

return MarchingSquares
