-- The fictional city that the dashboard drives through, which the map of the cockpit and the map of the car display draw alike. Avenues run along the grid of the drive, so the routes follow them, and streets of their own split each square of the grid into blocks of several sizes, with buildings that vary, small parks, a large park and a lake along Lake Drive.
local Drive = require('drive')

local City = {}

City.blockKinds = 6
City.park = 5

-- The lake fills the row of squares between Lake Drive and the avenue to its north, and the large park two squares by two to the west.
City.lake = {left = 1, right = 5, top = -3, bottom = -3, name = 'Mirror Lake'}
City.bigPark = {left = -3, right = -2, top = -5, bottom = -4, name = 'Linden Park'}
City.shoreInset = 26
City.avenueNames = {
    vertical = {'Maple Avenue', 'Cedar Avenue', 'Harbor Avenue', 'Elm Avenue', 'Orchard Avenue', 'Sunset Avenue', 'Willow Avenue', 'Garden Avenue'},
    horizontal = {'Bay Street', 'Mill Street', 'Pine Street', 'Rose Street', 'Oak Street', 'Bell Street', 'Fern Street', 'Ivy Street'},
}

-- The splits that streets make inside a square of the grid, in meters from its west or north edge, of which each square takes one by its place.
local splits = {{}, {200}, {140, 270}, {100, 200, 300}, {120, 250}, {180}}
-- The most squares the city keeps, enough for the whole city that a preview of a trip shows.
local maxTiles = 1024

-- Returns the kind of the block at a column and a row of the grid of the drive, from 1 to `City.blockKinds`, where `City.park` is a park.
function City.blockKind(column, row)
    return (column * 7 + row * 3) % City.blockKinds + 1
end

-- Returns a number from 0 to 1 that stays the same for the same numbers, so the city looks the same at every visit.
function City.hash(a, b, c)
    local value = (a * 73856093 ~ b * 19349663 ~ (c or 0) * 83492791) % 1000003
    return value / 1000003
end

function City.inRegion(region, column, row)
    return column >= region.left and column <= region.right and row >= region.top and row <= region.bottom
end

-- Whether the avenue along an edge of a square runs between two squares of the lake or of the large park, where no avenue runs.
function City.isOpenEdge(column, row, vertical)
    for _, region in ipairs({City.lake, City.bigPark}) do
        if vertical and City.inRegion(region, column, row) and City.inRegion(region, column - 1, row) then
            return true
        end
        if not vertical and City.inRegion(region, column, row) and City.inRegion(region, column, row - 1) then
            return true
        end
    end

    return false
end

-- Returns the name of an avenue of the grid by its axis and its place, which the map shows for the avenues that the route does not take.
function City.avenueName(vertical, index)
    local names = vertical and City.avenueNames.vertical or City.avenueNames.horizontal
    return names[index % #names + 1]
end

-- Returns the contents of a square of the grid, which the city builds once and keeps: its streets, its blocks with their buildings, small parks and plazas, and their trees.
function City.tile(column, row)
    local key = column * 4096 + row
    local cache = City.tiles
    if cache[key] then
        return cache[key]
    end

    if City.tileCount >= maxTiles then
        City.tiles, City.tileCount = {}, 0
        cache = City.tiles
    end

    local tile = {streets = {}, blocks = {}, buildings = {}, trees = {}}
    local inLake, inPark = City.inRegion(City.lake, column, row), City.inRegion(City.bigPark, column, row)
    if not inLake and not inPark then
        City.fillTile(tile, column, row)
    end
    cache[key] = tile
    City.tileCount = City.tileCount + 1
    return tile
end

City.tiles, City.tileCount = {}, 0

function City.fillTile(tile, column, row)
    local size = Drive.block
    local x0, y0 = column * size, row * size
    local across = splits[math.floor(City.hash(column, row, 1) * #splits) + 1]
    local down = splits[math.floor(City.hash(column, row, 2) * #splits) + 1]
    local xs, ys = {0}, {0}
    for _, split in ipairs(across) do
        xs[#xs + 1] = split
        tile.streets[#tile.streets + 1] = {x0 + split, y0, x0 + split, y0 + size}
    end
    for _, split in ipairs(down) do
        ys[#ys + 1] = split
        tile.streets[#tile.streets + 1] = {x0, y0 + split, x0 + size, y0 + split}
    end
    xs[#xs + 1], ys[#ys + 1] = size, size

    for i = 1, #xs - 1 do
        for j = 1, #ys - 1 do
            City.fillBlock(tile, x0 + xs[i], y0 + ys[j], xs[i + 1] - xs[i], ys[j + 1] - ys[j], column * 8 + i, row * 8 + j)
        end
    end
end

-- A block is a park, a plaza or a row of buildings of several widths and depths along its longer side, two rows deep where the block is deep enough.
function City.fillBlock(tile, x, y, width, height, a, b)
    local inset = 9
    local block = {x + inset, y + inset, width - inset * 2, height - inset * 2}
    local chance = City.hash(a, b, 3)
    if chance < 0.12 then
        block.kind = 'park'
        tile.blocks[#tile.blocks + 1] = block
        local count = math.max(2, math.floor(block[3] * block[4] / 900))
        for index = 1, count do
            local tx = block[1] + 8 + City.hash(a, b, index * 2 + 10) * (block[3] - 16)
            local ty = block[2] + 8 + City.hash(a, b, index * 2 + 11) * (block[4] - 16)
            tile.trees[#tile.trees + 1] = {tx, ty, 5 + City.hash(a, b, index + 40) * 4}
        end
        return
    end

    block.kind = chance < 0.17 and 'plaza' or 'lot'
    tile.blocks[#tile.blocks + 1] = block
    if block.kind == 'plaza' then
        return
    end

    local long = block[3] >= block[4]
    local length, depth = long and block[3] or block[4], long and block[4] or block[3]
    local rows = depth > 70 and 2 or 1
    local rowDepth = depth / rows
    for row = 1, rows do
        local along = 3
        local lot = 0
        while along < length - 14 do
            lot = lot + 1
            local span = math.min(length - 3 - along, 18 + City.hash(a + row, b, lot) * 30)
            local setback = 3 + City.hash(a, b + row, lot) * 6
            local footprint = rowDepth - setback - 4
            local front = row == 1 and setback or 4
            local shade = math.floor(City.hash(a, b, lot * 7 + row) * 3) + 1
            local rect
            if long then
                rect = {block[1] + along, block[2] + (row - 1) * rowDepth + front, span - 3, footprint}
            else
                rect = {block[1] + (row - 1) * rowDepth + front, block[2] + along, footprint, span - 3}
            end
            rect.shade = shade
            tile.buildings[#tile.buildings + 1] = rect
            along = along + span
        end
    end
end

-- The shore of the lake, a smooth curve inside its squares that wanders a little, which the map fills and outlines.
function City.lakeShore()
    if City.shore then
        return City.shore
    end

    local size, inset = Drive.block, City.shoreInset
    local left, right = City.lake.left * size + inset, (City.lake.right + 1) * size - inset
    local top, bottom = City.lake.top * size + inset, (City.lake.bottom + 1) * size - inset
    local points = {}
    local count = 48
    local centerX, centerY = (left + right) * 0.5, (top + bottom) * 0.5
    local radiusX, radiusY = (right - left) * 0.5, (bottom - top) * 0.5
    for index = 0, count - 1 do
        local angle = index / count * math.pi * 2
        -- A rounded rectangle, as wide as the squares allow, whose edge wanders by a few meters.
        local cosine, sine = math.cos(angle), math.sin(angle)
        local px = centerX + radiusX * (math.abs(cosine) ^ 0.25) * (cosine < 0 and -1 or 1)
        local py = centerY + radiusY * (math.abs(sine) ^ 0.25) * (sine < 0 and -1 or 1)
        local wander = (math.sin(angle * 5) * 0.5 + math.sin(angle * 9 + 1.3) * 0.35) * 9
        points[#points + 1] = {px - cosine * wander, py - sine * wander}
    end
    City.shore = points
    return points
end

-- The places of the city that show their names, each with the area in meters that it covers: the lake and the large park.
function City.places()
    if City.placeList then
        return City.placeList
    end

    local size = Drive.block
    local list = {}
    for _, place in ipairs({{region = City.lake, kind = 'water'}, {region = City.bigPark, kind = 'park'}}) do
        local region = place.region
        list[#list + 1] = {name = region.name, kind = place.kind, left = region.left * size, top = region.top * size, right = (region.right + 1) * size, bottom = (region.bottom + 1) * size}
    end
    City.placeList = list
    return list
end

-- Fills `points` with every corner of a route of the drive as flat x and y pairs in meters, from its start, where every route starts northward, to its destination, and returns how many corners it wrote.
function City.corners(route, points)
    local x, y, hx, hy = 0, 0, 0, -1
    points[1], points[2] = x, y
    for index, blocks in ipairs(route.blocks) do
        x, y = x + hx * blocks * Drive.block, y + hy * blocks * Drive.block
        points[index * 2 + 1], points[index * 2 + 2] = x, y
        local turn = route.turns[index] or 0
        hx, hy = -hy * turn, hx * turn
    end

    return #route.blocks + 1
end

-- Fills `points` with the corners of the route as flat x and y pairs in meters, from `behind` meters behind the car through at most `ahead` turns and the destination, and returns how many corners it wrote.
function City.routeCorners(drive, behind, ahead, points)
    local x, y = drive.x, drive.y
    local hx, hy = drive.headingX, drive.headingY
    points[1], points[2] = x - hx * behind, y - hy * behind
    local count = math.min(ahead, #drive.route.blocks - drive.segment + 1) + 1
    for index = 2, count do
        local segment = drive.segment + index - 2
        local length = index == 2 and drive:distanceToTurn() or drive:segmentLength(segment)
        x, y = x + hx * length, y + hy * length
        points[index * 2 - 1], points[index * 2] = x, y
        local turn = drive.route.turns[segment]
        hx, hy = -hy * turn, hx * turn
    end

    return count
end

return City
