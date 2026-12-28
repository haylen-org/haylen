-- What one hand does to the island while it holds something, whatever the hand is: a pinch, the ray of a controller, the mouse, a finger or the ring that a gamepad moves. The hand hands over a ray, and a pinch also the point between its fingers.
local haylen = require('haylen')
local m = require('haylen.math')

local Light = require('view.light')
local config = require('config')

local Grip = haylen.class('Grip')

-- The radius of the ground that a hand moves, and the meters that a held press moves it in a second.
Grip.radius = 0.075
Grip.speed = 0.06

-- How much more than the hand the ground under a pull moves, since it slides back to the sides, and the most that it catches up in a second.
Grip.pull = 1.5
Grip.catch = 0.5

-- The seconds between two seeds of a held press, and how far over the ground a held seed or animal hangs.
Grip.sowing = 0.16
Grip.hanging = 0.034

-- The function `on` of the options hears what the grip did, by its name and its place, for the sounds and the particles.
function Grip:init(island, cloud, on)
    self.island, self.cloud, self.on = island, cloud, on
end

-- Takes hold of a thing that `Things` found. The `tool` says what a press on the land does: `raise`, `lower`, `rain`, `plant`, `time` or `pull`, which moves the ground with the hand.
function Grip:grab(thing, tool, aim)
    self:release()
    self.kind = thing.kind == 'land' and tool or thing.kind
    self.at = thing.point
    self.untilSeed = 0
    if self.kind == 'pull' then
        self.lifted, self.start = 0, self:handHeight(aim)
        -- The ground rises a little toward the fingers at once, so the person feels that they hold it.
        self.island.land:push(self.at.x, self.at.z, 0.004, Grip.radius)
        self.on('grab', self.at)
    elseif self.kind == 'resident' then
        self.resident = thing.resident
        self.resident.held = true
        self.on('lift', self.at, thing.resident)
    elseif self.kind == 'bowl' then
        self.on('seed', self.at)
    elseif self.kind == 'heaven' or self.kind == 'time' then
        self.holdsSun = self.island.clock:isDay()
    end
    self:move(aim, 0)
end

-- The height of the hand over the point that it grabbed: the height of the pinch, or that of the ray where it passes the point.
function Grip:handHeight(aim)
    if aim.point then
        return aim.point.y
    end
    local origin, direction = aim.ray.origin, aim.ray.direction
    local flat = math.sqrt(direction.x ^ 2 + direction.z ^ 2)
    local away = math.sqrt((self.at.x - origin.x) ^ 2 + (self.at.z - origin.z) ^ 2)
    return origin.y + direction.y / math.max(flat, 0.05) * away
end

-- Where the hand points at a height over the block.
function Grip.pointAt(aim, height)
    if aim.point then
        return aim.point
    end
    local origin, direction = aim.ray.origin, aim.ray.direction
    if math.abs(direction.y) < 1e-4 then
        return nil
    end
    local distance = (height - origin.y) / direction.y
    if distance < 0 then
        return nil
    end
    return origin + direction * distance
end

-- Goes on with what the hand holds for the seconds of a frame.
function Grip:move(aim, dt)
    if self.kind and Grip.acts[self.kind] then
        Grip.acts[self.kind](self, aim, dt)
    end
end

-- Lets go. A seed falls onto the land under it, and an animal onto its feet.
function Grip:release()
    local kind = self.kind
    self.kind = nil
    if kind == 'bowl' then
        if self.over then
            self:sow(self.over.x, self.over.z)
        end
    elseif kind == 'cloud' or kind == 'rain' then
        self.cloud:letGo()
    elseif kind == 'resident' then
        self.resident.held = nil
        self.on('drop', self.at, self.resident)
        self.resident = nil
    end
    self.over = nil
end

-- Lets a seed fall on a point, where it grows or, without room or on bare snow, turns to dust.
function Grip:sow(x, z)
    local plant = self.island.plants:sow(x, z)
    self.on(plant and 'sow' or 'refuse', m.vec3(x, math.max(0, self.island.land:heightAt(x, z)), z), plant)
end

-- What each kind of hold does in a frame.
Grip.acts = {}

function Grip.press(self, aim, dt, amount)
    local at = aim.point or self.island.land:raycast(aim.ray)
    if not at then
        return
    end
    self.at = at
    self.island.land:push(at.x, at.z, amount * dt, Grip.radius)
    self.on(amount > 0 and 'raise' or 'lower', at)
end

function Grip.acts.raise(self, aim, dt)
    Grip.press(self, aim, dt, Grip.speed)
end

function Grip.acts.lower(self, aim, dt)
    Grip.press(self, aim, dt, -Grip.speed)
end

function Grip.acts.pull(self, aim, dt)
    local wanted = (self:handHeight(aim) - self.start) * Grip.pull
    local step = m.clamp(wanted - self.lifted, -Grip.catch * dt, Grip.catch * dt)
    if math.abs(step) > 0.0002 then
        self.lifted = self.lifted + step
        self.island.land:push(self.at.x, self.at.z, step, Grip.radius)
        self.on(step > 0 and 'raise' or 'lower', self.at)
    end
end

function Grip.acts.rain(self, aim)
    local at = aim.point or self.island.land:raycast(aim.ray)
    if at then
        self.at = at
    end
    self.cloud:hold(self.at.x, self.at.z)
end

-- Drags the cloud itself, as far as the rim of the block.
function Grip.acts.cloud(self, aim)
    local at = Grip.pointAt(aim, self.cloud.y)
    if at then
        local away = math.sqrt(at.x * at.x + at.z * at.z)
        local share = away > config.land.radius and config.land.radius / away or 1
        self.at = m.vec3(at.x * share, self.cloud.y, at.z * share)
        self.cloud:hold(self.at.x, self.at.z)
    end
end

function Grip.acts.plant(self, aim, dt)
    self.untilSeed = self.untilSeed - dt
    local at = aim.point or self.island.land:raycast(aim.ray)
    if at and self.untilSeed <= 0 then
        self.at = at
        self.untilSeed = Grip.sowing
        self:sow(at.x, at.z)
    end
end

-- Carries a seed out of the bowl. The field `over` tells where it would fall.
function Grip.acts.bowl(self, aim)
    local land = self.island.land
    if aim.point then
        self.at = aim.point
        local inside = aim.point.x ^ 2 + aim.point.z ^ 2 < config.land.radius ^ 2
        self.over = inside and aim.point or nil
        return
    end
    self.over = land:raycast(aim.ray)
    self.at = self.over and self.over + m.vec3(0, Grip.hanging, 0) or Grip.pointAt(aim, config.stand.table + 0.06) or self.at
end

-- Carries an animal over the land and the sea.
function Grip.acts.resident(self, aim)
    local at = aim.point
    if not at then
        local under = self.island.land:raycast(aim.ray)
        at = under and under + m.vec3(0, Grip.hanging, 0) or self.at
    end
    local away = math.sqrt(at.x * at.x + at.z * at.z)
    local share = away > config.land.radius - 0.02 and (config.land.radius - 0.02) / away or 1
    self.at = m.vec3(at.x * share, at.y, at.z * share)
    local resident = self.resident
    resident.x, resident.y, resident.z = self.at.x, self.at.y - 0.02, self.at.z
end

-- Takes the sun or the moon along the arch. A hand that goes on under the horizon takes the held one down, while the other one rises at the far foot.
function Grip.acts.heaven(self, aim)
    local at = aim.point or Grip.onArchPlane(aim.ray)
    if not at then
        return
    end
    self.at = at
    local angle = math.atan(at.y / math.cos(Light.arch.lean), -at.x)
    if angle < -math.pi / 2 then
        angle = angle + 2 * math.pi
    end
    self.island.clock:set((self.holdsSun and config.day.sunrise or config.day.sunset) + 12 * angle / math.pi)
    self.on('time', at)
end

Grip.acts.time = Grip.acts.heaven

-- Where a ray crosses the leaning plane of the arch.
function Grip.onArchPlane(ray)
    local lean = Light.arch.lean
    local normal = m.vec3(0, math.sin(lean), math.cos(lean))
    local slant = ray.direction:dot(normal)
    if math.abs(slant) < 1e-4 then
        return nil
    end
    local distance = -ray.origin:dot(normal) / slant
    return distance > 0 and ray.origin + ray.direction * distance or nil
end

return Grip
