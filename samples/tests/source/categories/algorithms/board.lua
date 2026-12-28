-- A grid of square cells placed in the world: it converts between cells and world positions, draws a picture of its cells and its lines, and turns pointer drags into strokes of cells.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local spatial2d = require('haylen.spatial2d')

local Board = haylen.class('Board')

-- The steps to the cells beside one, its corners last.
Board.steps = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}}

-- The board is centered on `x`, `y`, the world origin by default.
function Board:init(columns, rows, cellSize, x, y)
    self.columns, self.rows, self.cellSize = columns, rows, cellSize
    self.width, self.height = columns * cellSize, rows * cellSize
    self.left, self.top = (x or 0) - self.width / 2, (y or 0) - self.height / 2
end

function Board:contains(column, row)
    return column >= 0 and row >= 0 and column < self.columns and row < self.rows
end

-- Returns the column and the row of a cell beside another one, its corners last, that `open(column, row)` picks, so what fills the open cells runs on under the round corners of the walls.
function Board:openNeighbor(column, row, open)
    for _, step in ipairs(Board.steps) do
        local x, y = column + step[1], row + step[2]
        if self:contains(x, y) and open(x, y) then
            return x, y
        end
    end
end

-- Returns the cell under a world position, or `nil` outside the board.
function Board:cellAt(x, y)
    local column, row = (x - self.left) // self.cellSize, (y - self.top) // self.cellSize
    if self:contains(column, row) then
        return math.tointeger(column), math.tointeger(row)
    end
end

function Board:center(column, row)
    return self.left + (column + 0.5) * self.cellSize, self.top + (row + 0.5) * self.cellSize
end

function Board:cellRect(column, row, inset)
    inset = inset or 0
    return {self.left + column * self.cellSize + inset, self.top + row * self.cellSize + inset, self.cellSize - inset * 2, self.cellSize - inset * 2}
end

function Board:bounds()
    return {self.left, self.top, self.width, self.height}
end

-- Draws a texture with one pixel per cell over the whole board.
function Board:drawPicture(texture, order)
    graphics2d.draw(texture, self.left, self.top, {pivotX = 0, pivotY = 0, width = self.width, height = self.height, layer = order and order.layer, depth = order and order.depth})
end

-- Returns the centers of the cells of a path as a flat list of points.
function Board:points(path)
    local points = {}
    for _, cell in ipairs(path) do
        local x, y = self:center(cell.x or cell[1], cell.y or cell[2])
        points[#points + 1] = x
        points[#points + 1] = y
    end
    return points
end

-- Draws a path given as cells through the centers of its cells, as one stroke with round joins and ends.
function Board:drawPath(path, thickness, color, order)
    if path == nil or #path < 2 then
        return
    end
    graphics2d.drawStroke(self:points(path), {width = thickness, color = color, join = 'round', cap = 'round', layer = order and order.layer})
end

-- Calls `visit(column, row, first)` for every cell a pointer drag crosses, with no gaps however fast it moves. The argument `first` is `true` for the cell the press started on.
function Board:stroke(pointer, visit)
    if not pointer.down then
        self.last = nil
        return
    end
    local column, row = self:cellAt(pointer.worldX, pointer.worldY)
    if column == nil then
        return
    end
    if self.last == nil or pointer.pressed then
        visit(column, row, true)
    else
        for _, cell in ipairs(spatial2d.line(self.last[1], self.last[2], column, row)) do
            visit(cell.x, cell.y, false)
        end
    end
    self.last = {column, row}
end

return Board
