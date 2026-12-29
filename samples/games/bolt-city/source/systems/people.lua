-- The people on the streets around the player, and what frightens them.
local haylen = require('haylen')
local m = require('haylen.math')

local Person = require('entities.person')
local config = require('config')

local People = haylen.class('People')

People.look = 0.5

-- How near a robot that attacks frightens somebody.
People.fear = 11

-- The seconds for which a car looks ahead for people, and the speed from which they leap out of its way.
People.warning = 0.8
People.leapFrom = 2.5

function People:init(city)
    self.city = city
    self.people = {}
    self.most = config.people.rich
    self.wait = 0

    -- The first people stand near the mechanic, and later ones come from afar.
    self.first = true
end

function People:setDetail(rich)
    self.most = rich and config.people.rich or config.people.plain
    for index = self.most + 1, #self.people do
        self.people[index]:vanish()
    end
end

function People:person(index)
    if not self.people[index] then
        local models = config.people.models
        self.people[index] = Person(self.city, models[index % #models + 1])
    end
    return self.people[index]
end

function People:refresh()
    local player = self.city.player.position
    for index = 1, self.most do
        local person = self:person(index)
        if person.alive and person.position:distance(player) > config.people.gone then
            person:vanish()
        end
        if not person.alive then
            local place = self.city.paths:randomWalk(player, self.first and 6 or config.people.near, config.people.gone * 0.85)
            if place then
                person:appear(place)
            end
        end
    end
    self.first = false
end

-- Calls `visit` with everybody within a distance of a point.
function People:eachNear(point, reach, visit)
    for _, person in ipairs(self.people) do
        if person.alive and person.position:distance(point) < reach then
            visit(person)
        end
    end
end

-- A loud noise makes people run from its place.
function People:hear(place, range)
    self:eachNear(place, range, function(person)
        if person.state ~= 'fleeing' and person.state ~= 'cowering' then
            person:startle(place)
        end
    end)
end

function People:update(dt)
    self.wait = self.wait - dt
    if self.wait <= 0 then
        self.wait = People.look
        self:refresh()
        self:fearRobots()
    end
    for _, person in ipairs(self.people) do
        if person.alive then
            person:update(dt)
        end
    end
    local car = self.city.player.car
    if car then
        local size = car.values.size
        self:makeWay(car.position, car:forward(), size[1], size[3], math.max(0, car.ahead) * People.warning, car.speed > People.leapFrom)
    end
end

function People:fearRobots()
    for _, robot in ipairs(self.city.robots.robots) do
        if robot:isAttacking() then
            self:hear(robot.position, People.fear)
        end
    end
end

-- Lets the people before a car at a place, of a width and a length, step to the side it leaves free, as far ahead as `sight` meters, and keeps everybody out of it. A fast car makes them leap and run.
function People:makeWay(place, forward, width, length, sight, fast)
    local aside = m.vec3(-forward.z, 0, forward.x)
    local reach = length / 2 + sight + 0.6
    local half = width / 2 + 0.55
    self:eachNear(place, reach + 1, function(person)
        local apart = person.position - place
        local ahead, side = apart:dot(forward), apart:dot(aside)
        if ahead < -length / 2 - 0.4 or ahead > reach or math.abs(side) > half then
            return
        end
        person:dodge(aside * (side < 0 and -1 or 1), fast and 7 or 2.5)
        if fast and person.state ~= 'fleeing' then
            person:startle(place)
        end
    end)
end

function People:step(step)
    for _, person in ipairs(self.people) do
        if person.alive then
            person:step(step)
        end
    end
end

return People
