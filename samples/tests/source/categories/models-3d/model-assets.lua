-- Model assets: three glTF files loaded in the background as `model3d` assets of `haylen.assets` and placed with `model:instantiate` in the tree of 3D nodes of a pane each. The cottage on the left comes with its meshes compressed by Draco, which the model decodes on the workers as it loads, so its file is less than half the plain cottage of MDL-001 and shows the same nine meshes. The character in the middle brings the seven morph targets of its face, and the person sets its smile and its open jaw on its `mesh3d` component with `graphics3d.setMorphWeights`. The campsite on the right lies at dusk and brings its point, spot and directional lights of `KHR_lights_punctual` as `light3d` components of its nodes, which the person turns on and off.
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local ui = require('haylen.ui')

local CampsiteFire = require('categories.models-3d.campsite-fire')
local Results = require('harness.results')
local Stage3D = require('harness.stage3d')

local ModelAssets = haylen.class('ModelAssets', Stage3D)

ModelAssets.panes = 3
ModelAssets.titles = {'Compressed with Draco', 'Morph targets', 'Lights of the file'}
ModelAssets.bounds = m.box3d({-1.6, 0, -1.6}, {1.6, 2, 1.6})

-- The file of each pane with the scale of its copy, so the three fit one framing, and the height that lifts the grass of the campsite, which reaches under the origin of its file, onto the plinth.
ModelAssets.files = {
    {path = 'models-3d/cottage-draco.glb', scale = 1, lift = 0},
    {path = 'animation-3d/blob.glb', scale = 1.6, lift = 0},
    {path = 'models-3d/campsite.glb', scale = 0.6, lift = 0.06},
}
ModelAssets.plain = 'models-3d/cottage.glb'

-- The nodes of the lights of the campsite with the name of each toggle, and the light of the sky at dusk in its pane.
ModelAssets.lights = {{node = 'Campsite/Fire Light', text = 'Fire'}, {node = 'Campsite/Lantern Light', text = 'Lantern'}, {node = 'Campsite/Moon', text = 'Moon'}}
ModelAssets.dusk = 0.12

-- The weights of the seven targets of the character in the order of its file, `jawOpen`, `mouthSmileLeft`, `mouthSmileRight`, `mouthPucker`, `cheekPuff`, `eyeBlinkLeft` and `eyeBlinkRight`, which the smile and the jaw change.
ModelAssets.rest = {0.25, 0.5, 0.5, 0, 0, 0, 0}

ModelAssets.code = [[
local cottage = assets.loadAsync('models-3d/cottage-draco.glb', 'model3d', {owner = self}):await()
cottage:instantiate(nodes3d.tree(world))
local face = blob:find('Blob'):component('mesh3d')
graphics3d.setMorphWeights(face, {0.25, 0.50, 0.50, 0, 0, 0, 0})
print(campsite:find('Campsite/Fire Light'):component('light3d'):get('type')) -- point]]

function ModelAssets:enter()
    self.models = {}
    self.roots = {}
    self.lightComponents = {}
    self.weights = {table.unpack(ModelAssets.rest)}
    self.loading = 0
    self.results = Results(self.entry.code)
    self.results:set('draco', 'waiting', 'The cottage of Draco holds the meshes of the plain cottage in a smaller file', 'The files load.')
    self.results:set('morph', 'waiting', 'The face takes the weights of its morph targets', 'The character loads.')
    self.results:set('lights', 'waiting', 'The campsite brings its three lights as components', 'The campsite loads.')

    self:look({bounds = ModelAssets.bounds})
    self:ground()
    for pane, text in ipairs(ModelAssets.titles) do
        self:title(pane, text)
    end

    -- The campsite lies at dusk, so its own lights show.
    local dusk = self:rig(3)
    dusk.sun.visible = false
    dusk.sky.intensity = ModelAssets.dusk

    for pane, file in ipairs(ModelAssets.files) do
        self:loadModel(pane, file)
    end
    self:loadPlain()

    local toggles = {}
    for index, entry in ipairs(ModelAssets.lights) do
        toggles[index] = ui.toggle{id = 'light' .. index, text = entry.text, checked = true, onChange = function(event) self:shine(index, event.checked) end}
    end
    self:frame({
        hint = 'Each model is an asset that loads in the background and places a copy of its file in a tree of nodes. Draco shrinks the cottage file, the sliders move the face through its morph targets, and the toggles turn the lights that the campsite file brings.',
        controls = {
            ui.formField{label = 'Smile', ui.slider{id = 'smile', min = -0.5, max = 1.5, step = 0.05, value = self.weights[2], showValue = true, onChange = function(event) self:shape(event.value, nil) end}},
            ui.formField{label = 'Jaw open', ui.slider{id = 'jaw', min = 0, max = 1, step = 0.05, value = self.weights[1], showValue = true, onChange = function(event) self:shape(nil, event.value) end}},
            ui.row{gap = 12, wrap = true, children = toggles},
        },
    })
    self:showCode()
end

-- Loads the file of a pane on the workers and places its copy in the tree of the pane once it arrives.
function ModelAssets:loadModel(pane, file)
    self.loading = self.loading + 1
    haylen.spawn(function()
        local model, message = assets.loadAsync(file.path, 'model3d', {owner = self}):await()
        self.loading = self.loading - 1
        if not model then
            self.results:set(pane == 1 and 'draco' or pane == 2 and 'morph' or 'lights', 'fail', 'The file ' .. file.path .. ' loads', tostring(message))
            return
        end
        self.models[pane] = model
        self.roots[pane] = model:instantiate(nodes3d.tree(self:nodesWorld(pane)), {position = m.vec3(0, file.lift, 0), scale = m.vec3(file.scale, file.scale, file.scale)})
        self:placed(pane)
    end, {owner = self})
end

-- The plain cottage loads only to compare its meshes and its file with the cottage of Draco.
function ModelAssets:loadPlain()
    self.loading = self.loading + 1
    haylen.spawn(function()
        local model, message = assets.loadAsync(ModelAssets.plain, 'model3d', {owner = self}):await()
        self.loading = self.loading - 1
        if not model then
            self.results:set('draco', 'fail', 'The file ' .. ModelAssets.plain .. ' loads', tostring(message))
            return
        end
        self.plainModel = model
        self:compareCottages()
    end, {owner = self})
end

function ModelAssets:placed(pane)
    if pane == 1 then
        self:compareCottages()
    elseif pane == 2 then
        self.face = self.roots[2]:find('Blob'):component('mesh3d')
        self:shape(nil, nil)
    else
        self.fire = CampsiteFire(self:renderWorld(3), self.roots[3]:find('Campsite/Campfire').worldPosition, ModelAssets.files[3].scale)
        for index, entry in ipairs(ModelAssets.lights) do
            local node = self.roots[3]:find(entry.node)
            self.lightComponents[index] = node and node:component('light3d')
        end
        local found = 0
        for index = 1, #ModelAssets.lights do
            found = found + (self.lightComponents[index] and 1 or 0)
        end
        self.results:set('lights', found == #ModelAssets.lights and 'pass' or 'fail', 'The campsite brings its three lights as components', string.format('%d of the %d light nodes of the file hold a "light3d" component.', found, #ModelAssets.lights))
    end
end

-- Draco keeps the meshes and their materials and only stores the vertices and the triangles in fewer bytes.
function ModelAssets:compareCottages()
    local draco, plain = self.models[1], self.plainModel
    if not draco or not plain then
        return
    end
    local compressed, full = assets.fileSize(ModelAssets.files[1].path), assets.fileSize(ModelAssets.plain)
    self.sizes = {compressed = compressed, full = full}
    local same = #draco.meshes == #plain.meshes and #draco.materials == #plain.materials
    self.results:set('draco', same and compressed < full and 'pass' or 'fail', 'The cottage of Draco holds the meshes of the plain cottage in a smaller file', string.format('The file of Draco holds %d meshes and %d materials in %d bytes, and the plain file %d meshes and %d materials in %d bytes.', #draco.meshes, #draco.materials, compressed, #plain.meshes, #plain.materials, full))
end

-- Sets the smile of both sides of the mouth or the open jaw, and reads the weights back from the component.
function ModelAssets:shape(smile, jaw)
    if smile then
        self.weights[2], self.weights[3] = smile, smile
    end
    if jaw then
        self.weights[1] = jaw
    end
    if not self.face then
        return
    end
    graphics3d.setMorphWeights(self.face, self.weights)
    local held = graphics3d.morphWeights(self.face)
    local same = #held == #self.weights
    for index = 1, #self.weights do
        same = same and math.abs(held[index] - self.weights[index]) < 1e-6
    end
    self.results:set('morph', same and 'pass' or 'fail', 'The face takes the weights of its morph targets', string.format('The component holds %d weights, the jaw at %.2f and the smile at %.2f.', #held, held[1] or 0, held[2] or 0))
    self:showCode()
end

function ModelAssets:shine(index, on)
    local light = self.lightComponents[index]
    if light then
        light:set('visible', on)
    end
    self:showCode()
end

-- The card shows the calls behind what each pane shows now.
function ModelAssets:showCode()
    local off = {}
    for index, entry in ipairs(ModelAssets.lights) do
        local light = self.lightComponents[index]
        if light and not light:get('visible') then
            off[#off + 1] = string.format("campsite:find('%s'):component('light3d'):set('visible', false)", entry.node)
        end
    end
    local lines = {
        "local cottage = assets.loadAsync('models-3d/cottage-draco.glb', 'model3d', {owner = self}):await()",
        'cottage:instantiate(nodes3d.tree(world))',
        "local face = blob:find('Blob'):component('mesh3d')",
        string.format('graphics3d.setMorphWeights(face, {%.2f, %.2f, %.2f, 0, 0, 0, 0})', self.weights[1], self.weights[2], self.weights[3]),
    }
    if #off > 0 then
        lines[#lines + 1] = table.concat(off, '\n')
    else
        lines[#lines + 1] = "print(campsite:find('Campsite/Fire Light'):component('light3d'):get('type')) -- point"
    end
    local source = table.concat(lines, '\n')
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function ModelAssets:hasPendingSteps()
    return self.loading > 0
end

function ModelAssets:update(dt)
    ModelAssets.super.update(self, dt)
    if self.fire then
        self.fire:update(dt)
    end
    local lit = {}
    for index, entry in ipairs(ModelAssets.lights) do
        local light = self.lightComponents[index]
        if light and light:get('visible') then
            lit[#lit + 1] = entry.text
        end
    end
    if self.loading > 0 then
        self:status(string.format('Loading %d files in the background', self.loading))
        return
    end
    local sizes = self.sizes or {compressed = 0, full = 0}
    self:status(string.format('Draco %d KB against %d KB plain   Smile %.2f, jaw %.2f   Lights on: %s', sizes.compressed // 1024, sizes.full // 1024, self.weights[2], self.weights[1], #lit > 0 and table.concat(lit, ', ') or 'none'))
end

return ModelAssets
