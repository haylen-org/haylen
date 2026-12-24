-- Erosion: a mountain of noise that rain wears while the person watches, one shower after another. Drops run down the slopes, cut gullies where they are fast and leave their load where they slow down, and slides take what stands too steep. The colors show where the ground lost and gained height. Two boards beside the mountain show the noise that it starts from, one read from the texture that `texturePattern` paints and one that a shader computes for every pixel with the noise library of the engine, so both show the same kind of noise with as many features across.
local assets = require('haylen.assets')
local collections = require('haylen.collections')
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local jobs = require('haylen.jobs')
local m = require('haylen.math')
local procedural3d = require('haylen.procedural3d')
local timer = require('haylen.timer')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Stage3D = require('harness.stage3d')

local Erosion = haylen.class('Erosion', Stage3D)

Erosion.yaw = math.rad(-18)
Erosion.pitch = math.rad(30)
Erosion.bounds = m.box3d({-4.4, 0, -3.2}, {4.1, 3.4, 3.2})

-- The heights along each side of the ground, the meters between two of them, the height of the mountain, where its middle stands and the slab of earth under it, whose top stays under the ground that the rain wears.
Erosion.side = 129
Erosion.spacing = 0.05
Erosion.height = 2.7
Erosion.middle = m.vec3(-1.2, 0.06, 0)
Erosion.slab = 0.045

-- The showers, the seconds between two of them and the noise of the ground and the boards: the octaves that a picture of 256 texels has room for with 4 features, and the gain of each.
Erosion.showers = 12
Erosion.pause = 0.25
Erosion.octaves = 6
Erosion.gain = 0.5

-- The boards: the length of their sides, where the middle of the lower one stands and how far the upper one stands over it.
Erosion.board = 1.4
Erosion.boardAt = m.vec3(3.2, 0.95, -0.4)
Erosion.boardStep = 1.6

-- The colors of the ground in linear light: grass on what lies flat, stone on what is steep, bare rock where the rain dug and sand where it left its load.
Erosion.grass = m.color('#FF7BC74D'):linear()
Erosion.stone = m.color('#FFB4A48F'):linear()
Erosion.rock = m.color('#FF8A5A44'):linear()
Erosion.sand = m.color('#FFFFE08A'):linear()
Erosion.channels = {'r', 'g', 'b'}

-- The meters of ground that show their full color once the rain moved them.
Erosion.shown = 0.12

function Erosion:enter()
    self.results = Results(self.entry.code)
    self.options = {features = 4, drops = 1, restAngle = 45}
    self.seed = 3
    self:look({bounds = Erosion.bounds, yaw = Erosion.yaw, pitch = Erosion.pitch})
    self:ground()
    self.surface = graphics3d.newMaterial({roughness = 0.9})
    self:buildBoards()
    self:buildSlab()
    self:buildGrid()
    self:begin()
    self:legend({{'#FF8A5A44', 'Worn by the rain'}, {'#FFFFE08A', 'Settled there'}})
    self:frame({
        hint = 'The mountain starts as the noise of the boards, and each shower of rain wears it a little more. Change the noise, the rain or the slope that stays, and it starts again.',
        controls = {
            ui.formField{label = 'Features across the noise', ui.slider{id = 'features', min = 2, max = 8, step = 1, value = self.options.features, showValue = true, onChange = function(event) self:change('features', math.floor(event.value + 0.5)) end}},
            ui.formField{label = 'Drops for each height', ui.slider{id = 'drops', min = 0, max = 3, step = 0.25, value = self.options.drops, showValue = true, onChange = function(event) self:change('drops', event.value) end}},
            ui.formField{label = 'Steepest slope that stays, in degrees', ui.slider{id = 'restAngle', min = 20, max = 70, step = 5, value = self.options.restAngle, showValue = true, onChange = function(event) self:change('restAngle', event.value) end}},
            ui.button{id = 'again', text = 'Let it rain again', onClick = function() self:begin() end},
            ui.button{id = 'another', text = 'Another mountain', onClick = function() self.seed = self.seed + 1 self:begin() end},
        },
    })
end

function Erosion:change(key, value)
    self.options[key] = value
    self:begin()
end

-- Two boards on one post, whose pictures fill them without the lights of the scene in the way.
function Erosion:buildBoards()
    local world = self:renderWorld()
    local primitives = graphics3d.primitives
    local side, frame = Erosion.board, 0.1
    local back = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(side + frame, side + frame, 0.08), radius = 0.03, segments = 3}))
    local picture = graphics3d.newMesh(primitives.quad({size = m.vec2(side, side)}))
    self.painted = graphics3d.newMaterial({roughness = 0.9})
    self.computed = graphics3d.newMaterial({roughness = 0.9, shader = assets.shader('shaders/noise-board.shader')})
    for index, material in ipairs({self.painted, self.computed}) do
        local at = Erosion.boardAt + m.vec3(0, (index - 1) * Erosion.boardStep, 0)
        world:add({mesh = back, materials = {self:material('scenery')}, transform = m.compose(at)})
        world:add({mesh = picture, materials = {material}, transform = m.compose(at + m.vec3(0, 0, 0.045))})
        local reach = side / 2
        self:label({text = index == 1 and 'Read from a texture' or 'Computed by a shader', at = at + m.vec3(reach, 0, 0.05), around = m.box3d(at - m.vec3(reach, reach, 0.05), at + m.vec3(reach, reach, 0.05))})
    end
    local post = graphics3d.newMesh(primitives.box({size = m.vec3(0.16, 0.3, 0.08)}))
    world:add({mesh = post, materials = {self:material('scenery')}, transform = m.compose({Erosion.boardAt.x, 0.15, Erosion.boardAt.z})})
end

-- The earth that the ground lies on, so its rim stands clear of the plinth.
function Erosion:buildSlab()
    local size = (Erosion.side - 1) * Erosion.spacing
    local earth = graphics3d.newMesh(graphics3d.primitives.box({size = m.vec3(size, Erosion.slab, size)}))
    self:renderWorld():add({mesh = earth, materials = {graphics3d.newMaterial({baseColor = m.color('#FF8A5A44'), roughness = 0.9})}, transform = m.compose({Erosion.middle.x, Erosion.slab / 2, Erosion.middle.z})})
end

-- Paints the noise in the size of a picture or of the ground on the worker threads. The same seed gives the same noise in every size.
function Erosion:noise(side)
    return procedural3d.texturePatternAsync({
        width = side, height = side, seed = self.seed, normalize = false, owner = self, cancel = self.calls,
        layers = {{kind = 'fractal', frequency = self.options.features, octaves = Erosion.octaves, gain = Erosion.gain}},
    })
end

-- Starts over with another mountain, and gives up the rain of the last one with every call that it still waits for.
function Erosion:begin()
    if self.work then
        self.work:cancel()
        self.calls:cancel()
    end
    if self.job then
        self.job:cancel()
    end
    self.shower, self.worn, self.settled, self.deepest = 0, 0, 0, 0
    self:setCode(self:source())
    self.results:set('rain', 'waiting', 'The rain cuts gullies and makes no ground', 'It rains.')
    self.calls = haylen.newCancellation()
    self.work = haylen.spawn(function()
        self:build()
        self:rain()
    end, {owner = self})
end

-- Runs work over the thousands of heights as a job, a share of it in each frame, and waits for its end.
function Erosion:spread(work)
    self.job = jobs.spawn(work, {owner = self})
    local _, message = self.job.promise:await()
    if message then
        error(message, 0)
    end
end

-- Paints the boards and builds the mountain before the rain.
function Erosion:build()
    local painting, ground = self:noise(256), self:noise(Erosion.side)
    local picture = assert(painting:await()):image({stops = {{0.2, '#FF000000'}, {0.8, '#FFFFFFFF'}}})
    self.painted.baseColorTexture = graphics.newTexture(picture, {filter = 'linear', mipmaps = true})
    self.computed:set('board_noise', {self.options.features, Erosion.octaves, Erosion.gain, self.seed})

    self.heights = assert(ground:await()):values()
    self.moved = {}
    self:spread(function()
        self:raise()
        self:show()
    end)
end

-- Lifts the noise into a mountain that comes down to the plinth on every side.
function Erosion:raise()
    local heights, side = self.heights, Erosion.side
    local half = (side - 1) / 2
    for row = 0, side - 1 do
        for column = 0, side - 1 do
            local x, z = (column - half) / half, (row - half) / half
            local inside = math.max(1 - x * x - z * z, 0)
            local index = row * side + column + 1
            local number = m.clamp((heights[index] - 0.2) / 0.6, 0, 1)
            heights[index] = inside * inside * (0.35 + 0.65 * number) * Erosion.height
            self.moved[index] = 0
        end
        jobs.checkpoint()
    end
end

-- One shower after another on the worker threads, each on the ground that the one before it left.
function Erosion:rain()
    local side, options = Erosion.side, self.options
    local drops = math.floor(options.drops * side * side / Erosion.showers)
    for shower = 1, Erosion.showers do
        timer.waitAsync(Erosion.pause, {owner = self}):await()
        local ground = assert(procedural3d.erodeAsync({
            heights = self.heights, width = side, depth = side, spacing = Erosion.spacing, owner = self, cancel = self.calls,
            rain = drops > 0 and {drops = drops, seed = self.seed * 100 + shower} or nil,
            slides = {passes = 2, restAngle = math.rad(options.restAngle)},
        }):await())
        self:spread(function()
            self:take(ground)
            self:show()
        end)
        self.shower = shower
    end
    self:check()
end

-- Adds up what a shower moved, in cubic meters, and where.
function Erosion:take(ground)
    local area = Erosion.spacing * Erosion.spacing
    local worn, settled = ground.worn, ground.settled
    for index = 1, #worn do
        local change = settled[index] - worn[index]
        self.worn = self.worn + worn[index] * area
        self.settled = self.settled + settled[index] * area
        self.moved[index] = self.moved[index] + change
        self.deepest = math.max(self.deepest, -self.moved[index])
        if index % Erosion.side == 0 then
            jobs.checkpoint()
        end
    end
    self.heights = ground.heights
end

function Erosion:check()
    local claim = 'The rain cuts gullies and makes no ground'
    if self.options.drops == 0 then
        self.results:set('rain', 'info', claim, 'No rain fell, so only the slides moved the ground.')
        return
    end
    local right = self.deepest > 0 and self.settled <= self.worn * 1.001
    self.results:set('rain', right and 'pass' or 'fail', claim, string.format('The deepest gully is %.2f m deep. Rain and slides took %.2f cubic meters and left %.2f of them.', self.deepest, self.worn, self.settled))
end

-- A flat grid of the ground, whose vertices take the heights, and the place of the height of each vertex.
function Erosion:buildGrid()
    local side, spacing = Erosion.side, Erosion.spacing
    local size, half = (side - 1) * spacing, (side - 1) / 2
    self.grid = graphics3d.primitives.plane({size = m.vec2(size, size), widthSegments = side - 1, depthSegments = side - 1, tangents = false})
    self.positions = self.grid:values('position')
    self.colors = collections.newFloatBuffer(side * side * 4, 1)
    self.places = {}
    for vertex = 1, side * side do
        local column = math.floor(self.positions[vertex * 3 - 2] / spacing + half + 0.5)
        local row = math.floor(self.positions[vertex * 3] / spacing + half + 0.5)
        self.places[vertex] = row * side + column + 1
    end
end

-- Builds the mesh of the ground from its heights and paints it by its slope and by what the rain moved.
function Erosion:show()
    local grid, places, positions = self.grid, self.places, self.positions
    for vertex = 1, #places do
        positions[vertex * 3 - 1] = self.heights[places[vertex]]
        if vertex % Erosion.side == 0 then
            jobs.checkpoint()
        end
    end
    grid:setAttribute('position', positions)
    grid:generateNormals()
    grid:recomputeBounds()

    local normals = grid:values('normal')
    for vertex = 1, #places do
        self:paint(vertex, normals[vertex * 3 - 1], self.moved[places[vertex]])
        if vertex % Erosion.side == 0 then
            jobs.checkpoint()
        end
    end
    grid:setAttribute('color', self.colors)

    local world = self:renderWorld()
    if self.land then
        world:remove(self.land)
    end
    self.land = world:add({mesh = graphics3d.newMesh(grid), materials = {self.surface}, transform = m.compose(Erosion.middle)})
end

-- Mixes the color of a vertex as plain numbers, since a color object for each of them would keep the frame waiting. The upward part of its normal picks between stone and grass, and the meters that the rain moved there add rock or sand.
function Erosion:paint(vertex, up, moved)
    local grass = m.clamp((up - 0.62) / 0.2, 0, 1)
    local cover = m.clamp(math.abs(moved) / Erosion.shown, 0, 1)
    local over = moved < 0 and Erosion.rock or Erosion.sand
    for channel, name in ipairs(Erosion.channels) do
        local base = Erosion.stone[name] + (Erosion.grass[name] - Erosion.stone[name]) * grass
        self.colors[vertex * 4 - 4 + channel] = base + (over[name] - base) * cover
    end
end

function Erosion:hasPendingSteps()
    return self.shower < Erosion.showers
end

function Erosion:update(dt)
    Erosion.super.update(self, dt)
    self:status(string.format('Shower %d of %d, %.2f cubic meters taken and %.2f left, deepest gully %.2f m', self.shower, Erosion.showers, self.worn, self.settled, self.deepest))
end

function Erosion:source()
    local options = self.options
    local drops = math.floor(options.drops * Erosion.side * Erosion.side / Erosion.showers)
    return table.concat({
        string.format('local noise = procedural3d.texturePatternAsync({width = 256, height = 256, layers = {{frequency = %d}}, seed = %d}):await()', options.features, self.seed),
        'local ground = procedural3d.erodeAsync({',
        '    heights = heights, width = 129, depth = 129, spacing = 0.05,',
        string.format('    %sslides = {passes = 2, restAngle = math.rad(%d)},', drops > 0 and string.format('rain = {drops = %d, seed = %d}, ', drops, self.seed * 100 + self.shower + 1) or '', options.restAngle),
        '}):await()',
    }, '\n')
end

return Erosion
