-- A part of a map covered with painted ground, such as hedges, water or a stone floor: the outlines of its cells or of any shape, with round corners, filled with a texture that repeats across the world, over the side that gives it height and the line around it.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')

local Cover = haylen.class('Cover')

-- The painted grounds, each with the world units that one repeat of its image spans.
Cover.grounds = {
    lawn = {path = 'physics-2d/lawn.png', span = 380},
    soil = {path = 'physics-2d/soil.png', span = 300},
    rock = {path = 'physics-2d/rock.png', span = 340},
    stone = {path = 'lighting-2d/courtyard.png', span = 420},
    hedge = {path = 'algorithms/hedge.png', span = 190},
    water = {path = 'tiled/images/sea.png', span = 150},
}

local kMask = {color = '#FFFFFFFF'}

-- The cover takes the name of a ground of `Cover.grounds`.
function Cover:init(ground)
    local painted = Cover.grounds[ground]
    self.texture = assets.texture(painted.path, {filter = 'linear', wrap = 'repeat', mipmaps = true})
    self.density = self.texture.width / painted.span
    self.path = graphics2d.newPath()
    self.shape = function() self.path:fill(0, 0, kMask) end
    self.source = {0, 0, 0, 0}
    self.options = {pivotX = 0, pivotY = 0, width = 0, height = 0, source = self.source, layer = 0, color = nil}
end

function Cover:clear()
    self.path:clear()
end

-- Adds closed outlines, each a list of points, where one wound the other way cuts a hole.
function Cover:addOutlines(outlines)
    for _, outline in ipairs(outlines) do
        for index, point in ipairs(outline) do
            if index == 1 then
                self.path:moveTo(point.x, point.y)
            else
                self.path:lineTo(point.x, point.y)
            end
        end
        self.path:close()
    end
end

-- Adds the cells of a board that `inside(column, row)` picks, joined into areas whose corners round off, and returns their outlines.
function Cover:addCells(board, inside)
    local outlines = Cover.outline(board, inside)
    self:addOutlines(outlines)
    return outlines
end

-- Returns the outlines of the cells of a board that `inside(column, row)` picks. A shape that shrinks and grows again by the same distance rounds its corners and keeps its place.
function Cover.outline(board, inside)
    local pixels = {}
    for row = 0, board.rows - 1 do
        for column = 0, board.columns - 1 do
            pixels[#pixels + 1] = inside(column, row) and 1 or 0
        end
    end
    local traced = m.marchingSquares.traceBitmap(pixels, board.columns, board.rows, {spacing = board.cellSize, origin = {board.left, board.top}})
    local radius = board.cellSize * 0.3
    return m.polygon.offset(m.polygon.offset(traced, -radius), radius)
end

-- Paints a rectangle of the world with the ground, whose texture lies at the same place whatever the rectangle.
function Cover:paint(x, y, width, height, layer, color)
    local options, source, density = self.options, self.source, self.density
    source[1], source[2], source[3], source[4] = x * density, y * density, width * density, height * density
    options.width, options.height, options.layer, options.color = width, height, layer or 0, color
    graphics2d.draw(self.texture, x, y, options)
end

-- Paints everything the camera shows with the ground.
function Cover:spread(layer, color)
    local view = graphics2d.canvasBounds()
    self:paint(view.x, view.y, view.width, view.height, layer, color)
end

-- Draws the cover: the line around it, its side of `height` units under it when it has one, and the painted top, on `layer` and the two layers above it.
function Cover:draw(layer, look)
    if self.path.empty then
        return
    end
    local height = look.height or 0
    if look.shadow then
        self.path:fill(look.shadow, height + look.shadow, {color = '#40101828', layer = layer})
    end
    if look.lineWidth then
        self.path:stroke(0, 0, {width = look.lineWidth * 2, color = look.line, join = 'round', layer = layer})
        if height > 0 then
            self.path:stroke(0, height, {width = look.lineWidth * 2, color = look.line, join = 'round', layer = layer})
        end
    end
    if height > 0 then
        self.path:fill(0, height, {color = look.side, layer = layer + 1})
        self.path:fill(0, height / 2, {color = look.side, layer = layer + 1})
    end
    local bounds = self.path.bounds
    graphics2d.pushMask(self.shape, {layer = layer + 2})
    self:paint(bounds.x, bounds.y, bounds.width, bounds.height, 0, look.color)
    graphics2d.popMask()
end

return Cover
