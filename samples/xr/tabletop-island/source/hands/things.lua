-- What a hand can take hold of: the animals, the cloud, the sun or the moon, the bowl of seeds and the land. A ray finds the first one that it meets, and a pinch the nearest one within its reach.
local haylen = require('haylen')
local m = require('haylen.math')

local Light = require('view.light')
local Stage = require('view.stage')
local config = require('config')

local Things = haylen.class('Things')

-- How large each thing feels to a hand, in meters, a little larger than it looks.
Things.sizes = {cloud = 0.068, heaven = 0.045, bowl = 0.05, resident = 0.02}

-- The land holds a pinch this far over it.
Things.reach = 0.035

function Things:init(island, cloud)
    self.island, self.cloud = island, cloud
end

-- Calls the function with every thing but the land, each with the middle of its ball and its radius.
function Things:each(fn)
    fn({kind = 'cloud'}, m.vec3(self.cloud.x, self.cloud.y + 0.006, self.cloud.z), Things.sizes.cloud)
    fn({kind = 'heaven'}, Light.onArch(self.island.clock:course()), Things.sizes.heaven)
    fn({kind = 'bowl'}, Stage.bowl + m.vec3(0, 0.018, 0), Things.sizes.bowl)
    for _, resident in ipairs(self.island.residents.list) do
        if resident.kind == 'sheep' or resident.kind == 'crab' or (resident.kind == 'duck' and resident.state == 'swimming') then
            fn({kind = 'resident', resident = resident}, m.vec3(resident.x, resident.y + 0.012 * resident.size, resident.z), Things.sizes.resident)
        end
    end
end

-- The distance at which a ray enters a ball, or nil.
function Things.meet(ray, middle, radius)
    local toward = middle - ray.origin
    local along = toward:dot(ray.direction)
    local aside = toward:dot(toward) - along * along
    if along < 0 or aside > radius * radius then
        return nil
    end
    return along - math.sqrt(radius * radius - aside)
end

-- The thing that a ray meets first, with the `point` where it does and the `distance`, or nil. The option `landOnly` looks for nothing but the land.
function Things:alongRay(ray, landOnly)
    local best
    if not landOnly then
        self:each(function(thing, middle, radius)
            local distance = Things.meet(ray, middle, radius)
            if distance and (not best or distance < best.distance) then
                thing.distance, thing.point, thing.middle = distance, middle, middle
                best = thing
            end
        end)
    end
    local point, distance = self.island.land:raycast(ray)
    if point and (not best or distance < best.distance) then
        return {kind = 'land', point = point, distance = distance}
    end
    return best
end

-- The animal nearest to a point of the table seen from above, no farther than `reach`, or nil.
function Things:residentNear(point, reach)
    local best
    self:each(function(thing, middle)
        local distance = math.sqrt((middle.x - point.x) ^ 2 + (middle.z - point.z) ^ 2)
        if thing.kind == 'resident' and distance <= (best and best.distance or reach) then
            thing.distance, thing.point, thing.middle = distance, middle, middle
            best = thing
        end
    end)
    return best
end

-- The thing that a pinch at a point holds, or nil.
function Things:near(point)
    local best
    self:each(function(thing, middle, radius)
        local distance = (point - middle):length()
        if distance < radius and (not best or distance < best.distance) then
            thing.distance, thing.point, thing.middle = distance, middle, middle
            best = thing
        end
    end)
    if best then
        return best
    end
    if point.x * point.x + point.z * point.z < config.land.radius ^ 2 then
        local height = math.max(0, self.island.land:heightAt(point.x, point.z))
        if math.abs(point.y - height) < Things.reach then
            return {kind = 'land', point = m.vec3(point.x, height, point.z), distance = math.abs(point.y - height)}
        end
    end
    return nil
end

return Things
