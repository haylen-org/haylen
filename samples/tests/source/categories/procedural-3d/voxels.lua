-- Blocks: an island of blocks cut like a slice of cake, so its sides show the layers of grass, earth and stone, the veins of ore and the caves. Noise fills it, and the person digs blocks out or builds with them where a tap lands. The island is made of chunks with a mesh each, and a change builds again only the meshes of the chunks that it touches. Equal faces side by side join into one rectangle, which the person turns off to see how many triangles that spares.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local procedural3d = require('haylen.procedural3d')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Stage3D = require('harness.stage3d')

local Voxels = haylen.class('Voxels', Stage3D)

Voxels.yaw = math.rad(-30)
Voxels.pitch = math.rad(26)
Voxels.bounds = m.box3d({-4, 0, -4}, {4, 4.5, 4})

-- The meters of a block, and the blocks along each side of the island and up to the highest one that a person builds.
Voxels.size = 0.25
Voxels.side = 32
Voxels.top = 23

-- The highest block that a cave reaches, so none breaks through the hills and leaves blocks in the air.
Voxels.caves = 9

-- The blocks by their numbers in the volume, and the color of each in sRGB.
Voxels.blocks = {{id = 'grass', text = 'Grass'}, {id = 'earth', text = 'Earth'}, {id = 'stone', text = 'Stone'}, {id = 'ore', text = 'Ore'}}
Voxels.colors = {grass = '#FF7BC74D', earth = '#FFB07A45', stone = '#FFB4A99A', ore = '#FFFFC93C'}
Voxels.numbers = {grass = 1, earth = 2, stone = 3, ore = 4}
Voxels.tools = {{id = 'dig', text = 'Dig'}, {id = 'build', text = 'Build'}}

Voxels.code = [[
local island = procedural3d.newVoxelVolume({voxelSize = 0.25, origin = {-4, 0, -4}})
island:fillGround({width = 32, depth = 32, heights = heights, layers = {{block = 1}, {block = 2, thickness = 2}, {block = 3}}})
island:fillVeins({low = low, high = high, block = 0, level = 0.35, frequency = 0.4, seed = 1})
local hit = island:raycast(ray)
island:setBlock(hit.cell, 0)
for _, chunk in ipairs(island:takeChanges()) do
    local mesh = procedural3d.voxelMesh(island, chunk, {kinds = kinds})
end]]

function Voxels:enter()
    self.results = Results(self.entry.code)
    self.tool, self.block, self.seed = 'dig', 'stone', 1
    self.looks = {kinds = {}, occlusion = 0.5, merge = true}
    for number, block in ipairs(Voxels.blocks) do
        self.looks.kinds[number] = {color = m.color(Voxels.colors[block.id]):linear()}
    end

    self:look({bounds = Voxels.bounds, yaw = Voxels.yaw, pitch = Voxels.pitch})
    self:ground()
    self.surface = graphics3d.newMaterial({roughness = 0.85})
    self.pieces = {}
    self:grow()
    self:legend({{Voxels.colors.grass, 'Grass'}, {Voxels.colors.earth, 'Earth'}, {Voxels.colors.stone, 'Stone'}, {Voxels.colors.ore, 'Ore'}})
    self:frame({
        hint = 'Dig takes a block out and Build puts one on the face you tap. Only the chunks of 16 blocks that you touch build their meshes again.',
        act = 'Change a block',
        controls = {
            ui.formField{label = 'Tool', ui.stepper{id = 'tool', items = Voxels.tools, selected = self.tool, onChange = function(event) self.tool = event.selected end}},
            ui.formField{label = 'Block to build with', ui.stepper{id = 'block', items = Voxels.blocks, selected = self.block, wrap = true, onChange = function(event) self.block = event.selected end}},
            ui.formField{label = 'Shade in the corners', ui.slider{id = 'occlusion', min = 0, max = 1, step = 0.1, value = self.looks.occlusion, showValue = true, onChange = function(event) self:setLook('occlusion', event.value) end}},
            ui.toggle{id = 'merge', text = 'Join equal faces', checked = true, onChange = function(event) self:setLook('merge', event.checked) end},
            ui.button{id = 'grow', text = 'Another island', onClick = function() self.seed = self.seed + 1 self:grow() end},
        },
    })
    self:checkEdit()
end

-- Hills from noise with grass on the earth on the stone, then ore in the stone and caves under the grass, which leave the lowest blocks whole.
function Voxels:grow()
    local side = Voxels.side
    local island = procedural3d.newVoxelVolume({voxelSize = Voxels.size, origin = {-4, 0, -4}})
    local heights = m.noise2d(self.seed):sampleGrid({columns = side, rows = side, step = 1 / 14})
    for index = 1, #heights do
        heights[index] = 3 + heights[index] * 1.4
    end
    island:fillGround({width = side, depth = side, heights = heights, layers = {{block = 1}, {block = 2, thickness = 2}, {block = 3}}})

    local low, high = m.vec3(0, 1, 0), m.vec3(side - 1, Voxels.top, side - 1)
    island:fillVeins({low = low, high = high, block = Voxels.numbers.ore, replaces = Voxels.numbers.stone, level = 0.42, frequency = 0.9, seed = self.seed + 100})
    island:fillVeins({low = low, high = m.vec3(side - 1, Voxels.caves, side - 1), block = 0, level = 0.35, frequency = 0.4, seed = self.seed + 200})

    -- A chunk of the island before may have no place in the new one.
    for _, piece in pairs(self.pieces) do
        self:renderWorld():remove(piece)
    end
    self.pieces = {}
    self.island = island
    self:build(island:takeChanges())
end

-- Replaces the meshes of the chunks. A chunk without a face to show has none.
function Voxels:build(chunks)
    local world = self:renderWorld()
    for _, chunk in ipairs(chunks) do
        local key = string.format('%d:%d:%d', chunk.x, chunk.y, chunk.z)
        if self.pieces[key] then
            world:remove(self.pieces[key])
        end
        local mesh = procedural3d.voxelMesh(self.island, chunk, self.looks)
        self.pieces[key] = mesh and world:add({mesh = graphics3d.newMesh(mesh), materials = {self.surface}})
    end
    self.built = #chunks
end

function Voxels:setLook(key, value)
    self.looks[key] = value
    self:build(self.island:chunks())
end

-- The cell of a tap: the block itself for the shovel, or the free one in front of the face for a new block, inside the box of the island.
function Voxels:act(ray)
    local hit = self.island:raycast(ray)
    if not hit then
        return
    end
    local cell = self.tool == 'dig' and hit.cell or hit.cell + hit.normal
    local last = Voxels.side - 1
    if cell.x < 0 or cell.y < 0 or cell.z < 0 or cell.x > last or cell.y > Voxels.top or cell.z > last then
        self:log('The block (%d, %d, %d) lies outside the island.', cell.x, cell.y, cell.z)
        return
    end
    self.island:setBlock(cell, self.tool == 'dig' and 0 or Voxels.numbers[self.block])
    self:build(self.island:takeChanges())
end

-- A block in the middle of a chunk touches that chunk alone, and one at its side also the chunk beside it.
function Voxels:checkEdit()
    local island = self.island
    local counts = {}
    for index, cell in ipairs({m.vec3(8, 8, 8), m.vec3(15, 8, 8)}) do
        local before = island:blockAt(cell)
        island:setBlock(cell, before == 0 and Voxels.numbers.stone or 0)
        counts[index] = #island:takeChanges()
        island:setBlock(cell, before)
        island:takeChanges()
    end
    local right = counts[1] == 1 and counts[2] == 2
    self.results:set('chunks', right and 'pass' or 'fail', 'A change builds only the chunks it touches', string.format('A block inside a chunk changed %d mesh, and one at its side %d.', counts[1], counts[2]))
end

function Voxels:update(dt)
    Voxels.super.update(self, dt)
    local triangles, count = 0, 0
    for _, piece in pairs(self.pieces) do
        triangles = triangles + piece.mesh.indexCount // 3
        count = count + 1
    end
    self:status(string.format('%d chunks with %d triangles, %d built by the last change', count, triangles, self.built))
end

return Voxels
