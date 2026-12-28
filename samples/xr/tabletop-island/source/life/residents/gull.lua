-- A gull: it circles over the island, beats its wings now and then and glides between, and leaves once the trees that brought it are gone.
local haylen = require('haylen')
local m = require('haylen.math')

local Resident = require('life.residents.resident')

local Gull = haylen.class('Gull', Resident)

function Gull:init(island, x, z)
    Gull.super.init(self, island, x, z)
    self.size = self.random:range(0.9, 1.1)
    self.angle = self.random:range(0, 2 * math.pi)
    self.radius = self.random:range(0.13, 0.26)
    self.height = self.random:range(0.17, 0.22)
    self.away = 1
end

function Gull:update(dt)
    self.age = self.age + dt
    self.away = m.clamp(self.away + (self.isLeaving and 0.25 or -0.25) * dt, 0, 1)
    local far = self.away * self.away
    self.angle = self.angle - dt * 0.085 / self.radius
    local radius = self.radius * (1 + 0.18 * math.sin(self.age * 0.37)) + far * 0.9
    self.x, self.z = math.cos(self.angle) * radius, math.sin(self.angle) * radius
    self.y = self.height + 0.02 * math.sin(self.age * 0.6) + far * 0.4
    self.turn = math.atan(math.sin(self.angle), -math.cos(self.angle))
    self.roll = -0.28

    local isBeating = math.sin(self.age * 0.9 + self.size * 20) > 0.1 or far > 0.05
    self.step = self.step + 2.6 * dt
    self:ease(isBeating and 0.9 or 0.06, dt)
    self.hang = self.hang + ((isBeating and 0 or 0.22) - self.hang) * math.min(1, 4 * dt)
end

function Gull:isGone()
    return self.isLeaving and self.away >= 1
end

return Gull
