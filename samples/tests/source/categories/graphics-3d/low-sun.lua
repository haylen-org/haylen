-- The sun of the tests whose effects follow where the sun shows in the view, such as lens flares and light shafts: a handle far out on the sky around the middle of the scene, so the marker of the handle shows where the sun shows, which the person drags or puts where they point.
local haylen = require('haylen')
local m = require('haylen.math')

local LowSun = haylen.class('LowSun')

-- How far the handle stands from the middle of the scene, far enough that it shows close to where the sun shows wherever the camera stands, and the lowest angle above the horizon that a tap puts the sun at.
LowSun.reach = 200
LowSun.lowest = 0.05

-- Takes the directional `light` of the sun, the `center` of the scene it shines on and the `direction` it travels along at the start.
function LowSun:init(light, center, direction)
    self.light = light
    self.center = center
    self:shine(direction:normalized())
end

-- Where the handle of the sun stands.
function LowSun:getPoint()
    return self.point
end

-- The sun shines from the point of its handle toward the middle of the scene.
function LowSun:move(point)
    self:shine((self.center - point):normalized())
end

-- Puts the sun where the ray of a tap or of the action button points, at least a little above the horizon.
function LowSun:aim(ray)
    local toward = ray.direction:normalized()
    if toward.y < math.sin(LowSun.lowest) then
        local level = m.vec3(toward.x, 0, toward.z):normalized()
        toward = level * math.cos(LowSun.lowest) + m.vec3(0, math.sin(LowSun.lowest), 0)
    end
    self:shine(-toward)
end

function LowSun:shine(direction)
    self.light.direction = direction
    self.point = self.center - direction * LowSun.reach
end

-- The angle of the sun above the horizon, in whole degrees.
function LowSun:getElevation()
    return math.floor(math.deg(math.asin(-self.light.direction.y)) + 0.5)
end

return LowSun
