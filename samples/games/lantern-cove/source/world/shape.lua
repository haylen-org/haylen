-- The shape of the islands: the height of the ground at every point, from the shores, the hills and the flat places of the map. The terrain, its paint and the places of the plants all read it, so they agree.
local m = require('haylen.math')

local config = require('config')

local Shape = {noise = m.noise2d(11)}

-- How far a point lies outside the shore of an island, negative inside it. The shore winds in and out by three meters.
function Shape.beyondShore(island, x, z)
    local dx, dz = x - island.x, z - island.z
    local angle = math.atan(dz, dx)
    local wind = 1.8 * math.sin(3 * angle + island.x + 1) + 1.1 * math.sin(5 * angle + island.z + 2.3)
    return math.sqrt(dx * dx + dz * dz) - island.radius - wind * island.radius / 36
end

-- The ground of an island alone: a beach that rises slowly out of the sea to the plain in its middle.
function Shape.islandHeight(island, x, z)
    local beyond = Shape.beyondShore(island, x, z)
    local under = config.terrain.bed * m.smoothstep(-2, 13, beyond)
    local over = island.height * (1 - m.smoothstep(-11, 1, beyond))
    return under + over
end

function Shape.hillHeight(x, z)
    local height = 0
    for _, hill in ipairs(config.hills) do
        local dx, dz = x - hill.x, z - hill.z
        local share = math.sqrt(dx * dx + dz * dz) / hill.radius
        height = height + hill.height * (1 - m.smoothstep(0, 1, share))
    end
    return height
end

-- The height of the ground over the sea at a point.
function Shape.height(x, z)
    local height = config.terrain.bed
    for _, island in ipairs(config.islands) do
        height = math.max(height, Shape.islandHeight(island, x, z))
    end
    height = height + Shape.hillHeight(x, z)

    -- Small bumps roughen the land and leave the beach and the bed smooth.
    local bumps = Shape.noise:fractal(x / 9, z / 9, {octaves = 3}) * 0.45
    height = height + bumps * m.smoothstep(0.8, 2.2, height)

    for _, flat in ipairs(config.flats) do
        local dx, dz = x - flat.x, z - flat.z
        local distance = math.sqrt(dx * dx + dz * dz)
        height = m.lerp(flat.height, height, m.smoothstep(flat.radius, flat.radius + flat.edge, distance))
    end
    return height
end

-- The island that a point lies on or nearest to, by its place in the map.
function Shape.nearestIsland(x, z)
    local nearest, least = 1, math.huge
    for index, island in ipairs(config.islands) do
        local beyond = Shape.beyondShore(island, x, z)
        if beyond < least then
            nearest, least = index, beyond
        end
    end
    return nearest
end

return Shape
