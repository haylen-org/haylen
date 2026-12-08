local m = require('haylen.math')

local Drive = {}
Drive.__index = Drive

Drive.block = 400
Drive.capacity = 90
Drive.maxSpeed = 240
Drive.historySize = 72
Drive.routes = {
    {name = 'Downtown', streets = {'Nations Avenue', 'Lake Drive', 'Horizon Avenue', 'Market Street', 'Central Avenue'}, blocks = {2, 7, 5, 8, 8}, turns = {1, -1, -1, 1, 1}},
    {name = 'Lakeside Park', streets = {'Lake Drive', 'Flower Avenue', 'Lake Bridge', 'Park Drive'}, blocks = {2, 5, 4, 5}, turns = {-1, 1, 1, -1}},
    {name = 'North Station', streets = {'Horizon Avenue', 'Station Street', 'North Avenue'}, blocks = {3, 4, 8}, turns = {1, -1, 1}},
}

local turnSpeed = 7
local braking = 1.8
local coldPressure = {2.4, 2.4, 2.3, 2.3}

function Drive.new()
    local self = setmetatable({}, Drive)
    self.speed, self.acceleration, self.power = 87 / 3.6, 0, 0
    self.energy = Drive.capacity * 0.72
    self.trip = {distance = 128.4, energy = 128.4 / 6.36, seconds = 96 * 60}
    self.rangeDistance, self.rangeEnergy = self.trip.distance, self.trip.energy
    self.clock = (10 * 60 + 24) * 60
    self.time, self.travelled, self.sampleTime = 0, 0, 0
    self.cruise, self.eco, self.laneAssist = 100, true, true
    self.wet, self.paused = false, false
    self.coolant = 0.5
    self.pressure = {table.unpack(coldPressure)}
    self.history = {}
    for index = 1, Drive.historySize do
        local phase = (index - 1) / (Drive.historySize - 1)
        self.history[index] = 8.8 + 5.8 * phase - 1.25 * math.cos(phase * 7.5 * math.pi) + 1.15 * math.sin(phase * 7)
    end
    self.consumption = 100 / 6.4
    self.history[Drive.historySize] = self.consumption
    self.traffic = {{lane = -1, distance = 27}, {lane = 1, distance = 31}}
    self.starts = 0
    self:startRoute(1)
    self.power = self:motorPower()
    return self
end

function Drive:startRoute(index)
    self.starts = self.starts + 1
    self.routeIndex = index
    self.route = Drive.routes[index]
    self.segment = 1
    self.segmentDistance = 0
    self.x, self.y = 0, 0
    self.headingX, self.headingY = 0, -1
    self.arrived = false
end

function Drive:resetTrip()
    self.trip.distance, self.trip.energy, self.trip.seconds = 0, 0, 0
end

function Drive:changeCruise(delta)
    self.cruise = m.clamp(self.cruise + delta, 30, 130)
end

function Drive:segmentLength(index)
    return self.route.blocks[index] * Drive.block
end

function Drive:distanceToTurn()
    return self:segmentLength(self.segment) - self.segmentDistance
end

function Drive:distanceToDestination()
    local distance = self:distanceToTurn()
    for index = self.segment + 1, #self.route.blocks do
        distance = distance + self:segmentLength(index)
    end
    return distance
end

function Drive:secondsFor(distance)
    local average = math.max(20, self.cruise * 0.45)
    return distance / 1000 / average * 3600
end

function Drive:minutesToDestination()
    return math.ceil(self:secondsFor(self:distanceToDestination()) / 60)
end

function Drive:targetSpeed()
    if self.arrived or self.energy <= 0 then
        return 0
    end
    local cruise = self.cruise * (self.eco and 0.88 or 1) / 3.6
    cruise = cruise * (1 + 0.09 * math.sin(self.time * 0.23) + 0.04 * math.sin(self.time * 0.71))
    local endSpeed = self.segment == #self.route.blocks and 0 or turnSpeed
    local distance = self:distanceToTurn()
    local approach = math.sqrt(endSpeed ^ 2 + 2 * braking * math.max(0, distance - 10))
    if endSpeed == 0 and distance < 10 then
        approach = math.min(math.sqrt(2 * braking * distance), 3)
    end
    return math.min(cruise, approach)
end

function Drive:motorPower()
    local speed, mass = self.speed, 2100
    local air = 0.5 * 1.2 * 0.24 * 2.4 * speed ^ 3
    local rolling = 0.009 * mass * 9.81 * speed
    local inertia = mass * self.acceleration * speed
    local wheels = (air + rolling + inertia) / 1000
    local motor = wheels > 0 and wheels / 0.9 or wheels * 0.7
    return motor + (self.eco and 0.7 or 1.1)
end

function Drive:advance(distance)
    local remaining = distance
    while remaining > 0 and not self.arrived do
        local step = math.min(remaining, self:distanceToTurn())
        self.x = self.x + self.headingX * step
        self.y = self.y + self.headingY * step
        self.segmentDistance = self.segmentDistance + step
        remaining = remaining - step
        if self:distanceToTurn() <= 0 then
            if self.segment == #self.route.blocks then
                self.arrived = true
            else
                local turn = self.route.turns[self.segment]
                self.headingX, self.headingY = -self.headingY * turn, self.headingX * turn
                self.segment = self.segment + 1
                self.segmentDistance = 0
            end
        end
    end
    return distance - remaining
end

function Drive:update(dt)
    if self.paused then
        return
    end
    self.time = self.time + dt
    self.clock = self.clock + dt

    local wanted = (self:targetSpeed() - self.speed) * 0.9
    self.tractionActive = self.wet and wanted > 0.55
    self.absActive = self.wet and wanted < -1.2
    local acceleration = self.tractionActive and 0.55 or (self.eco and 1.35 or 1.9)
    local deceleration = self.absActive and braking or braking * 1.4
    local target = m.clamp(wanted, -deceleration, acceleration)
    self.acceleration = target + (self.acceleration - target) * math.exp(-dt * 3)
    self.speed = math.max(0, self.speed + self.acceleration * dt)

    local step = self:advance(self.speed * dt)
    if self.arrived then
        self.speed, self.acceleration = 0, 0
    end
    self.travelled = self.travelled + step
    self:useEnergy(dt, step)
    self:moveTraffic(dt)

    local temperature = 0.33 + math.min(math.abs(self.power) / 140, 1) * 0.54
    self.coolant = temperature + (self.coolant - temperature) * math.exp(-dt * 0.024)
    for index, cold in ipairs(coldPressure) do
        local warm = cold + 0.1 * math.min(self.speed / 25, 1)
        self.pressure[index] = warm + (self.pressure[index] - warm) * math.exp(-dt * 0.02)
    end
end

function Drive:useEnergy(dt, step)
    self.power = self:motorPower()
    local used = self.power * dt / 3600
    local energy = m.clamp(self.energy - used, 0, Drive.capacity)
    local net, distance = self.energy - energy, step / 1000
    self.energy = energy
    self.rangeEnergy = self.rangeEnergy + net
    self.rangeDistance = self.rangeDistance + distance
    self.trip.energy = self.trip.energy + net
    self.trip.distance = self.trip.distance + distance
    self.trip.seconds = self.trip.seconds + dt

    if step > 0 then
        local instant = used * 100000 / step
        local weight = 1 - math.exp(-step / 420)
        self.consumption = self.consumption + (instant - self.consumption) * weight
    end

    self.sampleTime = self.sampleTime + dt
    if self.sampleTime >= 0.5 then
        self.sampleTime = self.sampleTime % 0.5
        table.move(self.history, 2, Drive.historySize, 1)
        self.history[Drive.historySize] = self.consumption
    end
end

function Drive:charge()
    return self.energy / Drive.capacity
end

function Drive:averageEfficiency()
    if self.trip.energy <= 0 or self.trip.distance == 0 then
        return nil
    end
    return self.trip.distance / self.trip.energy
end

function Drive:range()
    return self.energy * self.rangeDistance / self.rangeEnergy
end

function Drive:moveTraffic(dt)
    if self.speed == 0 then
        return
    end
    for index, car in ipairs(self.traffic) do
        local relative = 1.55 * math.sin(self.time * 0.17 + index * 1.9) - 0.3
        car.distance = 20 + (car.distance - 20 + relative * dt) % 46
    end
end

function Drive:signal()
    if self.segment < #self.route.blocks and self:distanceToTurn() <= 160 then
        return self.time % 0.8 < 0.45, self.route.turns[self.segment]
    end
    return false, 0
end

return Drive
