-- Terrain: rolling hills of noise under a steep cliff, drawn as chunks whose detail follows a camera that swings in front of the cliff, painted with grass, a dirt path and layered rock through the terrain surface shader, whose layers blend by their heights, whose cliffs take their textures along the axes of the world and whose tiles hide their repeats with stochastic tiling. The grass holds one pale and one dark patch in each tile, so repeated tiles show their grid, and the rock holds level layers and short cracks, which textures from above stretch into long streaks down the cliff. The code card follows the controls.
local collections = require('haylen.collections')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local scene = require('haylen.scene')
local terrain3d = require('haylen.terrain3d')
local ui = require('haylen.ui')

local Test = require('harness.test')
local TerrainChunks = require('categories.terrain-3d.chunks')
local outdoors = require('categories.graphics-3d.outdoors')

local Terrain = haylen.class('Terrain', Test)

local kTilings = {{id = '3', text = 'Stochastic'}, {id = '0', text = 'Repeated'}}
local kSlopes = {{id = 'axes', text = 'Along the axes'}, {id = 'flat', text = 'From above'}}
local kResolution = 129
local kSize = 64
local kTexels = 64

-- The slopes in radians where the textures along the axes take over from those from above, and for the textures from above slopes that no cliff reaches.
local kSlopeRanges = {axes = {0.6, 0.9}, flat = {1.56, 1.5707}}

-- The camera swings around a point before the cliff, at a distance and a height in meters, by an angle in radians to each side.
local kLookAt = m.vec3(0, 4.5, -11)
local kDistance = 17
local kEyeHeight = 9
local kSwing = 0.6

function Terrain:enter()
    self.time = 0
    self.cell = 3
    self.slopes = 'axes'
    self.world = graphics3d.renderWorld(scene.world(self))
    self.hills = terrain3d.newTerrain({resolution = kResolution, size = kSize, height = 16, position = m.vec3(-kSize / 2, 0, -kSize / 2), chunkCells = 16, layers = 3})
    self.hills:setHeights(Terrain.heights())
    self:paint()
    self.ground = graphics3d.newMaterial({shader = graphics3d.surfaceShader('terrain')})
    self.ground:set('terrain_colors', Terrain.colors())
    self.ground:set('terrain_normals', Terrain.normals())
    self.surface = terrain3d.newSurface({layers = {{tile = 3, roughness = 0.9}, {tile = 2, roughness = 1}, {tile = 6, roughness = 0.7}}, blendDepth = 0.15})
    self:applyOptions()
    self.chunks = TerrainChunks({world = self.world, source = self.hills, materials = function() return {self.ground} end})
    self.world:addLight({type = 'hemisphere', color = {r = 0.6, g = 0.7, b = 0.9, a = 1}, groundColor = {r = 0.3, g = 0.26, b = 0.2, a = 1}, intensity = 0.8})
    self.world:addLight({type = 'directional', color = {r = 1, g = 0.92, b = 0.8, a = 1}, intensity = 3, direction = m.vec3(-0.7, -0.8, -0.3), castsShadows = true})
    self.eye = graphics3d.newCamera({farPlane = 200, clearColor = {r = 0.62, g = 0.76, b = 0.92, a = 1}})
    self:frame({
        hint = 'Grass covers the hills, stones show through the dirt of the path before it covers them, and the cliff keeps its level layers of rock along the axes of the world, while textures from above stretch into long streaks down its face. Repeated tiles show the grid of the pale and dark patches of the grass, and stochastic tiling scatters them. The chunks near the camera gain detail as it swings without cracks between them.',
        code = self:source(),
        controls = {
            ui.formField{label = 'Tiling', ui.stepper{id = 'tiling', items = kTilings, selected = '3', onChange = function(event) self:choose('cell', tonumber(event.selected)) end}},
            ui.formField{label = 'Cliffs', ui.stepper{id = 'cliffs', items = kSlopes, selected = 'axes', onChange = function(event) self:choose('slopes', event.selected) end}},
        },
        focus = 'tiling',
    })
end

-- The heights of rolling hills of fractal noise under a cliff across the middle, whose foot winds, whose face rises 8 meters over a meter and a half and whose back falls gently.
function Terrain.heights()
    local heights = collections.newFloatBuffer(kResolution * kResolution)
    local noise = m.noise2d(3)
    local spacing = kSize / (kResolution - 1)
    for row = 0, kResolution - 1 do
        for column = 0, kResolution - 1 do
            local x, z = column * spacing, row * spacing
            local hills = (noise:fractal(x * 3 / kSize, z * 3 / kSize, {octaves = 4}) * 0.5 + 0.5) * 5
            local foot = 0.3 * kSize + noise:perlin(x / 11, 7.5) * 5
            local face = m.clamp((foot - z) / 1.5, 0, 1)
            local back = m.clamp((z - foot + 14) / 10, 0, 1)
            heights[row * kResolution + column + 1] = hills + math.min(face, back) * 8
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

-- A noise of the texels that starts again after the size of a tile without a seam: the noise and the one a tile further, blended across the tile on both axes.
function Terrain.tiled(sample, x, y)
    local across, down = x / kTexels, y / kTexels
    local near = sample(x + kTexels, y + kTexels) * (1 - across) + sample(x, y + kTexels) * across
    local far = sample(x + kTexels, y) * (1 - across) + sample(x, y) * across
    return near * (1 - down) + far * down
end

-- The share of a round patch of a radius in texels at a texel, soft over its outer third.
function Terrain.patch(x, y, middleX, middleY, radius)
    local distance = math.sqrt((x - middleX) ^ 2 + (y - middleY) ^ 2)
    return m.clamp((radius - distance) / (radius / 3), 0, 1)
end

-- The colors of grass with a pale and a dark patch, dirt with pebbles and layered rock with cracks, each with its height in alpha, so pebbles stand above the dirt.
function Terrain.colors()
    local noise = m.noise2d(5)
    local blades = function(x, y) return noise:perlin(x / 3, y / 3) end
    local bends = function(x, y) return noise:fractal(x / 20, y / 20, {octaves = 2}) end
    local cracks = function(x, y) return noise:perlin(x / 2.5, y / 14) end
    return outdoors.array(kTexels, {
        function(x, y)
            local blade = Terrain.tiled(blades, x, y) * 0.5 + 0.5
            local pale = Terrain.patch(x, y, 20, 22, 11)
            local dark = Terrain.patch(x, y, 46, 45, 9)
            local red = 50 + 40 * blade + 80 * pale - 25 * dark
            local green = 100 + 50 * blade + 30 * pale - 45 * dark
            local blue = 35 + 20 * blade + 25 * pale - 10 * dark
            return math.floor(red), math.floor(green), math.floor(blue), math.floor(80 + 80 * blade)
        end,
        function(x, y)
            local nearest = noise:cellular(x / 6, y / 6)
            local pebble = nearest < 0.35 and 1 or 0
            return math.floor(110 + 30 * pebble), math.floor(85 + 30 * pebble), math.floor(60 + 30 * pebble), math.floor(40 + 200 * pebble)
        end,
        function(x, y)
            local level = (y + Terrain.tiled(bends, x, y) * 12) / kTexels * 6
            local layer = 0.5 + 0.5 * math.sin(level * 2 * math.pi)
            local crack = m.clamp((Terrain.tiled(cracks, x, y) - 0.12) * 5, 0, 1)
            local shade = (0.55 + 0.45 * layer) * (1 - 0.35 * crack)
            return math.floor(188 * shade), math.floor(168 * shade), math.floor(146 * shade), math.floor(120 + 120 * shade)
        end,
    }, 'srgb')
end

-- Flat normals for every layer, whose bumps come from the heights of the colors.
function Terrain.normals()
    local flat = function() return 128, 128, 255, 255 end
    return outdoors.array(kTexels, {flat, flat, flat}, 'linear')
end

-- Takes a choice of the controls, which the surface and the code card follow.
function Terrain:choose(name, value)
    self[name] = value
    self:applyOptions()
    self:setCode(self:source())
end

-- Hides the repeats of the tiles or shows them, and takes the textures of cliffs along the axes of the world, or from above everywhere, which stretches them on steep slopes.
function Terrain:applyOptions()
    local range = kSlopeRanges[self.slopes]
    self.surface:setOptions({stochasticCell = self.cell, slopeStart = range[1], slopeFinish = range[2]})
end

-- The calls that paint the terrain as the controls set them.
function Terrain:source()
    local range = kSlopeRanges[self.slopes]
    return table.concat({
        "local ground = graphics3d.newMaterial({shader = graphics3d.surfaceShader('terrain')})",
        "ground:set('terrain_colors', colors)",
        "ground:set('terrain_normals', normals)",
        'local surface = terrain3d.newSurface({layers = {{tile = 3}, {tile = 2}, {tile = 6}},',
        string.format('    stochasticCell = %g, slopeStart = %g, slopeFinish = %g})', self.cell, range[1], range[2]),
        'surface:update(hills, ground)',
    }, '\n')
end

function Terrain:update(dt)
    Terrain.super.update(self, dt)
    self.time = self.time + dt
    local angle = math.sin(self.time * 0.15) * kSwing
    self.eye.position = m.vec3(kLookAt.x + math.sin(angle) * kDistance, kEyeHeight, kLookAt.z + math.cos(angle) * kDistance)
    self.eye:lookAt(kLookAt)
    self.surface:update(self.hills, self.ground)
    self.chunks:update(self.eye.position)
    self:status(string.format('Chunks %d of %d levels', self.chunks.count, self.hills.levelCount))
end

function Terrain:render()
    outdoors.render(self, self.world, self.eye)
end

return Terrain
