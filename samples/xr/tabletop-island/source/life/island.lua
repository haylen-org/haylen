-- The life of the island in steps of a twelfth of a second. Each step is cut into parts that the frames share, so no frame carries a whole one, and the same hands at the same steps always make the same land with the same plants and cottages, where the animals move with the frames.
local haylen = require('haylen')

local Clock = require('life.clock')
local Grid = require('life.grid')
local Land = require('life.land')
local Plants = require('life.plants')
local Residents = require('life.residents')
local Soil = require('life.soil')
local Start = require('life.start')
local Survey = require('life.survey')
local Village = require('life.village')
local Water = require('life.water')

local Island = haylen.class('Island')

Island.step = 1 / 12
Island.parts = 5

-- The steps over which the soil visits every cell once.
Island.soilRound = 5

function Island:init()
    self.land = Land()
    self.land:shape(Start.height)
    self.water = Water(self.land)
    self.soil = Soil(self.land, self.water)
    self.plants = Plants(self.land, self.water, self.soil)
    self.survey = Survey(self.land, self.water, self.soil)
    self.clock = Clock()
    self.residents = Residents(self)
    self.village = Village(self)
    self.part = 0
    self.owed = 0
    self.steps = 0
end

-- Lets the island live for the seconds of a frame, and answers whether a step ended in it.
function Island:update(dt)
    self.clock:update(dt)
    self.residents:update(dt)
    local length = Island.step / Island.parts
    self.owed = math.min(self.owed + dt, Island.step)
    local ended = false
    while self.owed >= length do
        self.owed = self.owed - length
        ended = self:work() or ended
    end
    return ended
end

-- The share of the next step that its parts already ran, from 0 to 1.
function Island:progress()
    return (self.part + self.owed * Island.parts / Island.step) / Island.parts
end

-- Runs the next part of the step and answers whether the step ended.
function Island:work()
    local count = #Grid.inside
    self.part = self.part + 1
    if self.part == 1 then
        self.water:begin()
    elseif self.part == 2 then
        self.water:run(1, count // 2)
    elseif self.part == 3 then
        self.water:run(count // 2 + 1, count)
    elseif self.part == 4 then
        self.water:settle()
    else
        local round = self.steps % Island.soilRound
        self.soilFirst, self.soilLast = count * round // Island.soilRound + 1, count * (round + 1) // Island.soilRound
        self.soil:live(self.soilFirst, self.soilLast, Island.step * Island.soilRound)
        self.plants:live(Island.step)
        self.survey:live(Island.step)
        self.village:live(Island.step)
        self.part = 0
        self.steps = self.steps + 1
        return true
    end
    return false
end

-- The places of the list of the block whose soil the last step visited.
function Island:lastSoilRange()
    return self.soilFirst, self.soilLast
end

-- Lets some seconds pass at once, as the island gets ready before anyone sees it.
function Island:hurry(seconds)
    for _ = 1, math.ceil(seconds / Island.step) * Island.parts do
        self:work()
    end
end

return Island
