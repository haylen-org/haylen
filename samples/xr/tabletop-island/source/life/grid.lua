-- The cells that the land, its water and its soil share: a square of cells that covers the round block, each field a flat list from the cell of the smallest x and z on, row by row along z. A point between the cells reads a smooth curve through them, the same one that the shaders draw.
local config = require('config')

local Grid = {side = config.land.cells, size = 2 * config.land.radius / config.land.cells}

Grid.count = Grid.side * Grid.side

-- The steps to the four cells beside a cell.
Grid.beside = {1, -1, Grid.side, -Grid.side}

-- The cells inside the block, those around it, which the curves at the rim still read, those at the rim, which the open sea reaches, and the place of each cell.
Grid.inside = {}
Grid.around = {}
Grid.rim = {}
Grid.isInside = {}
Grid.x = {}
Grid.z = {}

function Grid.build()
    local radius, half = config.land.radius, Grid.side / 2
    for row = 0, Grid.side - 1 do
        for column = 0, Grid.side - 1 do
            local cell = row * Grid.side + column + 1
            local x, z = (column + 0.5 - half) * Grid.size, (row + 0.5 - half) * Grid.size
            local away = math.sqrt(x * x + z * z)
            Grid.x[cell], Grid.z[cell] = x, z
            Grid.isInside[cell] = column > 0 and row > 0 and column < Grid.side - 1 and row < Grid.side - 1 and away < radius + Grid.size * 0.5
            if Grid.isInside[cell] then
                Grid.inside[#Grid.inside + 1] = cell
                if away > radius - Grid.size * 1.5 then
                    Grid.rim[#Grid.rim + 1] = cell
                end
            elseif away < radius + Grid.size * 4 then
                Grid.around[#Grid.around + 1] = cell
            end
        end
    end
end

-- A new field with one value in every cell.
function Grid.field(value)
    local field = {}
    for cell = 1, Grid.count do
        field[cell] = value
    end
    return field
end

-- The cell that holds a point, the nearest one of the square for a point outside it.
function Grid.cellAt(x, z)
    local side, half = Grid.side, Grid.side / 2
    local column = math.floor(x / Grid.size + half)
    local row = math.floor(z / Grid.size + half)
    column = math.max(0, math.min(side - 1, column))
    row = math.max(0, math.min(side - 1, row))
    return row * side + column + 1
end

-- The first and the last column and row of the cells within a distance of a point.
function Grid.span(x, z, reach)
    local side, half = Grid.side, Grid.side / 2
    local function clamp(value)
        return math.max(0, math.min(side - 1, math.floor(value)))
    end
    return clamp((x - reach) / Grid.size + half), clamp((x + reach) / Grid.size + half), clamp((z - reach) / Grid.size + half), clamp((z + reach) / Grid.size + half)
end

-- The value of a field at a point, on the quadratic spline through the nine cells around it.
function Grid.sample(field, x, z)
    local side, half = Grid.side, Grid.side / 2
    local across = math.max(1, math.min(side - 2, x / Grid.size + half - 0.5))
    local down = math.max(1, math.min(side - 2, z / Grid.size + half - 0.5))
    local column, row = math.floor(across + 0.5), math.floor(down + 0.5)
    column, row = math.min(column, side - 2), math.min(row, side - 2)
    local u, v = across - column, down - row
    local left, middle, right = 0.5 * (0.5 - u) ^ 2, 0.75 - u * u, 0.5 * (0.5 + u) ^ 2
    local first = (row - 1) * side + column
    local above = field[first] * left + field[first + 1] * middle + field[first + 2] * right
    first = first + side
    local level = field[first] * left + field[first + 1] * middle + field[first + 2] * right
    first = first + side
    local below = field[first] * left + field[first + 1] * middle + field[first + 2] * right
    return above * 0.5 * (0.5 - v) ^ 2 + level * (0.75 - v * v) + below * 0.5 * (0.5 + v) ^ 2
end

Grid.build()

return Grid
