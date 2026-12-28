-- The firework tube: a rocket that finds its own way to the robot before the mechanic and bursts into stars, which throw everything around.
local assets = require('haylen.assets')
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')

local Weapon = require('weapons.weapon')
local sound = require('systems.sound')

local Rocket = haylen.class('Rocket', Weapon)

Rocket.color = '#FFC36B'

-- The angle in radians within which a rocket takes a target, how fast it turns toward it, and how near it bursts.
Rocket.seek = {angle = 0.6, turn = 5.5, near = 0.9}

function Rocket:init(arsenal)
    local model = assets.load('models/props/rocket.glb')
    self.look = {mesh = model.meshes[1], materials = model.materials, shape = physics3d.newSphere(0.12, {density = 900})}
    Rocket.super.init(self, arsenal, 'rocket')
    self:prepare(self.look)
end

function Rocket:shoot(muzzle, direction)
    self:fly({look = self.look, speed = self.values.speed, gravity = 0, life = self.values.life, way = direction, target = self:findTarget(muzzle, direction)}, muzzle, direction)
    self.arsenal:light(muzzle, Rocket.color, 2)
    sound.play('rocket', muzzle)
    self.city:noise(muzzle, self.values.noise)
end

-- The robot or the stolen truck that is the nearest to the line of the shot and behind no wall, as a function that returns its middle while it lives, or `nil`.
function Rocket:findTarget(from, direction)
    local best, least = nil, Rocket.seek.angle
    for _, robot in ipairs(self.city.robots.robots) do
        if robot.alive then
            local angle = self:angleTo(robot:middle(), from, direction)
            if angle < least then
                best, least = function() return robot.alive and robot:middle() end, angle
            end
        end
    end
    local truck = self.city.missions.runaway
    if truck and truck.alive and self:angleTo(truck.position + m.vec3(0, 1.3, 0), from, direction) < least then
        best = function() return truck.alive and truck.position + m.vec3(0, 1.3, 0) end
    end
    return best
end

function Rocket:angleTo(point, from, direction)
    local way = point - from
    local distance = way:length()
    if distance > self.values.reach or not self.city.view:isFree(from, point) then
        return math.huge
    end
    return math.acos(m.clamp(way:dot(direction) / distance, -1, 1))
end

-- Turns the rocket toward its target, which it bursts beside, and leaves a tail of sparks.
function Rocket:follow(flight, dt)
    local goal = flight.target and flight.target()
    if goal then
        local way = goal - flight.place
        if way:length() < Rocket.seek.near then
            flight.age = flight.life + 1
        else
            flight.way = flight.way:lerp(way:normalized(), m.dampFactor(Rocket.seek.turn, dt)):normalized()
        end
    end
    flight.body.linearVelocity = flight.way * self.values.speed
    flight.rotation = m.lookRotation(flight.way, m.up()) * m.fromAxisAngle(m.vec3(0, 0, 1), flight.age * 9)
    self.city.effects:pour('embers', flight.stream, flight.place - flight.way * 0.25, 110 * dt)
end

function Rocket:land(flight)
    self.city.effects:firework(flight.place)
    sound.play('stars', flight.place)
    self.city:burst(flight.place, self.values.damage)
end

return Rocket
