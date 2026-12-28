-- Who lives on the island. Each kind comes by itself once the island gives what it needs, a few at a time, and most stay as long as it does. The events tell of a kind that comes for the first time and of what the animals do that others show or let sound.
local events = require('haylen.events')
local haylen = require('haylen')
local m = require('haylen.math')

local Crab = require('life.residents.crab')
local Duck = require('life.residents.duck')
local Grid = require('life.grid')
local Gull = require('life.residents.gull')
local Sheep = require('life.residents.sheep')
local Whale = require('life.residents.whale')

local Residents = haylen.class('Residents')

-- The kinds in the order in which an island usually calls them.
Residents.names = {'crab', 'sheep', 'gull', 'duck', 'cottage', 'whale'}

-- The seconds between two looks at who may come, and between two that arrive.
Residents.every = 1.7

function Residents:init(island)
    self.island = island
    self.random = m.random(31)
    self.list = {}
    self.met = {}
    self.untilNext = 1
    -- What each kind needs for its first animal, for each further one, the most of them and what makes the last one leave.
    self.needs = {
        crab = {first = 40, each = 60, most = 3, leave = 8},
        sheep = {first = 130, each = 110, most = 6, leave = 20},
        gull = {first = 7, each = 9, most = 4, leave = 4},
        duck = {first = 26, each = 1e9, most = 1, leave = 9},
        whale = {first = 1150, each = 1e9, most = 1, leave = 850},
    }
end

-- How much of what a kind needs the island has: cells of beach, meadow, pond or deep sea, or trees.
function Residents:supply(name)
    local survey, plants = self.island.survey, self.island.plants
    if name == 'crab' then
        return #survey.beach
    elseif name == 'sheep' then
        return #survey.meadow
    elseif name == 'gull' then
        return plants:count('tree') + plants:count('pine') + plants:count('palm')
    elseif name == 'duck' then
        return #survey.pond
    end
    return #survey.deep
end

function Residents:count(name)
    local count = 0
    for _, resident in ipairs(self.list) do
        if resident.kind == name and not resident.leader and not resident.isLeaving and resident.state ~= 'leaving' then
            count = count + 1
        end
    end
    return count
end

function Residents:update(dt)
    self.untilNext = self.untilNext - dt
    if self.untilNext <= 0 then
        self.untilNext = Residents.every
        self:welcome()
    end
    local kept = 0
    for index = 1, #self.list do
        local resident = self.list[index]
        resident:update(dt)
        if not resident:isGone() then
            kept = kept + 1
            self.list[kept] = resident
        end
    end
    for index = #self.list, kept + 1, -1 do
        self.list[index] = nil
    end
end

-- Lets one more animal come where the island has room for it, and one leave where it has too little.
function Residents:welcome()
    for _, name in ipairs(Residents.names) do
        local need = self.needs[name]
        if need then
            local supply, count = self:supply(name), self:count(name)
            local room = supply < need.first and 0 or math.min(need.most, 1 + (supply - need.first) // need.each)
            if count < room then
                self:bring(name)
                return
            elseif count > 0 and supply < need.leave then
                self:dismiss(name)
            end
        end
    end
end

-- Brings an animal of a kind to a place that suits it.
function Residents:bring(name)
    local survey = self.island.survey
    local function pick(cells)
        local cell = cells[self.random:integer(1, #cells)]
        return Grid.x[cell], Grid.z[cell]
    end
    if name == 'crab' then
        self:add(name, Crab(self.island, pick(survey.beach)))
    elseif name == 'sheep' then
        self:add(name, Sheep(self.island, pick(survey.meadow)))
    elseif name == 'gull' then
        self:add(name, Gull(self.island, 0, 0))
    elseif name == 'whale' then
        self:add(name, Whale(self.island, pick(survey.deep)))
    else
        local x, z = pick(survey.pond)
        local leader = self:add(name, Duck(self.island, x, z))
        for _ = 1, 3 do
            leader = self:add(name, Duck(self.island, x, z, leader))
        end
    end
    self:meet(name)
end

function Residents:add(name, resident)
    resident.kind = name
    self.list[#self.list + 1] = resident
    return resident
end

-- Lets the animals of a kind leave by themselves. A sheep and a crab stay, since they get by on little.
function Residents:dismiss(name)
    for _, resident in ipairs(self.list) do
        if resident.kind == name then
            resident.isLeaving = true
        end
    end
end

-- Tells once that a kind lives on the island now.
function Residents:meet(name)
    if not self.met[name] then
        self.met[name] = true
        events.emit('residentMet', {name = name})
    end
end

-- Tells what an animal did, such as a duck that splashed onto the pond.
function Residents:tell(what, resident)
    events.emit('residentActed', {what = what, x = resident.x, y = resident.y, z = resident.z})
end

return Residents
