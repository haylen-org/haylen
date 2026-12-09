-- Terrain: rolling hills of noise drawn as chunks whose detail follows an orbiting camera, painted with grass, a dirt path and rock through the terrain surface shader, whose layers blend by their heights, whose cliffs take their textures along the axes of the world and whose tiles hide their repeats with stochastic tiling.
local collections = require('haylen.collections')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local terrain3d = require('haylen.terrain3d')
local ui = require('haylen.ui')

local Test = require('harness.test')
local outdoors = require('categories.graphics-3d.outdoors')

local Terrain = haylen.class('Terrain', Test)

local kTilings = {{id = '3', text = 'Stochastic'}, {id = '0', text = 'Repeated'}}
local kSlopes = {{id = 'axes', text = 'Along the axes'}, {id = 'flat', text = 'From above'}}
local kResolution = 129
local kSize = 64
local kTexels = 64

local kCode = [[
local ground = graphics3d.newMaterial({shader = graphics3d.getShader('terrain')})
ground:set('terrain_colors', colors)
ground:set('terrain_normals', normals)
local surface = terrain3d.newSurface({layers = {{tile = 3}, {tile = 2}, {tile = 6}},
    stochasticCell = 3})
surface:update(hills, ground)]]

function Terrain:enter()
    self.time = 0
    self.world = graphics3d.newRenderWorld()
    self.hills = terrain3d.newTerrain({resolution = kResolution, size = kSize, height = 16, position = m.vec3(-kSize / 2, 0, -kSize / 2), chunkCells = 16, layers = 3})
    self.hills:setHeights(Terrain.heights())
    self:paint()
    self.ground = graphics3d.newMaterial({shader = graphics3d.getShader('terrain')})
    self.ground:set('terrain_colors', Terrain.colors())
    self.ground:set('terrain_normals', Terrain.normals())
    self.surface = terrain3d.newSurface({layers = {{tile = 3, roughness = 0.9}, {tile = 2, roughness = 1}, {tile = 6, roughness = 0.7, normalStrength = 1}}, blendDepth = 0.15, stochasticCell = 3})
    self.chunks = {}
    self.world:addLight({type = 'hemisphere', color = {r = 0.6, g = 0.7, b = 0.9, a = 1}, groundColor = {r = 0.3, g = 0.26, b = 0.2, a = 1}, intensity = 0.8})
    self.world:addLight({type = 'directional', color = {r = 1, g = 0.92, b = 0.8, a = 1}, intensity = 3, direction = m.vec3(-0.7, -0.8, -0.3), castsShadows = true})
    self.eye = graphics3d.newCamera({position = m.vec3(0, 14, 30), farPlane = 200, clearColor = {r = 0.62, g = 0.76, b = 0.92, a = 1}})
    self:frame({
        hint = 'Grass covers the hills, stones show through the dirt of the path before it covers them, the cliffs keep sharp rock instead of stretched streaks, and repeated tiles show their grid while stochastic tiling hides it. The chunks near the camera gain detail as it orbits without cracks between them.',
        code = kCode,
        controls = {
            ui.formField{label = 'Tiling', ui.stepper{id = 'tiling', items = kTilings, selected = '3', onChange = function(event) self.surface:setOptions({stochasticCell = tonumber(event.value)}) end}},
            ui.formField{label = 'Cliffs', ui.stepper{id = 'cliffs', items = kSlopes, selected = 'axes', onChange = function(event) self:slopes(event.value) end}},
        },
        focus = 'tiling',
    })
end

-- The heights of rolling hills of fractal noise with a ridge of cliffs across the middle.
function Terrain.heights()
    local heights = collections.newFloatBuffer(kResolution * kResolution)
    local noise = m.noise2d(3)
    for row = 0, kResolution - 1 do
        for column = 0, kResolution - 1 do
            local x, z = column / (kResolution - 1), row / (kResolution - 1)
            local hills = (noise:fractal(x * 3, z * 3, 4, 2, 0.5) * 0.5 + 0.5) * 6
            local ridge = math.max(0, 1 - math.abs(z - 0.3) * 12) * 8
            heights[row * kResolution + column + 1] = hills + ridge
        end
    end
    return heights
end

-- Paints a winding path of dirt and rock on the steep sides of the ridge.
function Terrain:paint()
    for step = 0, 40 do
        local z = -kSize / 2 + step / 40 * kSize
        local x = math.sin(step / 40 * 2 * math.pi) * 8
        self.hills:applyBrush({kind = 'paint', center = m.vec3(x, 0, z), radius = 2, strength = 1, falloff = 0.4, layer = 2})
    end
    local spacing = self.hills.spacing
    for row = 0, kResolution - 1 do
        for column = 0, kResolution - 1 do
            local x = -kSize / 2 + column * spacing
            local z = -kSize / 2 + row * spacing
            if self.hills:normalAt(x, z).y < 0.75 then
                self.hills:applyBrush({kind = 'paint', center = m.vec3(x, 0, z), radius = spacing * 1.5, strength = 1, falloff = 0.5, layer = 3})
            end
        end
    end
end

-- The colors of grass, dirt with pebbles and layered rock, each with its height in alpha, so pebbles stand above the dirt.
function Terrain.colors()
    local noise = m.noise2d(5)
    return outdoors.array(kTexels, {
        function(x, y)
            local blade = noise:perlin(x / 3, y / 3) * 0.5 + 0.5
            return math.floor(50 + 40 * blade), math.floor(100 + 50 * blade), math.floor(35 + 20 * blade), math.floor(80 + 80 * blade)
        end,
        function(x, y)
            local nearest = noise:worley(x / 6, y / 6)
            local pebble = nearest < 0.35 and 1 or 0
            return math.floor(110 + 30 * pebble), math.floor(85 + 30 * pebble), math.floor(60 + 30 * pebble), math.floor(40 + 200 * pebble)
        end,
        function(x, y)
            local strata = noise:fractal(x / 16, y / 4, 3, 2, 0.5) * 0.5 + 0.5
            return math.floor(95 + 60 * strata), math.floor(90 + 55 * strata), math.floor(85 + 50 * strata), math.floor(120 + 120 * strata)
        end,
    }, 'srgb')
end

-- Flat normals for every layer, whose bumps come from the heights of the colors.
function Terrain.normals()
    local flat = function() return 128, 128, 255, 255 end
    return outdoors.array(kTexels, {flat, flat, flat}, 'linear')
end

-- Takes the textures of cliffs along the axes of the world, or from above everywhere, which stretches them on steep slopes.
function Terrain:slopes(mode)
    if mode == 'flat' then
        self.surface:setOptions({slopeStart = 1.56, slopeFinish = 1.5707})
    else
        self.surface:setOptions({slopeStart = 0.6, slopeFinish = 0.9})
    end
end

-- Keeps one instance for each chunk that the camera wants, and builds the mesh of a chunk again only when its samples changed.
function Terrain:selectChunks()
    local wanted = {}
    for _, chunk in ipairs(self.hills:selectChunks(self.eye.position)) do
        local key = string.format('%d:%d:%d:%d', chunk.level, chunk.column, chunk.row, chunk.stitches)
        local kept = self.chunks[key]
        if not kept or kept.revision ~= chunk.revision then
            if kept then
                self.world:remove(kept.instance)
            end
            local instance = self.world:add({mesh = self.hills:newChunkMesh(chunk), materials = {self.ground}, transform = m.compose(chunk.origin)})
            kept = {instance = instance, revision = chunk.revision}
        end
        wanted[key] = kept
    end
    for key, kept in pairs(self.chunks) do
        if not wanted[key] then
            self.world:remove(kept.instance)
        end
    end
    self.chunks = wanted
end

function Terrain:update(dt)
    Terrain.super.update(self, dt)
    self.time = self.time + dt
    local orbit = self.time * 0.08
    self.eye.position = m.vec3(math.sin(orbit) * 26, 14, math.cos(orbit) * 26)
    self.eye:lookAt(m.vec3(0, 4, 0))
    self.surface:update(self.hills, self.ground)
    self:selectChunks()
    local count = 0
    for _ in pairs(self.chunks) do
        count = count + 1
    end
    self:status(string.format('Chunks %d of %d levels', count, self.hills.levelCount))
end

function Terrain:render()
    outdoors.render(self, self.world, self.eye)
end

return Terrain
