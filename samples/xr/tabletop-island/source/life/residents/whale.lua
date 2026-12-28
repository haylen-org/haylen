-- A small whale: it swims around the island where the sea is deep and wide, comes up to breathe and dives where the way gets shallow.
local haylen = require('haylen')

local Resident = require('life.residents.resident')

local Whale = haylen.class('Whale', Resident)

Whale.radius = 0.338
Whale.speed = 0.042

-- The height at which it swims under water and how far it comes up, in meters, and the seconds between two breaths.
Whale.deep = -0.026
Whale.rise = 0.021
Whale.breath = 11

function Whale:init(island, x, z)
    Whale.super.init(self, island, x, z)
    self.size = 0.72
    self.angle = math.atan(z, x)
    self.untilBreath = 3
    self.shown = 0
end

function Whale:update(dt)
    self.age = self.age + dt
    self.angle = self.angle + dt * Whale.speed / Whale.radius
    self.untilBreath = self.untilBreath - dt
    local since = Whale.breath - self.untilBreath
    if self.untilBreath <= 0 then
        self.untilBreath = Whale.breath
        self.hasBlown = false
    end

    -- An arc of four seconds takes the back of the whale out of the water, and it blows at its top.
    local arc = since < 4 and math.sin(math.pi * since / 4) or 0
    if arc > 0.9 and not self.hasBlown then
        self.hasBlown = true
        self.island.residents:tell('blew', self)
    end
    self.x, self.z = math.cos(self.angle) * Whale.radius, math.sin(self.angle) * Whale.radius
    local bed = self.island.land:heightAt(self.x, self.z)
    self.isHidden = bed > -0.03
    self.shown = math.max(0, math.min(1, self.shown + ((self.isHidden or self.isLeaving) and -1.5 or 0.8) * dt))
    self.y = Whale.deep + Whale.rise * arc
    self.turn = math.atan(-math.sin(self.angle), math.cos(self.angle))
    self.pitch = since < 4 and -0.32 * math.cos(math.pi * since / 4) or 0
    self.step = self.step + 0.55 * dt
    self.pace = 1
end

function Whale:isGone()
    return self.isLeaving and self.shown <= 0
end

return Whale
