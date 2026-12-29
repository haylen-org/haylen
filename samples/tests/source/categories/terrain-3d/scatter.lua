-- Scatter by density: a square of hills on the plinth whose density map the person paints with a tap, growing or clearing it, and the terrain scatters rocks where the map is dense, at most one in each cell of the spacing, only on slopes gentler than the steepest that the person allows, standing up or leaning with the ground, all drawn as one batch. The same seed places the same rocks every time, and a new seed places others. The code card shows the scatter with its values.
local collections = require('haylen.collections')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local TerrainChunks = require('categories.terrain-3d.chunks')
local diorama = require('categories.terrain-3d.diorama')

local Scatter = haylen.class('Scatter', Stage3D)

Scatter.yaw = math.rad(-35)
Scatter.pitch = math.rad(40)

Scatter.paints = {{id = '1', text = 'Grow'}, {id = '-1', text = 'Clear'}}

-- The rocks are flatter than they are wide, along the up axis of each copy.
Scatter.squash = 0.6

-- The patches of density that the test paints as it starts, each a point of x and z and a radius in meters.
Scatter.patches = {{-2.5, -1.5, 2}, {2, 2, 1.6}, {1.5, -2.5, 1.2}}

Scatter.code = [[
hills:applyBrush({kind = 'density', center = point, radius = 1.5, strength = 1, layer = 1})
local rocks = hills:scatter({map = 1, spacing = 0.4, seed = 1, minScale = 0.6,
    maxScale = 1.3, maxSlope = math.rad(35), alignToNormal = false})
world:setBatch(rock, matrices)]]

function Scatter:enter()
    self:look({bounds = diorama.bounds, yaw = Scatter.yaw, pitch = Scatter.pitch})
    self:ground()
    local world = self:renderWorld()
    local grass = diorama.material()
    self.hills = diorama.newTerrain({densityMaps = 1})
    self.chunks = TerrainChunks({world = world, source = self.hills, lodDistance = diorama.lodDistance, materials = function() return {grass} end})
    for _, patch in ipairs(Scatter.patches) do
        self.hills:applyBrush({kind = 'density', center = m.vec3(patch[1], 0, patch[2]), radius = patch[3], strength = 1, falloff = 0.4, layer = 1})
    end
    self.options = {map = 1, spacing = 0.4, seed = 1, minScale = 0.6, maxScale = 1.3, maxSlope = math.rad(35), alignToNormal = false}
    self.paint = 1
    self.radius = 1.5
    self.matrices = collections.newFloatBuffer(0)
    self.rock = world:add({mesh = graphics3d.newMesh(graphics3d.primitives.icosphere({radius = 0.16, subdivisions = 1})), materials = {self:material('stone')}})
    self.scattered = nil
    self:frame({
        hint = 'Rocks gather where the density is high and thin out where it fades. A wider spacing gives fewer cells, a gentler steepest slope keeps the rocks off the sides of the hills, and leaning turns each rock with the ground under it. The same seed puts every rock back in its place.',
        act = 'Paint the density under the brush',
        controls = {
            ui.formField{label = 'Paint', ui.stepper{id = 'paint', items = Scatter.paints, selected = '1', onChange = function(event) self.paint = tonumber(event.selected) end}},
            ui.formField{label = 'Radius in meters', ui.slider{id = 'radius', min = 0.5, max = 3, step = 0.1, value = self.radius, showValue = true, onChange = function(event) self.radius = event.value end}},
            ui.formField{label = 'Spacing in meters', ui.slider{id = 'spacing', min = 0.2, max = 1, step = 0.05, value = self.options.spacing, showValue = true, onChange = function(event) self:change('spacing', event.value) end}},
            ui.formField{label = 'Steepest slope in degrees', ui.slider{id = 'slope', min = 5, max = 90, step = 5, value = 35, showValue = true, decimals = 0, onChange = function(event) self:change('maxSlope', math.rad(event.value)) end}},
            ui.toggle{id = 'lean', text = 'Lean with the ground', checked = false, onChange = function(event) self:change('alignToNormal', event.checked) end},
            ui.button{id = 'seed', text = 'New seed', onClick = function() self:change('seed', self.options.seed + 1) end},
        },
    })
end

-- A tap or the action button grows or clears the density map where the ray meets the ground.
function Scatter:act(ray)
    local point = diorama.hit(self.hills, ray)
    if point then
        self.hills:applyBrush({kind = 'density', center = point, radius = self.radius, strength = self.paint, falloff = 0.4, layer = 1})
    end
end

-- Changes one option of the scatter, which places the rocks again in the next update.
function Scatter:change(key, value)
    self.options[key] = value
    self.scattered = nil
end

-- Places the rocks again when the terrain or the options changed: the scatter gives eight floats for each rock, its position, its rotation and its scale, which become the matrix of a copy of the batch, flattened along its up axis.
function Scatter:placeRocks()
    local revision = self.hills.revision
    if self.scattered == revision then
        return
    end
    self.scattered = revision
    local placed = self.hills:scatter(self.options)
    local count = #placed // 8
    if #self.matrices ~= count * 16 then
        self.matrices = collections.newFloatBuffer(count * 16)
    end
    for copy = 0, count - 1 do
        Scatter.writeMatrix(self.matrices, copy * 16, placed, copy * 8)
    end
    self:renderWorld():setBatch(self.rock, self.matrices)
    self:showScatter(count)
end

-- Writes into `matrices` from the float `to` on the matrix by columns of the eight floats of `placed` from the float `from`: the rotation as a quaternion, the scale, squashed along the up axis, and the position.
function Scatter.writeMatrix(matrices, to, placed, from)
    local px, py, pz = placed[from + 1], placed[from + 2], placed[from + 3]
    local x, y, z, w = placed[from + 4], placed[from + 5], placed[from + 6], placed[from + 7]
    local scale = placed[from + 8]
    local up = scale * Scatter.squash
    matrices[to + 1], matrices[to + 2], matrices[to + 3], matrices[to + 4] = (1 - 2 * (y * y + z * z)) * scale, 2 * (x * y + w * z) * scale, 2 * (x * z - w * y) * scale, 0
    matrices[to + 5], matrices[to + 6], matrices[to + 7], matrices[to + 8] = 2 * (x * y - w * z) * up, (1 - 2 * (x * x + z * z)) * up, 2 * (y * z + w * x) * up, 0
    matrices[to + 9], matrices[to + 10], matrices[to + 11], matrices[to + 12] = 2 * (x * z + w * y) * scale, 2 * (y * z - w * x) * scale, (1 - 2 * (x * x + y * y)) * scale, 0
    matrices[to + 13], matrices[to + 14], matrices[to + 15], matrices[to + 16] = px, py, pz, 1
end

-- The card shows the scatter with the options that placed the rocks.
function Scatter:showScatter(count)
    local options = self.options
    local lines = {
        string.format("hills:applyBrush({kind = 'density', center = point, radius = %.1f, strength = %d, layer = 1})", self.radius, self.paint),
        string.format('local rocks = hills:scatter({map = 1, spacing = %.2f, seed = %d, minScale = 0.6,', options.spacing, options.seed),
        string.format('    maxScale = 1.3, maxSlope = math.rad(%.0f), alignToNormal = %s})', math.deg(options.maxSlope), tostring(options.alignToNormal)),
        string.format('world:setBatch(rock, matrices) -- %d rocks', count),
    }
    self:setCode(table.concat(lines, '\n'))
end

function Scatter:update(dt)
    Scatter.super.update(self, dt)
    self.chunks:update(self:eye().position)
    self:placeRocks()
    self:status(string.format('Rocks %d, seed %d, chunks %d, meshes built %d', self.rock.batchSize, self.options.seed, self.chunks.count, self.chunks.built))
end

return Scatter
