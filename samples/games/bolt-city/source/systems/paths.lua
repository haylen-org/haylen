-- Where people and robots walk: one navigation mesh of the whole city, baked from its map as the game loads, and the crowd that moves on it.
local collections = require('haylen.collections')
local haylen = require('haylen')
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')

local Paths = haylen.class('Paths')

-- Half the side of the ground on which agents walk, in meters.
Paths.half = 296

-- The meters between two samples of the ground of the hills.
Paths.spacing = 2

-- The climb is what the ground may rise over two cells, so it lets the steep foot of the hills through.
Paths.settings = {cellSize = 0.4, cellHeight = 0.2, tileSize = 48, agentRadius = 0.45, agentHeight = 1.8, agentMaxClimb = 0.6, agentMaxSlope = math.rad(40)}

-- How much longer a walker goes to stay off the lanes of the cars.
Paths.roadCost = 14

function Paths:init(map, physics)
    self.map = map
    self.physics = physics
end

function Paths:bakeAsync(owner)
    local geometry = navigation3d.newSourceGeometry()
    local identity = m.quat()
    local half = Paths.half
    geometry:addBox(m.obb3d(m.vec3(0, -0.5, 0), identity, m.vec3(half, 0.5, half)), {area = 'road'})
    for _, walk in ipairs(self.map.walks) do
        local x0, z0, x1, z1, height = table.unpack(walk)
        geometry:addBox(m.obb3d(m.vec3((x0 + x1) / 2, height - 0.5, (z0 + z1) / 2), identity, m.vec3((x1 - x0) / 2, 0.5, (z1 - z0) / 2)), {area = 'walk'})
    end
    for _, crossing in ipairs(self.map.crosswalks) do
        geometry:addVolume(Paths.outline(table.unpack(crossing)), -0.2, 0.4, {area = 'crossing'})
    end
    self:addHills(geometry)
    for _, solid in ipairs(self.map.solids) do
        geometry:addBox(m.obb3d(m.vec3(solid.x, solid.height / 2, solid.z), identity, m.vec3(solid.halfX, solid.height / 2 + 0.5, solid.halfZ)), {area = 'walk'})
    end
    geometry:addVolume(Paths.outline(table.unpack(self.map.pond)), -1, 1, {area = 'none'})

    local settings = {owner = owner}
    for key, value in pairs(Paths.settings) do
        settings[key] = value
    end
    self.mesh = navigation3d.buildNavMeshAsync(geometry, settings):await()
    self.careful = self.mesh:newFilter({costs = {road = Paths.roadCost}})
    self.crowd = navigation3d.newCrowd(self.mesh, {maxAgents = 64, maxAgentRadius = 0.8})
end

function Paths.outline(x0, z0, x1, z1)
    return {{x0, 0, z0}, {x0, 0, z1}, {x1, 0, z1}, {x1, 0, z0}}
end

-- Adds the round hills of the park over their squares of the meadow.
function Paths:addHills(geometry)
    for _, hill in ipairs(self.map.hills) do
        local x, z, rise, radius = table.unpack(hill)
        local reach = math.sqrt(radius * radius - (radius - rise) ^ 2)
        local count = math.ceil(reach / Paths.spacing)
        local side = count * 2 + 1
        local heights = collections.newFloatBuffer(side * side)
        for row = 0, side - 1 do
            for column = 0, side - 1 do
                local dx, dz = (column - count) * Paths.spacing, (row - count) * Paths.spacing
                local left = radius * radius - dx * dx - dz * dz
                heights[row * side + column + 1] = left > 0 and math.max(0, rise - radius + math.sqrt(left)) or 0
            end
        end
        local origin = m.vec3(x - count * Paths.spacing, 0.15, z - count * Paths.spacing)
        geometry:addHeightfield(heights, side, side, {origin = origin, spacing = Paths.spacing, area = 'walk'})
    end
end

-- The point of the mesh near a place on the ground, or `nil` where nobody can walk.
function Paths:near(point, reach)
    local spot = self.mesh:findNearest(point, {searchExtents = {reach or 1.5, 1.2, reach or 1.5}})
    return spot and spot.position, spot and spot.area
end

-- Where a walker of the crowd stands.
function Paths:placeOf(agent)
    return self:onGround(self.crowd:position(agent))
end

-- Sets a point of the mesh on the ground under it, since the mesh runs a little over the slopes of the hills.
function Paths:onGround(point)
    local hit = self.physics:raycast(m.ray3d(point + m.up(), m.vec3(0, -1, 0), 2.5), {mask = 'world'})
    return hit and hit.point or point
end

-- A random place on a sidewalk between two distances from a point, or `nil` when a few tries find none.
function Paths:randomWalk(center, least, most)
    for _ = 1, 6 do
        local angle = math.random() * 2 * math.pi
        local reach = m.lerp(least, most, math.random())
        local spot, area = self:near(m.vec3(center.x + math.cos(angle) * reach, 0.15, center.z + math.sin(angle) * reach), 3)
        if spot and area == 'walk' then
            return spot
        end
    end
end

function Paths:step(dt)
    self.crowd:step(dt)
end

return Paths
