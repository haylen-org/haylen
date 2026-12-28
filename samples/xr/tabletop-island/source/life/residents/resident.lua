-- An animal of the island: where it is, where it looks and how its limbs move, which every kind of animal shares.
local haylen = require('haylen')
local m = require('haylen.math')

local Resident = haylen.class('Resident')

function Resident:init(island, x, z)
    self.island = island
    -- The animals move with the frames, so each one draws from a seed of its own and never changes who comes next.
    self.random = m.random(island.residents.random:integer(1, 1000000))
    self.x, self.y, self.z = x, 0, z
    self.turn = self.random:range(0, 2 * math.pi)
    self.pitch = 0
    self.size = 1
    -- Where the limbs are in their step, how far they go and how far the wings hang up or down.
    self.step, self.pace, self.hang = 0, 0, 0
    self.age = 0
end

-- Turns toward a direction by at most `most` radians.
function Resident:face(goal, most)
    local away = (goal - self.turn + math.pi) % (2 * math.pi) - math.pi
    self.turn = self.turn + m.clamp(away, -most, most)
    return math.abs(away)
end

-- Goes ahead by a distance.
function Resident:advance(distance)
    self.x = self.x + math.sin(self.turn) * distance
    self.z = self.z + math.cos(self.turn) * distance
end

function Resident:directionTo(x, z)
    return math.atan(x - self.x, z - self.z)
end

function Resident:distanceTo(x, z)
    return math.sqrt((x - self.x) ^ 2 + (z - self.z) ^ 2)
end

-- Eases the pace of the limbs toward a goal.
function Resident:ease(pace, dt)
    self.pace = self.pace + (pace - self.pace) * math.min(1, 6 * dt)
end

-- Whether the animal left the island for good.
function Resident:isGone()
    return false
end

return Resident
