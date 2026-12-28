-- What grows on the island. A seed becomes what its place allows: a palm by the beach, a pine up high, a tree or flowers in wet soil, a lily on a pond, a cactus on dry land and a coral on the bed of the sea. Plants seed themselves where the soil around them is green, and leave when the ground under them drowns or falls dry.
local haylen = require('haylen')
local m = require('haylen.math')

local Grid = require('life.grid')
local config = require('config')

local Plants = haylen.class('Plants')

-- Each kind with the most of them, the room that it keeps to the others, the smallest and the largest size and how far the breeze sways it.
Plants.kinds = {
    tree = {most = 60, room = 0.017, smallest = 0.7, largest = 1.15, sway = 0.8},
    palm = {most = 24, room = 0.016, smallest = 0.75, largest = 1.1, sway = 1.3},
    pine = {most = 30, room = 0.0135, smallest = 0.6, largest = 1.05, sway = 0.45},
    flowers = {most = 28, room = 0.0095, smallest = 0.8, largest = 1.2, sway = 1.2},
    lily = {most = 8, room = 0.017, smallest = 0.8, largest = 1.15, sway = 0},
    cactus = {most = 16, room = 0.015, smallest = 0.7, largest = 1.1, sway = 0},
    coral = {most = 14, room = 0.034, smallest = 0.7, largest = 1.25, sway = 0},
}

-- The names of the kinds in the order that the views draw them.
Plants.names = {'tree', 'palm', 'pine', 'flowers', 'lily', 'cactus', 'coral'}

-- The seconds between two tries of the island to seed itself, how far a seed flies and the seconds that a plant takes to leave.
Plants.spread = {seconds = 1.6, near = 0.02, far = 0.065}
Plants.leaving = 0.5

-- The heights and the depths that part the kinds.
Plants.places = {beach = 0.02, shore = 0.055, high = 0.058, pond = 0.0025, drowned = 0.004, reef = 0.012, wettest = 0.9, dry = 0.4}

function Plants:init(land, water, soil)
    self.land, self.water, self.soil = land, water, soil
    self.list = {}
    self.random = m.random(12)
    self.time = 0
    self.untilSpread = Plants.spread.seconds
    self.revision = 0
end

-- The kind that a seed becomes at a point, or nil where nothing grows. The number `chance` from 0 to 1 picks between the kinds that share a place.
function Plants:kindAt(x, z, chance)
    local places = Plants.places
    local cell = Grid.cellAt(x, z)
    if not Grid.isInside[cell] or x * x + z * z > (config.land.radius - 0.012) ^ 2 then
        return nil
    end
    local height, depth = self.land:heightAt(x, z), Grid.sample(self.water.depths, x, z)
    if self.water.isSea[cell] then
        return depth > places.reef and 'coral' or nil
    elseif depth > places.pond then
        return 'lily'
    elseif height < 0.004 or depth > 0.001 or self.soil.snow[cell] > 0.6 then
        return nil
    elseif height > places.high then
        return 'pine'
    elseif height < places.beach and self:isBySea(x, z) then
        return 'palm'
    elseif self.soil.wetness[cell] < places.dry then
        return 'cactus'
    elseif self.soil.wetness[cell] > places.wettest or chance < 0.3 then
        return 'flowers'
    end
    return 'tree'
end

-- Whether the sea lies within a few steps of a point.
function Plants:isBySea(x, z)
    local reach = Plants.places.shore
    for step = 0, 7 do
        local angle = step * math.pi / 4
        if self.water.isSea[Grid.cellAt(x + math.cos(angle) * reach, z + math.sin(angle) * reach)] then
            return true
        end
    end
    return false
end

-- Whether a plant of the kind has room at a point.
function Plants:hasRoom(kind, x, z)
    local room = Plants.kinds[kind].room
    for _, plant in ipairs(self.list) do
        local least = (room + Plants.kinds[plant.kind].room) * 0.62
        if not plant.leftAt and (plant.x - x) ^ 2 + (plant.z - z) ^ 2 < least * least then
            return false
        end
    end
    return true
end

-- Lets a seed fall on a point, and answers the plant that grows from it, or nil.
function Plants:sow(x, z)
    local kind = self:kindAt(x, z, self.random:range(0, 1))
    if not kind or self:count(kind) >= Plants.kinds[kind].most or not self:hasRoom(kind, x, z) then
        return nil
    end
    local look = Plants.kinds[kind]
    local plant = {
        kind = kind,
        x = x,
        z = z,
        turn = self.random:range(0, 2 * math.pi),
        size = self.random:range(look.smallest, look.largest),
        seed = self.random:range(0, 1),
        bornAt = self.time,
    }
    self.list[#self.list + 1] = plant
    self.revision = self.revision + 1
    return plant
end

-- Whether a plant can go on where it stands.
function Plants:thrives(plant)
    local places = Plants.places
    local cell = Grid.cellAt(plant.x, plant.z)
    local depth = self.water.depths[cell]
    if plant.kind == 'coral' then
        return self.water.isSea[cell] and depth > places.reef * 0.6
    elseif plant.kind == 'lily' then
        return not self.water.isSea[cell] and depth > places.pond * 0.5
    end
    return not self.water.isSea[cell] and depth < places.drowned
end

-- Lets the plants live for the seconds of a step.
function Plants:live(seconds)
    self.time = self.time + seconds
    self:clear()
    self.untilSpread = self.untilSpread - seconds
    if self.untilSpread <= 0 then
        self.untilSpread = self.untilSpread + Plants.spread.seconds
        self:seedAround()
    end
end

-- Lets go of the plants whose place no longer holds them, and forgets those that left.
function Plants:clear()
    local kept = 0
    for index = 1, #self.list do
        local plant = self.list[index]
        if not plant.leftAt and not self:thrives(plant) then
            plant.leftAt = self.time
            self.revision = self.revision + 1
        end
        if not plant.leftAt or self.time - plant.leftAt < Plants.leaving then
            kept = kept + 1
            self.list[kept] = plant
        else
            self.revision = self.revision + 1
        end
    end
    for index = #self.list, kept + 1, -1 do
        self.list[index] = nil
    end
end

-- One plant drops a seed near itself, which grows only in green soil, on a pond or on a reef.
function Plants:seedAround()
    if #self.list == 0 then
        return
    end
    local parent = self.list[self.random:integer(1, #self.list)]
    local angle = self.random:range(0, 2 * math.pi)
    local reach = self.random:range(Plants.spread.near, Plants.spread.far)
    local x, z = parent.x + math.cos(angle) * reach, parent.z + math.sin(angle) * reach
    if self.soil.green[Grid.cellAt(x, z)] > 0.7 or parent.kind == 'coral' or parent.kind == 'lily' then
        self:sow(x, z)
    end
end

-- How many plants of a kind stand.
function Plants:count(kind)
    local count = 0
    for _, plant in ipairs(self.list) do
        if plant.kind == kind and not plant.leftAt then
            count = count + 1
        end
    end
    return count
end

return Plants
