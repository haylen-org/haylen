-- A family of ducks: the mother swims around the largest pond and her ducklings follow in a line. They come down from the sky once a pond is large enough and fly on when it dries out.
local haylen = require('haylen')

local Grid = require('life.grid')
local Resident = require('life.residents.resident')

local Duck = haylen.class('Duck', Resident)

Duck.speed = {swim = 0.02, fly = 0.17}

-- How far each duckling keeps behind the one before it, in meters.
Duck.gap = 0.016

-- The function takes the duck that this one follows, or nil for the mother.
function Duck:init(island, x, z, leader)
    Duck.super.init(self, island, x, z)
    self.leader = leader
    self.size = leader and 0.62 or 1.05
    self.state = 'coming'
    self.height = 0.3 + (leader and leader.height - 0.3 + 0.03 or 0)
    self.x, self.z = x + 0.5, z - 0.35
end

function Duck:update(dt)
    self.age = self.age + dt
    if self.held then
        self.step = self.step + 4 * dt
        self:ease(1.4, dt)
        return
    end
    if self.state == 'swimming' then
        self:swim(dt)
    else
        self:fly(dt)
    end
end

-- Comes down toward the pond, or climbs away from it.
function Duck:fly(dt)
    local isLeaving = self.state == 'leaving'
    local goal = isLeaving and {x = self.x - 1, z = self.z - 0.6} or self:pondPlace()
    if not goal then
        self.state = 'leaving'
        return
    end
    self:face(self:directionTo(goal.x, goal.z), 4 * dt)
    local away = self:distanceTo(goal.x, goal.z)
    local speed = isLeaving and Duck.speed.fly or math.min(Duck.speed.fly, 0.05 + away)
    self:advance(speed * dt)
    self.height = isLeaving and self.height + 0.09 * dt or math.min(self.height, away * 0.55)
    self.y = self:waterAt() + self.height
    self.step = self.step + 5 * dt
    self.pace, self.pitch = 1.5, isLeaving and -0.3 or 0.15
    if not isLeaving and self.height < 0.004 then
        self.state, self.height = 'swimming', 0
        self.island.residents:tell('splashed', self)
    end
end

function Duck:waterAt()
    return math.max(0, self.island.water:surfaceAt(self.x, self.z))
end

-- The place of the pond that this duck lands on: near its middle.
function Duck:pondPlace()
    local pond = self.island.survey.pond
    if #pond < self.island.residents.needs.duck.leave then
        return nil
    end
    if not self.spot or not self:isWater(self.spot.x, self.spot.z) then
        local cell = pond[self.random:integer(1, #pond)]
        self.spot = {x = Grid.x[cell], z = Grid.z[cell]}
    end
    return self.spot
end

function Duck:isWater(x, z)
    local cell = Grid.cellAt(x, z)
    return self.island.water.depths[cell] > 0.0022
end

function Duck:swim(dt)
    if #self.island.survey.pond < self.island.residents.needs.duck.leave then
        self.state = 'leaving'
        return
    end
    local goal
    if self.leader and self.leader.state == 'swimming' then
        local leader = self.leader
        goal = {x = leader.x - math.sin(leader.turn) * Duck.gap * leader.size, z = leader.z - math.cos(leader.turn) * Duck.gap * leader.size}
    else
        goal = self:pondPlace()
    end
    local away = goal and self:distanceTo(goal.x, goal.z) or 0
    if goal and away > 0.004 then
        self:face(self:directionTo(goal.x, goal.z), 2.6 * dt)
        local speed = self.leader and math.min(Duck.speed.swim * 1.7, away * 2.2) or Duck.speed.swim
        local ahead = self.x + math.sin(self.turn) * 0.009
        if self.leader or self:isWater(ahead, self.z + math.cos(self.turn) * 0.009) then
            self:advance(speed * dt)
        else
            self.spot = nil
            self.turn = self.turn + 2 * dt
        end
    elseif not self.leader then
        self.spot = nil
    end
    self.y = self:waterAt() + 0.0005 * math.sin(self.age * 3 + self.size * 9) - 0.0006
    self.pitch = 0
    self.step = self.step + 1.6 * dt
    self:ease(1, dt)
end

function Duck:isGone()
    return self.state == 'leaving' and self.height > 0.5
end

return Duck
