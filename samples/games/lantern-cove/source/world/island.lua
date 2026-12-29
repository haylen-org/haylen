-- The ground of the islands: the terrain with its paint, its chunks, its collision and the grass that the player parts.
local assets = require('haylen.assets')
local collections = require('haylen.collections')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local jobs = require('haylen.jobs')
local m = require('haylen.math')
local terrain3d = require('haylen.terrain3d')

local Copies = require('world.copies')
local Shape = require('world.shape')
local Textures = require('world.textures')
local config = require('config')

local Island = haylen.class('Island')

-- The paint layers in the order of the textures of the ground.
Island.layers = {sand = 1, grass = 2, rock = 3, path = 4}

-- The side in meters of the squares that the grass draws in, so the far ones stay out of the view.
Island.meadow = 24

Island.wind = {direction = m.vec3(1, 0, 0.4), strength = 0.21, frequency = 0.35, gustLength = 16, flutter = 0.25}

function Island:init(world, physics)
    self.world = world
    self.physics = physics
    self.chunks = {}
    self.meadows = {}
    self.grass = graphics3d.newMaterial({shader = graphics3d.surfaceShader('foliage'), doubleSided = true})
    self.grass:set('foliage_color', {1, 1, 1, 1})
    self.grass:set('foliage_settings', {0.9, 0, 0, 0})
    self.grass:set('foliage_bend', {0.42, 1, 1, 1})
    local size = config.terrain.size
    self.terrain = terrain3d.newTerrain({
        resolution = config.terrain.resolution,
        size = size,
        height = config.terrain.height,
        position = m.vec3(-size / 2, config.terrain.bed, -size / 2),
        chunkCells = config.terrain.chunkCells,
        layers = 4,
        densityMaps = 1,
    })
end

-- Shapes and paints the ground over several frames, inside a job, and tells the share that is done from 0 to 1.
function Island:build(progress)
    local resolution = config.terrain.resolution
    local spacing = self.terrain.spacing
    local corner = self.terrain.position
    local heights = collections.newFloatBuffer(resolution * resolution)
    for row = 0, resolution - 1 do
        for column = 0, resolution - 1 do
            heights[row * resolution + column + 1] = Shape.height(corner.x + column * spacing, corner.z + row * spacing) - config.terrain.bed
        end
        progress(0.7 * row / resolution)
        jobs.checkpoint()
    end
    self.terrain:setHeights(heights)
    self:paint(function(share) progress(0.7 + 0.3 * share) end)
end

-- Paints rock on the steep ground, grass over the plains and the worn paths, and grows the grass where the paint holds it.
function Island:paint(progress)
    local step = 1.5
    local half = config.terrain.size / 2 - step
    local noise = m.noise2d(29)
    local rows = math.floor(2 * half / step)
    for row = 0, rows do
        for column = 0, rows do
            self:paintSpot(-half + column * step, -half + row * step, step, noise)
        end
        progress(row / rows)
        jobs.checkpoint()
    end

    for _, path in ipairs(config.paths) do
        for index = 2, #path do
            self:paintPath(path[index - 1], path[index])
        end
    end
    self:clearGrass(config.camp.x, config.camp.z, 6.5)
    for _, beacon in ipairs(config.beacons) do
        self:clearGrass(beacon.x, beacon.z, 2.6)
    end
end

function Island:paintSpot(x, z, step, noise)
    local height = self.terrain:heightAt(x, z)
    if height < 0.7 then
        return
    end
    local center = m.vec3(x, 0, z)
    if self.terrain:normalAt(x, z).y < 0.83 then
        self.terrain:applyBrush({kind = 'paint', center = center, radius = step * 1.2, strength = 1, falloff = 0.6, layer = Island.layers.rock})
        return
    end

    -- The grass begins above the beach along a line that wanders with the noise.
    local wander = noise:fractal(x / 11, z / 11, {octaves = 2})
    local cover = m.smoothstep(1.05, 1.45, height + wander * 0.35)
    if cover <= 0 then
        return
    end
    self.terrain:applyBrush({kind = 'paint', center = center, radius = step * 1.2, strength = cover, falloff = 0.6, layer = Island.layers.grass})
    local growth = cover * m.smoothstep(-0.1, 0.45, noise:fractal(x / 5 + 40, z / 5, {octaves = 2}))
    if growth > 0 then
        self.terrain:applyBrush({kind = 'density', center = center, radius = step, strength = growth, falloff = 0.5, layer = 1})
    end
end

function Island:paintPath(from, to)
    local length = math.sqrt((to[1] - from[1]) ^ 2 + (to[2] - from[2]) ^ 2)
    local steps = math.ceil(length / 0.8)
    for step = 0, steps do
        local x = m.lerp(from[1], to[1], step / steps)
        local z = m.lerp(from[2], to[2], step / steps)
        self.terrain:applyBrush({kind = 'paint', center = m.vec3(x, 0, z), radius = 1.25, strength = 0.9, falloff = 0.6, layer = Island.layers.path})
        self:clearGrass(x, z, 1.4)
    end
end

function Island:clearGrass(x, z, radius)
    self.terrain:applyBrush({kind = 'density', center = m.vec3(x, 0, z), radius = radius, strength = -1, falloff = 0.2, layer = 1})
end

-- Makes what draws and collides out of the finished ground.
function Island:finish()
    local layers = {{tile = 7, roughness = 0.95}, {tile = 6, roughness = 0.95}, {tile = 5, roughness = 0.85}, {tile = 4, roughness = 0.95}}
    self.surface = terrain3d.newSurface({layers = layers, blendDepth = 0.12})
    self.ground = graphics3d.newMaterial({shader = graphics3d.surfaceShader('terrain')})
    self.ground:set('terrain_colors', Textures.ground())
    self.body = self.physics:addBody({type = 'static', shape = self.terrain:newCollisionShape(), friction = 0.9, category = 'ground'})
end

-- The rich picture hides the tiles of the ground, which reads each layer three times for it, and plants more grass.
function Island:setDetail(rich)
    self.surface:setOptions({stochasticCell = rich and 4 or 0})
    self:plant(rich)
end

-- Plants the tufts of the density map again, more of them and farther away with the rich option.
function Island:plant(rich)
    for _, meadow in ipairs(self.meadows) do
        self.world:remove(meadow)
    end
    self.meadows = {}
    local tuft = assets.load('models/tuft.glb').meshes[1]
    local half = config.terrain.size / 2
    local side = Island.meadow
    for z = -half, half - side, side do
        for x = -half, half - side, side do
            local region = m.box3d({x, -10, z}, {x + side, 30, z + side})
            local placed = self.terrain:scatter({map = 1, spacing = rich and 1.15 or 1.9, seed = 5, minScale = 0.75, maxScale = 1.35, maxSlope = math.rad(38), region = region})
            if #placed > 0 then
                local meadow = self.world:add({mesh = tuft, materials = {self.grass}, castsShadows = false, maxDistance = rich and 70 or 42})
                self.world:setBatch(meadow, Copies.fromScatter(placed))
                self.meadows[#self.meadows + 1] = meadow
            end
        end
    end
end

-- The key of a chunk names its level, its place and the edges it stitches, so a chunk that stitches to another neighbor is another mesh.
function Island.key(chunk)
    return string.format('%d:%d:%d:%d', chunk.level, chunk.column, chunk.row, chunk.stitches)
end

-- Shows the chunks that the viewer wants. The ground never changes after its build, so a chunk that comes back shows the instance it had before. The ground casts no shadow, since the light already darkens the side of a hill that turns away from it.
function Island:showChunks(viewer)
    local wanted = {}
    for _, chunk in ipairs(self.terrain:selectChunks(viewer, {lodDistance = 1.2})) do
        local key = Island.key(chunk)
        wanted[key] = true
        if not self.chunks[key] then
            self.chunks[key] = self.world:add({mesh = self.terrain:newChunkMesh(chunk), materials = {self.ground}, transform = m.compose(chunk.origin), castsShadows = false})
        end
    end
    for key, instance in pairs(self.chunks) do
        instance.visible = wanted[key] == true
    end
end

-- Follows the viewer with the detail of the ground and blows the wind of the cove, which bends the grass away from the spheres of the benders.
function Island:update(viewer, benders)
    self.surface:update(self.terrain, self.ground)
    self:showChunks(viewer)
    local wind = {benders = benders}
    for key, value in pairs(Island.wind) do
        wind[key] = value
    end
    graphics3d.setSceneWind(wind)
end

function Island:heightAt(x, z)
    return self.terrain:heightAt(x, z)
end

return Island
