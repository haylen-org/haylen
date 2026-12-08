-- Model files: one cottage in the two forms of glTF side by side, a single GLB file on the left and a `.gltf` file with its binary buffer and its picture of roof tiles beside it on the right. The person reads both again, on the frame thread or in the background, and drags each cottage across its pane, and the status tells where the buffers and the pictures of each file come from and how long each read took. The checks show that both forms hold the same nodes, meshes and materials.
local datetime = require('datetime')
local gltf = require('haylen.gltf')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Model = require('categories.models-3d.model')
local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')

local ModelFiles = haylen.class('ModelFiles', Stage3D)

ModelFiles.panes = 2
ModelFiles.files = {'models-3d/cottage.glb', 'models-3d/cottage/cottage.gltf'}
ModelFiles.captions = {'One GLB file', 'A .gltf file with its files beside it'}

ModelFiles.code = [[
local document = gltf.read('models-3d/cottage.glb')
local primitive = document.meshes[1].primitives[1]
local mesh = graphics3d.newMesh({
    positions = document:readAccessor(primitive.attributes.POSITION),
    normals = document:readAccessor(primitive.attributes.NORMAL)})
world:add({mesh = mesh, materials = {graphics3d.newMaterial()}})]]

function ModelFiles:enter()
    self.models = {}
    self.places = {m.vec3(0, 0, 0), m.vec3(0, 0, 0)}
    self.reads = {}
    self.background = false
    self.results = Results(self.entry.code)
    self:readAll()
    self.orbit:frame(m.box({-1.6, 0, -1.6}, {1.6, 2, 1.6}))

    local box = m.box({-1.2, 0, -1.2}, {1.2, 0, 1.2})
    for pane = 1, 2 do
        self:addHandle({id = 'cottage' .. pane, text = 'Cottage', pane = pane, box = box, color = pane == 1 and Test.warm or Test.accent, get = function() return self.places[pane] end, set = function(point) self:move(pane, point) end})
    end
    self:frame({
        hint = 'Both cottages come from the same model. The GLB file keeps the buffer and the picture of the roof inside itself, and the .gltf file names a buffer and a picture that sit next to it in the package.',
        controls = {
            ui.toggle{id = 'background', text = 'Read in the background', checked = false, onChange = function(event) self:readIn(event.checked) end},
            ui.button{id = 'read', text = 'Read both files again', onClick = function() self:readAll() end},
        },
    })
    self:showCode()
end

-- Reads the files on the frame thread or in the background from the next read on.
function ModelFiles:readIn(background)
    self.background = background
    self:showCode()
end

-- Reads both files again, on the frame thread with `gltf.read` or in the background with `gltf.readAsync`, and shows each model once its file is read.
function ModelFiles:readAll()
    for pane, path in ipairs(ModelFiles.files) do
        local started = datetime.now():millis()
        if self.background then
            self:spawn(function()
                local document, failure = gltf.readAsync(path):await()
                self:show(pane, document, failure, datetime.now():millis() - started, 'readAsync')
            end)
        else
            local done, document = pcall(gltf.read, path)
            self:show(pane, done and document or nil, not done and document or nil, datetime.now():millis() - started, 'read')
        end
    end
end

-- Puts the model of a document in its pane in place of the one before it.
function ModelFiles:show(pane, document, failure, took, how)
    if self.models[pane] then
        self.models[pane]:remove()
        self.models[pane] = nil
    end
    if not document then
        self.results:set('read' .. pane, 'fail', 'The file ' .. ModelFiles.files[pane] .. ' reads', tostring(failure))
        return
    end
    self.models[pane] = Model(document, {world = self:renderWorld(pane), position = self.places[pane]})
    self.reads[pane] = {document = document, took = took, how = how}
    self:compare()
end

-- Both forms of the file hold the same model, and only where the buffer and the picture come from differs.
function ModelFiles:compare()
    local first, second = self.reads[1], self.reads[2]
    if not first or not second then
        return
    end
    local a, b = first.document, second.document
    local same = #a.nodes == #b.nodes and #a.meshes == #b.meshes and #a.materials == #b.materials
    self.results:set('same', same and 'pass' or 'fail', 'Both forms hold the same model', string.format('The GLB file holds %d nodes, %d meshes and %d materials, and the .gltf file %d, %d and %d.', #a.nodes, #a.meshes, #a.materials, #b.nodes, #b.meshes, #b.materials))
    local places = a.buffers[1].storage == 'glb' and b.buffers[1].storage == 'file' and b.images[1].storage == 'file'
    self.results:set('storage', places and 'pass' or 'fail', 'Each form keeps its buffer where it says', string.format('The buffer of the GLB file is "%s", and the buffer and the picture of the .gltf file are "%s" and "%s".', a.buffers[1].storage, b.buffers[1].storage, b.images[1].storage))
end

function ModelFiles:move(pane, point)
    self.places[pane] = point
    if self.models[pane] then
        self.models[pane].root.position = point
    end
end

-- The card follows how the files are read.
function ModelFiles:showCode()
    local read = self.background and "local document = gltf.readAsync('models-3d/cottage/cottage.gltf'):await()" or "local document = gltf.read('models-3d/cottage/cottage.gltf')"
    local source = table.concat({
        read,
        "print(document.buffers[1].uri, document.images[1].uri) -- cottage.bin roof-tiles.png",
        'local primitive = document.meshes[1].primitives[1]',
        'local mesh = graphics3d.newMesh({',
        '    positions = document:readAccessor(primitive.attributes.POSITION),',
        '    normals = document:readAccessor(primitive.attributes.NORMAL)})',
        'world:add({mesh = mesh, materials = {graphics3d.newMaterial()}})',
    }, '\n')
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function ModelFiles:update(dt)
    ModelFiles.super.update(self, dt)
    local parts = {}
    for pane, read in pairs(self.reads) do
        local document = read.document
        local image = document.images[1]
        parts[pane] = string.format('%s: buffer "%s", picture "%s", %d triangles, "%s" in %d ms', pane == 1 and 'GLB' or '.gltf', document.buffers[1].storage, image and image.storage or 'none', self.models[pane] and self.models[pane]:triangles() or 0, read.how, read.took)
    end
    self:status(table.concat(parts, '   '))
end

function ModelFiles:render()
    for _, model in pairs(self.models) do
        model:sync()
    end
    ModelFiles.super.render(self)
end

-- Each pane names the form of its file over its view.
function ModelFiles:draw(area)
    for pane, text in ipairs(ModelFiles.captions) do
        local rect = self.orbit.panes[pane].rect
        if rect then
            Test.caption(text, rect.x + 12, rect.y + self.caption / 2, {size = 18, color = Test.ink, anchor = {0, 0.5}, wrap = false, maxWidth = rect.width - 24, minScale = 0.5})
        end
    end
end

return ModelFiles
