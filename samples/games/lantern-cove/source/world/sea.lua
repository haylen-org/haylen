-- The sea around the islands: the water that carries what floats and the surface that shows the same waves.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')

local config = require('config')

local Sea = haylen.class('Sea')

-- The cells around each ring of the surface and how far it reaches in meters.
Sea.segments = {rich = 56, plain = 36}
Sea.reach = 420

-- The least that two rings lie apart: in meters beside the eye, and for the far water as the angle of four pixels of a view 1080 pixels high, from an eye at its lowest over the water.
Sea.nearest = 0.45
Sea.fourPixels = 0.0034
Sea.eye = 2.5

-- The color of the shallow water, which the light of the day tints, and the foam at its shores and crests.
Sea.color = {0.05, 0.42, 0.5, 0.86}
Sea.foam = {0.93, 0.98, 1, 0.45}

function Sea:init(world, physics)
    self.world = world
    self.physics = physics
    self.material = graphics3d.newMaterial({shader = graphics3d.surfaceShader('water'), alphaMode = 'blend'})
    self.material:set('water_color', Sea.color)
    self.material:set('water_foam', Sea.foam)
    self.material:set('water_surface', {0.12, 0.16, 2.4, 0.35})
end

-- Fills the cove with water, whose hold the boat keeps dry.
function Sea:fill(boatBody, hold)
    local dry = {}
    for index, box in ipairs(hold) do
        dry[index] = {body = boatBody, position = box.position, size = box.size}
    end
    self.field = self.physics:addForceField({
        kind = 'buoyancy',
        position = {0, -10, 0},
        size = {400, 20, 400},
        linearDrag = 0.15,
        angularDrag = 0.05,
        waves = config.waves,
        exclusions = dry,
    })
    self.water = self.world:addWater({material = self.material, waves = self.field.waves})
end

-- Builds the surface again with the cells of the detail that the player picked.
function Sea:setDetail(rich)
    local segments = rich and Sea.segments.rich or Sea.segments.plain
    if self.surface then
        self.world:remove(self.surface)
    end
    self.material.softDistance = rich and 1.4 or 0
    self.material:set('water_grid', {Sea.nearest, 2 * math.pi / segments, 0, 0})
    self.surface = self.world:add({mesh = Sea.disc(Sea.reach, segments), materials = {self.material}, castsShadows = false})
end

-- A flat round grid that faces up. Its rings widen with their distance from the middle, so its cells look the same size from the eye, and faster far out, where the low eye sees the water edge on and would press many rings into one pixel.
function Sea.disc(reach, segments)
    local radii = {}
    local radius = 2 * Sea.nearest
    while radius < reach do
        radii[#radii + 1] = radius
        radius = radius + math.max(Sea.nearest, radius * 2 * math.pi / segments, radius * radius * Sea.fourPixels / Sea.eye)
    end
    radii[#radii + 1] = reach

    local up = m.up()
    local positions, normals = {m.vec3(0, 0, 0)}, {up}
    for _, ring in ipairs(radii) do
        for segment = 0, segments - 1 do
            local angle = 2 * math.pi * segment / segments
            positions[#positions + 1] = m.vec3(math.cos(angle) * ring, 0, -math.sin(angle) * ring)
            normals[#normals + 1] = up
        end
    end
    return graphics3d.newMesh({positions = positions, normals = normals, indices = Sea.discIndices(#radii, segments)})
end

function Sea.discIndices(rings, segments)
    local indices = {}
    local count = 0
    for segment = 0, segments - 1 do
        indices[count + 1], indices[count + 2], indices[count + 3] = 1, 2 + segment, 2 + (segment + 1) % segments
        count = count + 3
    end
    for ring = 0, rings - 2 do
        local inner = 2 + ring * segments
        local outer = inner + segments
        for segment = 0, segments - 1 do
            local after = (segment + 1) % segments
            indices[count + 1], indices[count + 2], indices[count + 3] = inner + segment, outer + segment, outer + after
            indices[count + 4], indices[count + 5], indices[count + 6] = inner + segment, outer + after, inner + after
            count = count + 6
        end
    end
    return indices
end

-- Moves the surface with the eye, since the waves run in the space of the world, and shows the waves of the water of this moment.
function Sea:update(eye)
    self.surface.transform = m.compose(m.vec3(eye.x, 0, eye.z))
    self.water.time = self.field.time
    self.water.exclusions = self.field:exclusionBoxes()
end

-- The height of the water over a point.
function Sea:heightAt(point)
    return self.field:surface(point).y
end

return Sea
