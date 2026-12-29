-- The traffic around the player: which cars drive, where they come from and what stands before each of them.
local haylen = require('haylen')
local m = require('haylen.math')

local Driver = require('entities.driver')
local config = require('config')

local Traffic = haylen.class('Traffic')

-- The coats of paint of the cars, which come in turn.
Traffic.paints = {'#EE6A5C', '#5BB8E8', '#F4F1E6', '#7BC96A', '#F7A8C4', '#8E7CD8', '#F2B134'}

-- The seconds between two looks at which cars are far away.
Traffic.look = 0.5

function Traffic:init(city)
    self.city = city
    self.lanes = city.districts.map.lanes
    self.drivers = {}
    self.most = config.traffic.rich
    self.wait = 0

    -- The first cars drive near the mechanic, and later ones come from afar.
    self.first = true
end

function Traffic:setDetail(rich)
    self.most = rich and config.traffic.rich or config.traffic.plain
    for index = self.most + 1, #self.drivers do
        self.drivers[index]:vanish()
    end
end

-- The first car is the red truck of the fire brigade, every fourth one a truck, and the others are small cars.
function Traffic:driver(index)
    if not self.drivers[index] then
        local paint = Traffic.paints[index % #Traffic.paints + 1]
        local truck = index == 1 or index % 4 == 0
        self.drivers[index] = Driver(self.city, truck and 'truck' or 'compact', index == 1 and '#E8402F' or paint, index == 1)
    end
    return self.drivers[index]
end

-- Lets a car drive from a random lane at the right distance, where no other car stands.
function Traffic:bring(driver, least)
    local player = self.city.player.position
    for _ = 1, 8 do
        local lane = self.lanes[math.random(#self.lanes)]
        local share = 0.1 + math.random() * 0.7
        local place = m.vec3(m.lerp(lane.from[1], lane.to[1], share), 0, m.lerp(lane.from[2], lane.to[2], share))
        local distance = place:distance(player)
        if distance > least and distance < config.traffic.gone * 0.8 and self:isFree(place, 11) then
            driver:appear(lane, share)
            return
        end
    end
end

function Traffic:isFree(place, reach)
    for _, driver in ipairs(self.drivers) do
        if driver.alive and driver.position:distance(place) < reach then
            return false
        end
    end
    for _, car in ipairs(self.city.cars) do
        if car.position:distance(place) < reach then
            return false
        end
    end
    return self.city.player.position:distance(place) > reach
end

-- The meters from the front of a car to the nearest thing on its way, and what that is when it may stand there for good: `parked` for a car that a person drives or left, `traffic` for a driver who does not drive the same way or who needs room to go back, and `person` for somebody who walks.
function Traffic:roomAhead(driver)
    return self:scan(driver, driver.position, driver.forward, config.traffic.sight)
end

function Traffic:roomBehind(driver)
    return self:scan(driver, driver.position, driver.forward * -1, config.traffic.sight)
end

-- Whether nobody stands or comes on the lane beside a car.
function Traffic:isClearBeside(driver)
    local sight = Driver.yield.sight
    return self:scan(driver, driver.position + driver:left() * Driver.yield.aside, driver.forward, sight) >= sight
end

-- Looks from the middle of a car at a place along a way.
function Traffic:scan(driver, place, way, sight)
    self.asked, self.place, self.way, self.sight = driver, place, way, sight
    self.room = sight
    self.blocker = nil
    for _, other in ipairs(self.drivers) do
        if other ~= driver and other.alive and not (driver.siren and other.turning) then
            self:measure(other.position, other.length / 2, other.width / 2, other.forward, (other.yields or other.forward:dot(way) < 0.7) and 'traffic' or nil)
        end
    end
    for _, car in ipairs(self.city.cars) do
        self:measure(car.position, car.values.size[3] / 2, car.values.size[1] / 2, car:forward(), 'parked')
    end
    if not self.city.player.car then
        self:measure(self.city.player.position, 0.4, 0.4)
    end
    self.city.people:eachNear(place, sight + driver.length, function(person) self:measure(person.position, 0.3, 0.3, nil, 'person') end)
    return self.room, self.blocker
end

-- Shortens the room before the asking car by a thing at a point with half a length and half a width, along `forward` when it has one.
function Traffic:measure(point, halfLength, halfWidth, forward, blocker)
    local driver, way = self.asked, self.way
    local apartX, apartZ = point.x - self.place.x, point.z - self.place.z
    local ahead = apartX * way.x + apartZ * way.z
    local reach = self.sight + driver.length
    if ahead <= 0 or ahead > reach or math.abs(point.y) > 2 then
        return
    end
    local aside = math.abs(apartX * way.z - apartZ * way.x)
    local along = forward and math.abs(forward.x * way.x + forward.z * way.z) or 0
    local wide = m.lerp(halfLength, halfWidth, along)
    if aside < wide + driver.width / 2 + 0.25 then
        local room = ahead - driver.length / 2 - m.lerp(halfWidth, halfLength, along)
        if room < self.room then
            self.room, self.blocker = room, blocker
        end
    end
end

function Traffic:update(dt)
    self.wait = self.wait - dt
    if self.wait <= 0 then
        self.wait = Traffic.look
        self:refresh()
    end
    for _, driver in ipairs(self.drivers) do
        if driver.alive then
            driver:update(dt)
        end
    end
end

-- Takes the cars away that are far or stuck out of sight, and brings others.
function Traffic:refresh()
    local player = self.city.player.position
    for index = 1, self.most do
        local driver = self:driver(index)
        if driver.alive then
            local distance = driver.position:distance(player)
            if distance > config.traffic.gone or driver.waited > Driver.stuck and distance > config.traffic.near then
                driver:vanish()
            end
        end
        if not driver.alive then
            self:bring(driver, self.first and 16 or config.traffic.near)
        end
    end
    self.first = false
end

function Traffic:step(step)
    for _, driver in ipairs(self.drivers) do
        if driver.alive then
            driver:step(step)
        end
    end
end

function Traffic:hush()
    for _, driver in ipairs(self.drivers) do
        driver:vanish()
    end
end

return Traffic
