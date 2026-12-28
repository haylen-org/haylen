-- The cottages: people move in by themselves where trees and fresh water are near, on flat green ground with room around it, one after the other. A cottage leaves when its ground drowns.
local haylen = require('haylen')
local m = require('haylen.math')

local Grid = require('life.grid')

local Village = haylen.class('Village')

-- What the first cottage asks for, the trees that each further one asks for, the most of them, the seconds between two and how much room each one keeps.
Village.needs = {trees = 16, water = 14, eachTrees = 9}
Village.most = 4
Village.every = 6
Village.room = {cottage = 0.075, plant = 0.026}
Village.flattest = 0.36
Village.leaving = 0.5

function Village:init(island)
    self.island = island
    self.random = m.random(47)
    self.list = {}
    self.untilNext = Village.every
    self.revision = 0
end

function Village:live(seconds)
    self:clear()
    self.untilNext = self.untilNext - seconds
    if self.untilNext <= 0 then
        self.untilNext = Village.every
        if #self.list < Village.most and self:isWanted() then
            self:build()
        end
    end
end

function Village:isWanted()
    local plants, needs = self.island.plants, Village.needs
    local trees = plants:count('tree') + plants:count('pine') + plants:count('palm')
    return #self.island.survey.pond >= needs.water and trees >= needs.trees + needs.eachTrees * #self.list
end

-- Builds a cottage on the first good place of a few tries, with its door toward the front of the table.
function Village:build()
    local meadow = self.island.survey.meadow
    for _ = 1, 40 do
        if #meadow == 0 then
            return nil
        end
        local cell = meadow[self.random:integer(1, #meadow)]
        local x, z = Grid.x[cell], Grid.z[cell]
        if self:isGood(x, z) then
            local cottage = {x = x, z = z, turn = self.random:range(-0.7, 0.7), size = self.random:range(0.86, 1.02), seed = self.random:range(0, 1), bornAt = self.island.plants.time}
            self.list[#self.list + 1] = cottage
            self.revision = self.revision + 1
            self.island.residents:meet('cottage')
            self.island.residents:tell('built', {x = x, y = self.island.land:heightAt(x, z), z = z})
            return cottage
        end
    end
    return nil
end

function Village:isGood(x, z)
    local land = self.island.land
    if x * x + z * z > 0.3 ^ 2 or land:heightAt(x, z) < 0.012 or land:slopeAt(x, z) > Village.flattest then
        return false
    end
    for _, plant in ipairs(self.island.plants.list) do
        if (plant.x - x) ^ 2 + (plant.z - z) ^ 2 < Village.room.plant ^ 2 then
            return false
        end
    end
    for _, cottage in ipairs(self.list) do
        if (cottage.x - x) ^ 2 + (cottage.z - z) ^ 2 < Village.room.cottage ^ 2 then
            return false
        end
    end
    return true
end

function Village:clear()
    local now = self.island.plants.time
    for index = #self.list, 1, -1 do
        local cottage = self.list[index]
        local cell = Grid.cellAt(cottage.x, cottage.z)
        if not cottage.leftAt and (self.island.water.isSea[cell] or self.island.water.depths[cell] > 0.006) then
            cottage.leftAt = now
            self.revision = self.revision + 1
        elseif cottage.leftAt and now - cottage.leftAt > Village.leaving then
            table.remove(self.list, index)
            self.revision = self.revision + 1
        end
    end
end

return Village
