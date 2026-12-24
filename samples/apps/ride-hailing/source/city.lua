-- The made-up city the drivers ride through: a grid of blocks with named streets and avenues, a river with bridges, parks and buildings, generated from a seed, with the shortest routes between its corners and the drawing of the map with graphics2d.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')

local Random = require('random')

local City = haylen.class('City')

City.blocks = 16
City.blockSize = 150
City.street = 22
City.avenue = 40
City.riverRow = 9
City.riverWidth = 120
City.avenueEvery = 4
City.riverName = 'Silver River'
-- The names of the streets that run north and south, from west to east, and of the streets that run west and east, from north to south, by the index of their line. Every fourth one is an avenue, and the river takes the place of the tenth row.
City.columnNames = {[0] = 'Harbor Avenue', 'Copper Street', 'Lantern Way', 'Hill Street', 'Market Avenue', 'Bridge Street', 'Garden Row', 'Cedar Street', 'Central Avenue', 'Willow Street', 'Station Street', 'Orchard Street', 'Maple Avenue', 'Bell Street', 'Fern Street', 'Mill Street', 'North Avenue'}
City.rowNames = {[0] = 'Sunset Avenue', 'Pine Street', 'Rose Street', 'Oak Street', 'Park Avenue', 'Elm Street', 'Ivy Street', 'Bay Street', 'Riverside Avenue', City.riverName, 'Quay Street', 'Ash Street', 'Museum Avenue', 'Linden Street', 'Birch Street', 'Spruce Street', 'South Avenue'}

function City:init(seed)
    self.random = Random(seed)
    self.columns = self:streetLines(false)
    self.rows = self:streetLines(true)
    self.width = self.columns[City.blocks]
    self.height = self.rows[City.blocks]
    self:buildBlocks()
end

-- The middle lines of the streets across one axis, where the rows leave room for the river.
function City:streetLines(vertical)
    local lines = {}
    local position = 0
    for index = 0, City.blocks do
        local width = self:streetWidth(index, vertical)
        if index > 0 then
            position = position + City.blockSize + width / 2
        end
        lines[index] = position
        position = position + width / 2
    end
    return lines
end

-- Every fourth street is an avenue, and the river takes the place of one street.
function City:streetWidth(index, vertical)
    if vertical and index == City.riverRow then
        return City.riverWidth
    end
    return index % City.avenueEvery == 0 and City.avenue or City.street
end

function City:isAvenue(index)
    return index % City.avenueEvery == 0
end

-- The rectangle of the block at a column and a row, between the streets around it.
function City:blockRect(column, row)
    local left = self.columns[column] + self:streetWidth(column) / 2
    local right = self.columns[column + 1] - self:streetWidth(column + 1) / 2
    local top = self.rows[row] + self:streetWidth(row, true) / 2
    local bottom = self.rows[row + 1] - self:streetWidth(row + 1, true) / 2
    return left, top, right - left, bottom - top
end

function City:buildBlocks()
    self.parcels = {}
    self.parks = {}
    self.trees = {}
    local random = self.random
    for row = 0, City.blocks - 1 do
        for column = 0, City.blocks - 1 do
            local x, y, width, height = self:blockRect(column, row)
            if random:chance(0.09) then
                self.parks[#self.parks + 1] = {x, y, width, height}
                for _ = 1, random:integer(5, 9) do
                    self.trees[#self.trees + 1] = {x + random:number(16, width - 16), y + random:number(16, height - 16), random:number(9, 15)}
                end
            else
                self:buildLots(x, y, width, height)
            end
        end
    end
end

-- Splits a block into two to four buildings with a small gap between them.
function City:buildLots(x, y, width, height)
    local random = self.random
    local gap = 8
    local columns, rows = random:integer(1, 2), random:integer(1, 2)
    local lotWidth = (width - gap * (columns + 1)) / columns
    local lotHeight = (height - gap * (rows + 1)) / rows
    for row = 0, rows - 1 do
        for column = 0, columns - 1 do
            self.parcels[#self.parcels + 1] = {
                x + gap + column * (lotWidth + gap), y + gap + row * (lotHeight + gap), lotWidth, lotHeight,
                random:integer(1, 4),
            }
        end
    end
end

-- The name of the street along a line of the grid: a column for a street that runs north and south, a row otherwise.
function City.streetName(vertical, index)
    return vertical and City.columnNames[index] or City.rowNames[index]
end

-- The index of the line of the grid at a coordinate, a column for an x and a row for a y, or nil between lines.
function City:lineAt(vertical, coordinate)
    local lines = vertical and self.columns or self.rows
    for index = 0, City.blocks do
        if math.abs(lines[index] - coordinate) < 0.5 then
            return index
        end
    end
end

-- The name of the street that a straight part of a route runs along, from one corner to the next.
function City:streetAlong(ax, ay, bx, by)
    local vertical = math.abs(bx - ax) < math.abs(by - ay)
    local index = self:lineAt(vertical, vertical and ax or ay)
    return index and City.streetName(vertical, index)
end

-- The top and the bottom of the river in world units.
function City:riverBand()
    local middle = self.rows[City.riverRow]
    return middle - City.riverWidth / 2, middle + City.riverWidth / 2
end

-- The point of the corner at a column and a row of the street grid.
function City:corner(column, row)
    return self.columns[column], self.rows[row]
end

-- Whether a road joins two neighboring corners: no road runs along the river, and only avenues cross it on bridges.
function City:connected(column, row, nextColumn, nextRow)
    if row == nextRow then
        return row ~= City.riverRow
    end
    if row == City.riverRow or nextRow == City.riverRow then
        return self:isAvenue(column)
    end
    return true
end

-- Returns the corners of the shortest route between two corners as a flat list of x and y pairs, found with A* over the street grid. A corner in the river moves to the bank above it. A car that comes from the next corner at `behindColumn` and `behindRow` never turns around toward it, so its route goes around a block instead.
function City:route(fromColumn, fromRow, toColumn, toRow, behindColumn, behindRow)
    if fromRow == City.riverRow then
        fromRow = fromRow - 1
    end
    if toRow == City.riverRow then
        toRow = toRow - 1
    end
    local count = City.blocks + 1
    local function key(column, row)
        return row * count + column
    end
    local function estimate(column, row)
        local x, y = self:corner(column, row)
        local goalX, goalY = self:corner(toColumn, toRow)
        return math.abs(goalX - x) + math.abs(goalY - y)
    end
    local start, goal = key(fromColumn, fromRow), key(toColumn, toRow)
    local open, cost, previous, closed = {start}, {[start] = 0}, {}, {}
    local score = {[start] = estimate(fromColumn, fromRow)}
    local steps = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}}
    while #open > 0 do
        local best = 1
        for index = 2, #open do
            if score[open[index]] < score[open[best]] then
                best = index
            end
        end
        local current = table.remove(open, best)
        if current == goal then
            break
        end
        closed[current] = true
        local column, row = current % count, current // count
        local x, y = self:corner(column, row)
        for _, step in ipairs(steps) do
            local nextColumn, nextRow = column + step[1], row + step[2]
            if nextColumn >= 0 and nextColumn < count and nextRow >= 0 and nextRow < count and self:connected(column, row, nextColumn, nextRow) then
                local next = key(nextColumn, nextRow)
                local turnsAround = current == start and nextColumn == behindColumn and nextRow == behindRow
                if not closed[next] and not turnsAround then
                    local nextX, nextY = self:corner(nextColumn, nextRow)
                    local tentative = cost[current] + math.abs(nextX - x) + math.abs(nextY - y)
                    if cost[next] == nil or tentative < cost[next] then
                        if cost[next] == nil then
                            open[#open + 1] = next
                        end
                        cost[next] = tentative
                        score[next] = tentative + estimate(nextColumn, nextRow)
                        previous[next] = current
                    end
                end
            end
        end
    end
    local corners = {}
    local node = goal
    while node do
        table.insert(corners, 1, node)
        node = previous[node]
    end
    local points = {}
    for index, corner in ipairs(corners) do
        local column, row = corner % count, corner // count
        local x, y = self:corner(column, row)
        -- Corners in a straight line add nothing to the drawing, so only the turns stay.
        local after = corners[index + 1]
        local before = corners[index - 1]
        if not before or not after or (before % count == column) ~= (column == after % count) then
            points[#points + 1] = x
            points[#points + 1] = y
        end
    end
    return points, cost[goal] or 0
end

-- Returns the length of a route.
function City.routeLength(points)
    local length = 0
    for index = 3, #points, 2 do
        length = length + math.abs(points[index] - points[index - 2]) + math.abs(points[index + 1] - points[index - 1])
    end
    return length
end

-- Returns the point at a distance along a route and the direction of the route there, which is zero past its end.
function City.pointAlong(points, distance)
    for index = 3, #points, 2 do
        local x1, y1, x2, y2 = points[index - 2], points[index - 1], points[index], points[index + 1]
        local length = math.abs(x2 - x1) + math.abs(y2 - y1)
        if distance <= length then
            local share = length > 0 and distance / length or 0
            return x1 + (x2 - x1) * share, y1 + (y2 - y1) * share, x2 - x1, y2 - y1
        end
        distance = distance - length
    end
    return points[#points - 1], points[#points], 0, 0
end

-- Returns the points of a route from a distance along it to its end, for the part that a driver still has to ride.
function City.routeFrom(points, distance)
    local rest = {}
    local x, y = City.pointAlong(points, distance)
    rest[1], rest[2] = x, y
    local walked = 0
    for index = 3, #points, 2 do
        walked = walked + math.abs(points[index] - points[index - 2]) + math.abs(points[index + 1] - points[index - 1])
        if walked > distance then
            rest[#rest + 1] = points[index]
            rest[#rest + 1] = points[index + 1]
        end
    end
    return rest
end

-- Draws the city in world units with the colors of `palette`, inside the world canvas that the caller began.
function City:draw(palette, visible)
    local width, height = self.width, self.height
    graphics2d.drawRect({-600, -600, width + 1200, height + 1200}, palette.ground)
    -- Every street draws its edge first and its surface over it, so the streets keep a thin border where they meet the blocks.
    for pass = 1, 2 do
        for index = 0, City.blocks do
            local column, row = self.columns[index], self.rows[index]
            local street = self:streetWidth(index) + (pass == 1 and 4 or 0)
            local color = pass == 1 and palette.roadEdge or (self:isAvenue(index) and palette.avenue or palette.road)
            graphics2d.drawRect({column - street / 2, -600, street, height + 1200}, color)
            if index ~= City.riverRow then
                graphics2d.drawRect({-600, row - street / 2, width + 1200, street}, color)
            end
        end
    end
    local riverY = self.rows[City.riverRow]
    graphics2d.drawRect({-600, riverY - City.riverWidth / 2, width + 1200, City.riverWidth}, palette.waterEdge)
    graphics2d.drawRect({-600, riverY - City.riverWidth / 2 + 8, width + 1200, City.riverWidth - 16}, palette.water)
    for index = 0, City.blocks, City.avenueEvery do
        local line = self.columns[index]
        graphics2d.drawShape({line - City.avenue / 2 - 6, riverY - City.riverWidth / 2 - 4, City.avenue + 12, City.riverWidth + 8}, {radius = 6, color = palette.bridge, borderWidth = 3, borderColor = palette.roof})
    end
    for _, park in ipairs(self.parks) do
        if self.overlaps(park, visible) then
            graphics2d.drawShape(park, {radius = 14, color = palette.park})
        end
    end
    for _, tree in ipairs(self.trees) do
        graphics2d.drawCircle(tree[1] + 2, tree[2] + 3, tree[3], palette.treeDark)
        graphics2d.drawCircle(tree[1], tree[2], tree[3], palette.tree)
    end
    for _, parcel in ipairs(self.parcels) do
        if self.overlaps(parcel, visible) then
            graphics2d.drawShape(parcel, {radius = 8, color = palette.buildings[parcel[5]], borderWidth = 2, borderColor = palette.roof})
        end
    end
end

function City.overlaps(rect, visible)
    return not visible or (rect[1] < visible.x + visible.width and rect[1] + rect[3] > visible.x and rect[2] < visible.y + visible.height and rect[2] + rect[4] > visible.y)
end

return City
