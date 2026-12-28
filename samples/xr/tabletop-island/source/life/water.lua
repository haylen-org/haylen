-- The water of the island: the open sea around it, which keeps its level, and the fresh water of the rain and of the springs, which runs down to the lowest neighbor of each cell, fills the hollows and ends in the sea.
local haylen = require('haylen')

local Grid = require('life.grid')
local config = require('config')

local Water = haylen.class('Water')

-- The least depth that runs, the share of the drop to the lowest neighbor that a step levels, and what a step loses to the ground and the air, in meters.
Water.thin = 0.00002
Water.level = 0.4
Water.loss = 0.0000022

-- How fast the sea fills a hollow that it reaches again, as the share of each step.
Water.flood = 0.12

-- What a stream wears off its bed in a step for each meter of depth that runs, and the most that it ever wears off a cell.
Water.wear = {share = 0.003, least = 0.0004, most = 0.004}

-- The springs under the snow: how many at most, the cells between two of them, how far from the peak the melt comes out, how much longer the way to the sea of another side must be before a spring moves there, and the depth that it brings in each step.
Water.springs = {most = 3, apart = 9, ring = 3, better = 1.5, least = 0.0009, perCell = 0.00004, highest = 0.0021}

function Water:init(land)
    self.land = land
    self.depths = Grid.field(0)
    self.isSea = {}
    self.runs = Grid.field(0)
    self.worn = Grid.field(0)
    self.changes = Grid.field(0)
    self.sources = {}
    self.revision = -1
    self:meetSea(true)
end

-- Finds the cells that the open sea reaches from the rim, whose ground lies under its level. The first time the sea stands there at once.
function Water:meetSea(atOnce)
    local heights, isInside = self.land.heights, Grid.isInside
    local reached, queue = {}, {}
    for _, cell in ipairs(Grid.rim) do
        if heights[cell] < 0 then
            reached[cell] = true
            queue[#queue + 1] = cell
        end
    end
    local place = 1
    while queue[place] do
        local cell = queue[place]
        place = place + 1
        for _, step in ipairs(Grid.beside) do
            local beside = cell + step
            if isInside[beside] and not reached[beside] and heights[beside] < 0 then
                reached[beside] = true
                queue[#queue + 1] = beside
            end
        end
    end
    self.isSea = reached
    self.revision = self.land.revision
    if atOnce then
        for cell in pairs(reached) do
            self.depths[cell] = -heights[cell]
        end
    end
    -- The sea goes on past the rim, so its surface stays level up to the cut.
    for _, cell in ipairs(Grid.around) do
        self.depths[cell] = math.max(0, -heights[cell])
    end
    self:findSprings()
end

-- Places a spring under each peak that keeps snow, stronger the more snow lies around it.
function Water:findSprings()
    local heights, side = self.land.heights, Grid.side
    local springs, line = Water.springs, config.snowLine
    local peaks = {}
    for _, cell in ipairs(Grid.inside) do
        local height = heights[cell]
        if height > line and height >= heights[cell + 1] and height >= heights[cell - 1] and height >= heights[cell + side] and height >= heights[cell - side] then
            peaks[#peaks + 1] = cell
        end
    end
    table.sort(peaks, function(a, b)
        if heights[a] == heights[b] then
            return a < b
        end
        return heights[a] > heights[b]
    end)

    local before = self.sources
    self.sources = {}
    for _, peak in ipairs(peaks) do
        if #self.sources == springs.most then
            break
        end
        if self:isApart(peak) then
            self.sources[#self.sources + 1] = {peak = peak, cell = self:outlet(peak, before), depth = self:melt(peak)}
        end
    end
end

-- Where the melt of a peak comes out: on the side from which it runs the longest over land. A spring that is there already stays unless another side is much better, so a hand on the slope never makes it jump.
function Water:outlet(peak, before)
    local springs, side = Water.springs, Grid.side
    local best, longest = peak, -1
    for step = 0, 11 do
        local angle = step * math.pi / 6
        local cell = peak + math.floor(math.cos(angle) * springs.ring + 0.5) + side * math.floor(math.sin(angle) * springs.ring + 0.5)
        local way = Grid.isInside[cell] and self:wayFrom(cell) or 0
        if way > longest then
            best, longest = cell, way
        end
    end
    for _, source in ipairs(before) do
        local dx, dz = Grid.x[source.cell] - Grid.x[peak], Grid.z[source.cell] - Grid.z[peak]
        local isNear = dx * dx + dz * dz < ((springs.ring + 2) * Grid.size) ^ 2
        if isNear and not self.isSea[source.cell] and self:wayFrom(source.cell) * springs.better >= longest then
            return source.cell
        end
    end
    return best
end

function Water:isApart(peak)
    for _, source in ipairs(self.sources) do
        local dx, dz = Grid.x[peak] - Grid.x[source.peak], Grid.z[peak] - Grid.z[source.peak]
        if dx * dx + dz * dz < (Water.springs.apart * Grid.size) ^ 2 then
            return false
        end
    end
    return true
end

-- How many cells a drop crosses from a cell down the slope until it reaches the sea or a hollow.
function Water:wayFrom(cell)
    local heights = self.land.heights
    local crossed = 0
    while not self.isSea[cell] do
        local lowest = cell
        for _, step in ipairs(Grid.beside) do
            if Grid.isInside[cell + step] and heights[cell + step] < heights[lowest] then
                lowest = cell + step
            end
        end
        if lowest == cell then
            break
        end
        cell = lowest
        crossed = crossed + 1
    end
    return crossed
end

-- The depth that a spring brings in a step, by the cells of snow around its peak.
function Water:melt(peak)
    local springs, heights = Water.springs, self.land.heights
    local count = 0
    local left, right, back, front = Grid.span(Grid.x[peak], Grid.z[peak], springs.apart * Grid.size)
    for row = back, front do
        for column = left, right do
            if heights[row * Grid.side + column + 1] > config.snowLine then
                count = count + 1
            end
        end
    end
    return math.min(springs.highest, springs.least + springs.perCell * count)
end

-- Lets rain fall on a circle, `depth` meters deep in its middle.
function Water:rain(x, z, radius, depth)
    local left, right, back, front = Grid.span(x, z, radius)
    for row = back, front do
        for column = left, right do
            local cell = row * Grid.side + column + 1
            local dx, dz = Grid.x[cell] - x, Grid.z[cell] - z
            local share = 1 - (dx * dx + dz * dz) / (radius * radius)
            if share > 0 and Grid.isInside[cell] and not self.isSea[cell] then
                self.depths[cell] = self.depths[cell] + depth * share
            end
        end
    end
end

-- Follows the land where it changed since the last step, and lets the springs run.
function Water:begin()
    if self.revision ~= self.land.revision then
        self:meetSea(false)
    end
    for _, source in ipairs(self.sources) do
        if not self.isSea[source.cell] then
            self.depths[source.cell] = self.depths[source.cell] + source.depth
        end
    end
end

-- Works out where the water of some of the cells runs in this step, from the place `first` to the place `last` of the list of the block.
function Water:run(first, last)
    local heights, depths, changes, runs, isSea, isInside = self.land.heights, self.depths, self.changes, self.runs, self.isSea, Grid.isInside
    local inside, side, thin, level = Grid.inside, Grid.side, Water.thin, Water.level
    for place = first, last do
        local cell = inside[place]
        local depth = depths[cell]
        if depth > thin and not isSea[cell] then
            local surface = heights[cell] + depth
            local a, b, c, d = cell + 1, cell - 1, cell + side, cell - side
            local dropA = isInside[a] and surface - heights[a] - depths[a] or 0
            local dropB = isInside[b] and surface - heights[b] - depths[b] or 0
            local dropC = isInside[c] and surface - heights[c] - depths[c] or 0
            local dropD = isInside[d] and surface - heights[d] - depths[d] or 0
            dropA, dropB = dropA > 0 and dropA or 0, dropB > 0 and dropB or 0
            dropC, dropD = dropC > 0 and dropC or 0, dropD > 0 and dropD or 0
            local highest = math.max(dropA, dropB, dropC, dropD)
            if highest > 0 then
                local flow = math.min(depth, highest * level)
                local share = flow / (dropA * dropA + dropB * dropB + dropC * dropC + dropD * dropD)
                changes[cell] = changes[cell] - flow
                changes[a] = changes[a] + share * dropA * dropA
                changes[b] = changes[b] + share * dropB * dropB
                changes[c] = changes[c] + share * dropC * dropC
                changes[d] = changes[d] + share * dropD * dropD
                runs[cell] = flow
            else
                runs[cell] = 0
            end
        else
            runs[cell] = 0
        end
    end
end

-- Ends the step: every cell takes what ran into it, the sea keeps its level and the streams wear their beds.
function Water:settle()
    local heights, depths, changes, isSea = self.land.heights, self.depths, self.changes, self.isSea
    local loss, flood = Water.loss, Water.flood
    for _, cell in ipairs(Grid.inside) do
        if isSea[cell] then
            -- A hand may have raised the bed over the sea since the step began.
            local full = math.max(0, -heights[cell])
            local depth = depths[cell]
            depths[cell] = depth > full and full or depth + (full - depth) * flood
        elseif depths[cell] > 0 or changes[cell] ~= 0 then
            depths[cell] = math.max(0, depths[cell] + changes[cell] - loss)
            self:wearBed(cell)
        end
        changes[cell] = 0
    end
end

function Water:wearBed(cell)
    local run, wear = self.runs[cell], Water.wear
    if run > wear.least and self.worn[cell] < wear.most and self.depths[cell] < 2 * run then
        local worn = run * wear.share
        self.worn[cell] = self.worn[cell] + worn
        self.land.heights[cell] = self.land.heights[cell] - worn
    end
end

-- The height of the surface of the water at a point, or of the ground where it is dry.
function Water:surfaceAt(x, z)
    return self.land:heightAt(x, z) + math.max(0, Grid.sample(self.depths, x, z))
end

return Water
