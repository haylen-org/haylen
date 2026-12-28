-- A crab: it climbs out of the sea and scuttles sideways along the beach, stops, lifts its claws and goes on.
local haylen = require('haylen')

local Grid = require('life.grid')
local Resident = require('life.residents.resident')

local Crab = haylen.class('Crab', Resident)

Crab.speed = 0.034

function Crab:init(island, x, z)
    Crab.super.init(self, island, x, z)
    self.size = self.random:range(0.75, 1.0)
    self.rest = 0
    self.height = -0.02
end

function Crab:update(dt)
    self.age = self.age + dt
    if self.held then
        self.step = self.step + 3 * dt
        self:ease(1.4, dt)
        return
    end
    self.height = math.min(0, self.height + 0.02 * dt)
    self.y = self.island.land:heightAt(self.x, self.z) + self.height
    if self.rest > 0 then
        self.rest = self.rest - dt
        self.step = self.step + 0.5 * dt
        self:ease(0.5, dt)
        return
    end
    self.goal = self.goal or self:findBeach()
    if not self.goal or self:distanceTo(self.goal.x, self.goal.z) < 0.006 then
        self.goal, self.rest = nil, self.random:range(1, 4)
        return
    end

    -- A crab goes sideways, so it looks a quarter turn away from its way.
    local way = self:directionTo(self.goal.x, self.goal.z)
    self:face(way + math.pi / 2, 5 * dt)
    self.x = self.x + math.sin(way) * Crab.speed * dt
    self.z = self.z + math.cos(way) * Crab.speed * dt
    self.step = self.step + 4 * dt
    self:ease(1, dt)
end

-- A place of the beach near the crab, or anywhere once it lost its beach.
function Crab:findBeach()
    local beach = self.island.survey.beach
    local best, least
    for _ = 1, 10 do
        if #beach == 0 then
            return nil
        end
        local cell = beach[self.random:integer(1, #beach)]
        local away = self:distanceTo(Grid.x[cell], Grid.z[cell])
        if away > 0.02 and (not least or away < least) then
            best, least = cell, away
        end
    end
    return best and {x = Grid.x[best], z = Grid.z[best]}
end

return Crab
