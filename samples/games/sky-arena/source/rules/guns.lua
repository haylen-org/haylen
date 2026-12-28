-- The shots of the planes. Which barrels fire depends on the rank and on the power that a pilot picked up, so the rules and the picture of a match read the same table.
local m = require('haylen.math')

local Guns = {speed = 21, life = 46, damage = 8, radius = 10}

-- Each barrel is a place beside the nose and the angle that its shot leaves by.
local barrels = {
    [2] = {{side = -15, angle = 0}, {side = 15, angle = 0}},
    [3] = {{side = -20, angle = -0.03}, {side = 0, angle = 0}, {side = 20, angle = 0.03}},
    [4] = {{side = -28, angle = -0.04}, {side = -10, angle = 0}, {side = 10, angle = 0}, {side = 28, angle = 0.04}},
}
local fan = {{side = -26, angle = -0.3}, {side = -14, angle = -0.15}, {side = 0, angle = 0}, {side = 14, angle = 0.15}, {side = 26, angle = 0.3}}

function Guns.barrels(plane, count)
    return plane.power == 1 and fan or barrels[count]
end

-- Returns where a shot leaves a plane and how far it flies in each step. The speed of the plane carries it.
function Guns.leave(plane, barrel)
    local angle = plane.angle + barrel.angle
    local forward, side = 70 - math.abs(barrel.side), barrel.side
    local x = plane.x + m.cos(plane.angle) * forward - m.sin(plane.angle) * side
    local y = plane.y + m.sin(plane.angle) * forward + m.cos(plane.angle) * side
    local speed = Guns.speed + plane.speed
    return x, y, m.cos(angle) * speed, m.sin(angle) * speed
end

-- Tells whether a shot that flew from one point by `vx` and `vy` in this step came within reach of a place.
function Guns.reaches(shot, x, y, reach)
    local toX, toY = x - shot.x, y - shot.y
    local along = math.max(0, math.min(1, 1 + (toX * shot.vx + toY * shot.vy) / (shot.vx * shot.vx + shot.vy * shot.vy)))
    local offX, offY = toX + shot.vx * (1 - along), toY + shot.vy * (1 - along)
    return offX * offX + offY * offY < reach * reach
end

return Guns
