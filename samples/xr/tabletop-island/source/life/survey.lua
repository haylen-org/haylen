-- What the animals ask of the island before they come: how much of it is meadow, beach, deep sea and fresh water, and where the largest pond lies. It looks again once a second.
local haylen = require('haylen')

local Grid = require('life.grid')

local Survey = haylen.class('Survey')

Survey.every = 1

-- The least depth of a pond, the least depth of the deep sea and the highest beach, in meters.
Survey.pondDepth = 0.0035
Survey.deepSea = 0.02
Survey.beachTop = 0.009

function Survey:init(land, water, soil)
    self.land, self.water, self.soil = land, water, soil
    self.untilNext = 0
    self:look()
end

function Survey:live(seconds)
    self.untilNext = self.untilNext - seconds
    if self.untilNext <= 0 then
        self.untilNext = Survey.every
        self:look()
    end
end

function Survey:look()
    local heights, depths, green, snow, isSea = self.land.heights, self.water.depths, self.soil.green, self.soil.snow, self.water.isSea
    self.meadow, self.beach, self.deep, self.pond = {}, {}, {}, {}
    local seen = {}
    for _, cell in ipairs(Grid.inside) do
        if isSea[cell] then
            if heights[cell] < -Survey.deepSea then
                self.deep[#self.deep + 1] = cell
            end
        elseif depths[cell] > Survey.pondDepth then
            if not seen[cell] then
                local pond = self:fill(cell, seen)
                if #pond > #self.pond then
                    self.pond = pond
                end
            end
        elseif green[cell] > 0.6 and snow[cell] < 0.3 then
            self.meadow[#self.meadow + 1] = cell
        elseif heights[cell] > 0.0015 and heights[cell] < Survey.beachTop then
            self.beach[#self.beach + 1] = cell
        end
    end
end

-- The cells of the pond that a cell belongs to.
function Survey:fill(start, seen)
    local depths, isSea = self.water.depths, self.water.isSea
    local pond = {start}
    seen[start] = true
    local place = 1
    while pond[place] do
        for _, step in ipairs(Grid.beside) do
            local beside = pond[place] + step
            if Grid.isInside[beside] and not seen[beside] and not isSea[beside] and depths[beside] > Survey.pondDepth then
                seen[beside] = true
                pond[#pond + 1] = beside
            end
        end
        place = place + 1
    end
    return pond
end

return Survey
