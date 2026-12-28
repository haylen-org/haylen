-- The shape of the ground: the height of every cell over the still sea, which hands raise and lower. Ground that gets too steep slides down, so a hand never leaves a spike.
local haylen = require('haylen')
local m = require('haylen.math')

local Grid = require('life.grid')
local config = require('config')

local Land = haylen.class('Land')

-- How often a change lets the steep ground around it slide, and the share of the excess that slides each time. Ground also slides across the corners of the cells, by the farther way between their middles, so a hill stays round.
Land.slides = 3
Land.slideShare = 0.13

function Land:init()
    self.heights = Grid.field(config.land.bed)
    -- Grows with every change, so what follows the ground knows when to look again.
    self.revision = 0
end

-- Gives every cell the height that the function answers for its place.
function Land:shape(height)
    for cell = 1, Grid.count do
        self.heights[cell] = m.clamp(height(Grid.x[cell], Grid.z[cell]), config.land.bed, config.land.peak)
    end
    self.revision = self.revision + 1
end

-- Moves the ground around a point by up to `amount`, less toward the edge of the circle.
function Land:push(x, z, amount, radius)
    local heights, side = self.heights, Grid.side
    local bed, peak = config.land.bed, config.land.peak
    local left, right, back, front = Grid.span(x, z, radius)
    for row = back, front do
        for column = left, right do
            local cell = row * side + column + 1
            local dx, dz = Grid.x[cell] - x, Grid.z[cell] - z
            local share = 1 - (dx * dx + dz * dz) / (radius * radius)
            if share > 0 then
                heights[cell] = math.max(bed, math.min(peak, heights[cell] + amount * share * share))
            end
        end
    end
    for _ = 1, Land.slides do
        self:slide(left, right, back, front)
    end
    self.revision = self.revision + 1
end

-- Lets the ground of a block of cells slide toward its lower neighbors wherever it climbs faster than earth holds.
function Land:slide(left, right, back, front)
    local side, steepest = Grid.side, config.land.steepest
    left, back = math.max(left - 1, 1), math.max(back - 1, 0)
    right, front = math.min(right + 1, side - 2), math.min(front + 1, side - 2)
    local across = steepest * math.sqrt(2)
    for row = back, front do
        for column = left, right do
            local cell = row * side + column + 1
            self:slideBetween(cell, cell + 1, steepest)
            self:slideBetween(cell, cell + side, steepest)
            self:slideBetween(cell, cell + side + 1, across)
            self:slideBetween(cell, cell + side - 1, across)
        end
    end
end

-- Moves a share of what two cells differ by more than the ground holds from the higher one to the lower one.
function Land:slideBetween(first, second, most)
    local heights = self.heights
    local excess = heights[first] - heights[second]
    local slid = 0
    if excess > most then
        slid = (excess - most) * Land.slideShare
    elseif excess < -most then
        slid = (excess + most) * Land.slideShare
    else
        return
    end
    heights[first] = heights[first] - slid
    heights[second] = heights[second] + slid
end

function Land:heightAt(x, z)
    return Grid.sample(self.heights, x, z)
end

-- How many meters the ground climbs for each meter at a point.
function Land:slopeAt(x, z)
    local step = Grid.size
    local across = self:heightAt(x + step, z) - self:heightAt(x - step, z)
    local down = self:heightAt(x, z + step) - self:heightAt(x, z - step)
    return math.sqrt(across * across + down * down) / (2 * step)
end

-- Where a ray first meets the ground or the surface of the sea inside the block, or nil. The ray walks in short steps and then halves the last one.
function Land:raycast(ray)
    local origin, direction = ray.origin, ray.direction
    local limit = config.land.radius
    local from, to = Land.crossing(origin, direction, limit)
    if not from then
        return nil
    end
    local step = Grid.size * 0.6
    local before = from
    local distance = from
    while distance <= to do
        if self:isUnder(origin, direction, distance) then
            if distance == from then
                return self:pointAt(origin, direction, from)
            end
            for _ = 1, 7 do
                local middle = (before + distance) / 2
                if self:isUnder(origin, direction, middle) then
                    distance = middle
                else
                    before = middle
                end
            end
            return self:pointAt(origin, direction, distance)
        end
        before = distance
        distance = distance + step
    end
    return nil
end

function Land:isUnder(origin, direction, distance)
    local ground = math.max(0, self:heightAt(origin.x + direction.x * distance, origin.z + direction.z * distance))
    return origin.y + direction.y * distance <= ground
end

function Land:pointAt(origin, direction, distance)
    return m.vec3(origin.x + direction.x * distance, origin.y + direction.y * distance, origin.z + direction.z * distance), distance
end

-- The distances along a ray at which it enters and leaves the cylinder of the block between its highest peak and its cut, or nil.
function Land.crossing(origin, direction, radius)
    local from, to = 0, math.huge
    if math.abs(direction.y) > 1e-6 then
        local top, bottom = (config.land.peak + 0.01 - origin.y) / direction.y, (config.stand.cut - origin.y) / direction.y
        from, to = math.max(from, math.min(top, bottom)), math.min(to, math.max(top, bottom))
    end
    local a = direction.x * direction.x + direction.z * direction.z
    local b = origin.x * direction.x + origin.z * direction.z
    local c = origin.x * origin.x + origin.z * origin.z - radius * radius
    if a > 1e-9 then
        local root = b * b - a * c
        if root < 0 then
            return nil
        end
        root = math.sqrt(root)
        from, to = math.max(from, (-b - root) / a), math.min(to, (-b + root) / a)
    elseif c > 0 then
        return nil
    end
    if from > to then
        return nil
    end
    return from, to
end

return Land
