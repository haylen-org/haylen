-- A runner who follows a path from its start to its goal at a steady speed, rests there for a moment and starts over, so a path shows as the way somebody goes.
local haylen = require('haylen')
local m = require('haylen.math')

local Art = require('categories.algorithms.art')

local Runner = haylen.class('Runner')

Runner.rest = 1.2

-- The runner is `height` world units tall and runs `speed` world units a second.
function Runner:init(art, height, speed)
    self.art, self.height, self.speed = art, height, speed
    self.points, self.lengths = {}, {}
    self.time, self.distance, self.waited, self.left = 0, 0, 0, false
    self.x, self.y = 0, 0
end

-- Starts over at the first point of a flat list of points, and stands still on a single one.
function Runner:follow(points)
    self.points, self.lengths, self.length = points, {}, 0
    for index = 3, #points, 2 do
        local length = m.vec2(points[index] - points[index - 2], points[index + 1] - points[index - 1]):length()
        self.lengths[#self.lengths + 1] = length
        self.length = self.length + length
    end
    self.distance, self.waited = 0, 0
    self:place()
end

-- Moves on by `dt` seconds at `pace` times the speed, which is 1 by default.
function Runner:update(dt, pace)
    self.time = self.time + dt
    if self.distance < self.length then
        self.distance = math.min(self.length, self.distance + self.speed * (pace or 1) * dt)
    else
        self.waited = self.waited + dt
        if self.waited > Runner.rest then
            self.distance, self.waited = 0, 0
        end
    end
    self:place()
end

-- Finds the point of the path at the distance run, and the side the runner faces.
function Runner:place()
    local points, rest = self.points, self.distance
    self.x, self.y = points[1], points[2]
    for index, length in ipairs(self.lengths) do
        local fromX, fromY, toX, toY = points[index * 2 - 1], points[index * 2], points[index * 2 + 1], points[index * 2 + 2]
        local share = length > 0 and math.min(1, rest / length) or 1
        self.x, self.y = m.lerp(fromX, toX, share), m.lerp(fromY, toY, share)
        if math.abs(toX - fromX) > length * 0.1 then
            self.left = toX < fromX
        end
        rest = rest - length
        if rest <= 0 then
            return
        end
    end
end

function Runner:draw(layer)
    local running = self.length > 0 and self.distance < self.length
    Art.shadow(self.x, self.y, self.height * 0.48, layer)
    self.art:runner(self.x, self.y + self.height * 0.02, self.height, running and self.time or nil, layer + 1, self.left)
end

return Runner
