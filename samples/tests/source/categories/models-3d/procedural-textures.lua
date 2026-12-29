-- Procedural textures: three boards of one glTF file that holds no picture but one gray pixel. The graphs of KHR_texture_procedurals say how to paint marble, terrazzo and glazed tiles, and the engine paints them as the model loads, with as many texels as the option `proceduralSize` asks for. The person picks the number, the model loads again in the background, and the boards turn from coarse squares into sharp pictures.
local assets = require('haylen.assets')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Stage3D = require('harness.stage3d')

local ProceduralTextures = haylen.class('ProceduralTextures', Stage3D)

ProceduralTextures.file = 'models-3d/boards.glb'
ProceduralTextures.boards = {'Marble', 'Terrazzo', 'Tiles'}

-- How far apart the middles of the boards stand, and half of the size of each one from its foot to its top.
ProceduralTextures.spacing = 1.45
ProceduralTextures.half = m.vec3(0.62, 0.68, 0.22)

ProceduralTextures.sizes = {{id = '32', text = '32'}, {id = '128', text = '128'}, {id = '512', text = '512'}, {id = '1024', text = '1024'}, {id = '2048', text = '2048'}}
ProceduralTextures.size = 512
ProceduralTextures.yaw = math.rad(18)
ProceduralTextures.pitch = math.rad(14)

ProceduralTextures.claim = 'Every graph of the file paints a texture of the size that the load asks for'

ProceduralTextures.code = [[
local model = assets.loadAsync('models-3d/boards.glb', 'model3d', {proceduralSize = 512, owner = self}):await()
model:instantiate(tree)]]

function ProceduralTextures:enter()
    self.results = Results(self.entry.code)
    self.results:set('painted', 'waiting', ProceduralTextures.claim, 'The model loads.')
    self.labels = {}
    for index, name in ipairs(ProceduralTextures.boards) do
        local half = ProceduralTextures.half
        local middle = m.vec3(ProceduralTextures.spacing * (index - 2), half.y, 0)
        self.labels[index] = self:label({text = name, at = middle + m.vec3(0, half.y, 0), around = m.box3d(middle - half, middle + half), side = 'above'})
    end

    self:look({bounds = m.box3d({-2.07, 0, -0.22}, {2.07, 1.6, 0.22})})
    self:ground()
    self:frame({
        hint = 'The file holds no pictures, only the steps that paint them. Pick how many texels each board gets, and the model loads again with sharper or coarser pictures from the same small file.',
        controls = {
            ui.formField{label = 'Texels along each side', ui.stepper{id = 'size', items = ProceduralTextures.sizes, selected = tostring(self.size), onChange = function(event) self:paint(tonumber(event.selected)) end}},
        },
    })
    self:paint(self.size)
end

-- The boards that show stay until the new ones arrive, and a load that a newer choice overtook leaves nothing behind.
function ProceduralTextures:paint(size)
    self.size = size
    self:setCode((ProceduralTextures.code:gsub('proceduralSize = %d+', 'proceduralSize = ' .. size)))
    haylen.spawn(function()
        local model, message = assets.loadAsync(ProceduralTextures.file, 'model3d', {proceduralSize = size, owner = self}):await()
        if not model then
            self.results:set('painted', 'fail', ProceduralTextures.claim, tostring(message))
        elseif self.size == size then
            self:show(model)
        end
    end, {owner = self})
end

function ProceduralTextures:show(model)
    if self.root then
        self.root:destroy()
    end
    self.root = model:instantiate(nodes3d.tree(self:nodesWorld()))
    self.painted = {}
    local right = true
    for index, name in ipairs(ProceduralTextures.boards) do
        local texture = model.materials[index].baseColorTexture
        self.painted[index] = texture.width
        right = right and texture.width == self.size and texture.height == self.size
        Stage3D.setLabel(self.labels[index], string.format('%s\n%d by %d texels', name, texture.width, texture.height))
    end
    self.results:set('painted', right and 'pass' or 'fail', ProceduralTextures.claim, string.format('The load asked for %d texels, and the boards took %s.', self.size, table.concat(self.painted, ', ')))
end

function ProceduralTextures:hasPendingSteps()
    return self.painted == nil
end

return ProceduralTextures
