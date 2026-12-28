-- The frost blower: a cold breath for as long as the trigger is held. A robot that stands in it long enough freezes to a statue of ice, which the next hit of anything breaks.
local haylen = require('haylen')
local m = require('haylen.math')

local Weapon = require('weapons.weapon')
local sound = require('systems.sound')

local Frost = haylen.class('Frost', Weapon)

Frost.color = '#BFEFFF'

-- The meters from the blower within which the breath reaches all of what stands there, since the middle of a robot that touches the blower lies in no direction.
Frost.touch = 1.2

-- The snow that leaves the blower in a second, and the seconds between two calls that frighten the people around.
Frost.snow = 90
Frost.beat = 0.6

function Frost:init(arsenal)
    self.stream = {}
    self.called = 0
    Frost.super.init(self, arsenal, 'frost')
end

-- Blows while the trigger is down and cold is left, which is no shot that kicks. A blower that ran empty starts again once a tenth of its cold is back.
function Frost:pull(dt, pressed, down, muzzle, direction)
    local blows = down and (self.voice and self.ammo > 0 or pressed and self.ammo >= self.values.most * 0.1)
    if not blows then
        self:release()
        return false
    end
    self.ammo = math.max(0, self.ammo - self.values.drain * dt)
    self.wait = self.values.wait
    self.voice = self.voice or sound.loop('loops/frost.ogg', {bus = 'sfx', volume = 0.7, position = muzzle, reach = 5})
    self.voice.position = muzzle
    self.arsenal:light(muzzle, Frost.color, 0.35)
    self.city.effects:blow(muzzle, direction, Frost.snow * dt, self.stream)
    self:chillAround(dt, muzzle, direction)

    self.called = self.called - dt
    if self.called <= 0 then
        self.called = Frost.beat
        self.city:noise(muzzle, self.values.noise)
    end
    return false
end

function Frost:release()
    if self.voice then
        sound.stop(self.voice)
        self.voice = nil
    end
end

-- Cools every robot and the stolen truck inside of the breath, the more the nearer they stand.
function Frost:chillAround(dt, muzzle, direction)
    local city, values = self.city, self.values
    for _, robot in ipairs(city.robots.robots) do
        local share = robot.alive and self:shareAt(robot:middle(), muzzle, direction) or 0
        if share > 0 then
            robot:chill(share * dt / values.freeze, values.hold)
        end
    end
    local truck = city.missions.runaway
    if truck and truck.alive then
        truck:chill(self:shareAt(truck.position + m.vec3(0, 1.4, 0), muzzle, direction) * dt / values.freeze)
    end
end

-- How much of the breath reaches a point: all of it at the blower, half of it at its end and nothing outside of its cone or behind a wall.
function Frost:shareAt(point, muzzle, direction)
    local way = point - muzzle
    local distance = way:length()
    if distance > self.values.reach then
        return 0
    elseif distance < Frost.touch then
        return 1
    end
    local angle = math.acos(m.clamp(way:dot(direction) / distance, -1, 1))
    local wide = self.values.angle + 0.6 / distance
    if angle > wide or not self.city.view:isFree(muzzle, point) then
        return 0
    end
    return m.lerp(1, 0.5, distance / self.values.reach)
end

return Frost
