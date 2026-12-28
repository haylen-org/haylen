-- The stolen truck of the third task, with the robot that stole it on its roof. It runs through the city without a look at the lights, until enough bolts or bumps stop it.
local assets = require('haylen.assets')
local haylen = require('haylen')
local m = require('haylen.math')

local Driver = require('entities.driver')
local config = require('config')
local sound = require('systems.sound')

local Runaway = haylen.class('Runaway', Driver)

-- The seconds after a hit in which the next one does not count, and the share of its speed that a hit leaves.
Runaway.mercy = 0.9
Runaway.slowed = 0.35

-- How high the robot stands on the truck.
Runaway.roof = m.vec3(0, 2.3, 0.6)

function Runaway:init(city)
    Driver.init(self, city, 'truck', '#8E5CD0', false)
    self.thief = assets.load('models/robots/courier.glb'):instantiate(self.node, {name = 'thief'})
    self.thief.position = Runaway.roof
end

function Runaway:appear(lane, share)
    Driver.appear(self, lane, share)
    self.hits = 0
    self.mercy = 0
    self.cold = 0
    self.body.data = {runaway = self}
end

-- Stays within the streets of its district, away from the mechanic where it has the choice.
function Runaway:enter(lane)
    Driver.enter(self, lane)
    local player = self.city.player.position
    local best = -math.huge
    for _, index in ipairs(lane.next) do
        local after = self.city.traffic.lanes[index]
        local place = m.vec3(after.to[1], 0, after.to[2])
        local home = place.x > 20 and place.z < -20 and 60 or 0
        local score = place:distance(player) + home + math.random() * 30
        if score > best then
            best, self.after = score, after
        end
    end
end

-- Keeps ahead of the mechanic, and waits a little for one who fell behind.
function Runaway:allowed()
    local values = config.tasks.chase
    local distance = self.position:distance(self.city.player.position)
    local speed = values.speed * m.lerp(1.15, 0.6, m.saturate((distance - values.near) / 60))
    self.blocked = false
    return self.turning and not self.turning.straight and speed * 0.75 or speed
end

-- Takes a hit of a bolt or of a bumper and returns whether it counted.
function Runaway:hurt(strength)
    if self.mercy > 0 or not self.alive then
        return false
    end
    self.hits = self.hits + strength
    self.mercy = Runaway.mercy
    self.speed = self.speed * Runaway.slowed
    self.city.effects:burst(self.position + m.vec3(0, 1.6, 0))
    sound.play('clang', self.position)
    return true
end

-- Cools the truck by a share, whose engine coughs each time it is cold through.
function Runaway:chill(share)
    self.cold = self.cold + share * 0.5
    if self.cold >= 1 and self:hurt(1) then
        self.cold = 0
        self.city.effects:freeze(self.position + m.vec3(0, 1.4, 0))
    end
end

function Runaway:update(dt)
    self.mercy = math.max(0, self.mercy - dt)
    Driver.update(self, dt)
    self.city.effects:trail(self.position + self.rotation:rotate(m.vec3(0, 0.6, self.length / 2)), dt, self)
    local car = self.city.player.car
    if car and car.speed > 3 and car:distanceTo(self.position) < self.length / 2 + 0.5 then
        self:hurt(1)
    end
end

return Runaway
