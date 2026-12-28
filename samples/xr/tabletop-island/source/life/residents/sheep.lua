-- A sheep: it floats down on a balloon, grazes on the meadow, runs from the rain to a tree, swims back when it falls into the sea and sleeps at night. A hand that lifts it makes it kick.
local haylen = require('haylen')

local Grid = require('life.grid')
local Resident = require('life.residents.resident')

local Sheep = haylen.class('Sheep', Resident)

Sheep.speed = {walk = 0.016, run = 0.05, swim = 0.022}

-- The balloon starts this high over the ground and comes down at this speed, in meters and meters per second.
Sheep.sky = 0.34
Sheep.fall = 0.055

function Sheep:init(island, x, z)
    Sheep.super.init(self, island, x, z)
    self.size = self.random:range(0.85, 1.08)
    self.drop = Sheep.sky
    self.rest = 0
    self.lift = 0
end

-- The balloon carries the sheep until it stands.
function Sheep:hasBalloon()
    return self.drop > 0
end

function Sheep:update(dt)
    self.age = self.age + dt
    if self.held then
        self.step = self.step + 3.2 * dt
        self:ease(1.5, dt)
        return
    end

    local island = self.island
    local ground = island.land:heightAt(self.x, self.z)
    local water = Grid.sample(island.water.depths, self.x, self.z)
    if self.drop > 0 then
        self:float(dt, ground)
        return
    elseif water > 0.006 then
        self:swim(dt, ground + water)
        return
    end

    self.y = math.max(ground, self.y - 0.5 * dt)
    self.pitch = 0
    if island.clock:darkness() > 0.75 then
        self:sleep(dt, ground)
        return
    end
    self.lift = math.min(0, self.lift + 0.02 * dt)
    self:graze(dt)
    self.y = self.y + self.lift
end

function Sheep:float(dt, ground)
    self.drop = self.drop - Sheep.fall * dt
    self.turn = self.turn + 0.5 * dt
    self.x = self.x + 0.006 * math.sin(self.age * 1.1) * dt
    self.step = self.step + 1.1 * dt
    self.pace = 0.8
    self.y = math.max(ground, 0) + math.max(self.drop, 0)
    if self.drop <= 0 then
        self.island.residents:tell('landed', self)
    end
end

function Sheep:swim(dt, surface)
    self:face(self:directionTo(0, 0), 2 * dt)
    self:advance(Sheep.speed.swim * dt)
    self.y = surface - 0.0095 + 0.0012 * math.sin(self.age * 5)
    self.pitch = -0.15
    self.step = self.step + 2.4 * dt
    self:ease(1.2, dt)
end

function Sheep:sleep(dt, ground)
    self:ease(0, dt)
    self.lift = math.max(-0.0078, self.lift - 0.012 * dt)
    self.y = ground + self.lift
    self.goal = nil
end

-- Walks from one green place to the next and rests between them. In the rain it runs to a shelter and waits there.
function Sheep:graze(dt)
    local rain = self.island.rain
    local isWet = rain and (rain.x - self.x) ^ 2 + (rain.z - self.z) ^ 2 < (rain.radius * 1.2) ^ 2
    self.isSheltered = isWet and self.isSheltered
    if self.isSheltered then
        self:ease(0, dt)
        return
    end
    if isWet and not self.isRunning then
        self.isRunning = true
        self.goal = self:findShelter()
        self.rest = 0
    end
    if self.rest > 0 then
        self.rest = self.rest - dt
        self:ease(0, dt)
        return
    end
    self.goal = self.goal or self:findMeadow()
    if not self.goal or self:distanceTo(self.goal.x, self.goal.z) < 0.008 then
        self.isSheltered = self.isRunning
        self.goal, self.isRunning = nil, false
        self.rest = self.random:range(1.5, 6)
        return
    end
    self:walk(dt, self.isRunning and Sheep.speed.run or Sheep.speed.walk)
end

function Sheep:walk(dt, speed)
    local away = self:face(self:directionTo(self.goal.x, self.goal.z), 3.2 * dt)
    local ahead = 0.014
    local x, z = self.x + math.sin(self.turn) * ahead, self.z + math.cos(self.turn) * ahead
    if not self:canStand(x, z) then
        self.goal, self.rest = nil, 0.4
        self.turn = self.turn + 1.2
        return
    end
    self:advance(speed * dt * (away < 1 and 1 or 0.3))
    self.step = self.step + speed / 0.0125 * dt
    self:ease(1, dt)
end

function Sheep:canStand(x, z)
    local cell = Grid.cellAt(x, z)
    local water = self.island.water
    return Grid.isInside[cell] and not water.isSea[cell] and water.depths[cell] < 0.003 and math.abs(self.island.land.heights[cell] - self.y) < 0.02
end

-- A place of the meadow a few steps away.
function Sheep:findMeadow()
    local meadow = self.island.survey.meadow
    for _ = 1, 12 do
        if #meadow == 0 then
            return nil
        end
        local cell = meadow[self.random:integer(1, #meadow)]
        local x, z = Grid.x[cell], Grid.z[cell]
        local away = self:distanceTo(x, z)
        if away > 0.02 and away < 0.12 then
            return {x = x, z = z}
        end
    end
    return nil
end

-- The nearest tree, which keeps the rain off.
function Sheep:findShelter()
    local nearest, least = nil, 0.3
    for _, plant in ipairs(self.island.plants.list) do
        local away = self:distanceTo(plant.x, plant.z)
        if (plant.kind == 'tree' or plant.kind == 'pine') and away < least then
            nearest, least = plant, away
        end
    end
    return nearest and {x = nearest.x + 0.012, z = nearest.z + 0.004}
end

return Sheep
