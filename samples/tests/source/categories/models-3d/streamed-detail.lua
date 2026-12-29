-- Streamed detail: a visitor walks between four vases on pedestals, whose model loads with the option `stream`. A vase far ahead is a rough shape with a blurred glaze, and its finer shape and its sharper glaze arrive as the visitor comes near. A tag over each vase tells the shape and the glaze that it holds, the lines of its triangles show the change of its shape, and a budget too small for all of them keeps the far vases rough. The person walks the visitor, sets the budget and shows or hides the lines.
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Test = require('harness.test')
local outdoors = require('categories.graphics-3d.outdoors')

local StreamedDetail = haylen.class('StreamedDetail', Test)

-- The slider goes down to a budget that nothing fits, which the log tells.
StreamedDetail.writesLog = true

StreamedDetail.file = 'models-3d/streamed/vases.glb'

-- The vases in the order of the file, each with its place along the gallery.
StreamedDetail.vases = {
    {name = 'Amphora', at = m.vec3(-1.25, 0, 0)},
    {name = 'Gourd', at = m.vec3(1.25, 0, -4)},
    {name = 'Trumpet', at = m.vec3(-1.25, 0, -8)},
    {name = 'Jar', at = m.vec3(1.25, 0, -12)},
}

-- The size of a pedestal and the height of the tag over its vase, in meters.
StreamedDetail.pedestal = m.vec3(0.95, 0.7, 0.95)
StreamedDetail.tagHeight = 2.2

-- The walk of the visitor: the height of the eyes, where it starts and ends along `z`, and the seconds of one way.
StreamedDetail.walk = {height = 1.55, from = 4, to = -10.4, seconds = 14}

-- The pixels along each side of a whole glaze, and the megabytes of the budget at the start.
StreamedDetail.texels = 512
StreamedDetail.budget = 8
StreamedDetail.megabyte = 1024 * 1024

StreamedDetail.claim = 'The vase beside the visitor shows all of its detail'

function StreamedDetail:enter()
    self.results = Results(self.entry.code)
    self.results:set('detail', 'waiting', StreamedDetail.claim)
    self.appBudget = graphics.streaming().budget
    self.budget = StreamedDetail.budget
    self.time, self.place, self.byHand, self.lines = 0, 0, false, true
    graphics.setStreaming({budget = self.budget * StreamedDetail.megabyte})

    local world = scene.world(self)
    self.world = graphics3d.renderWorld(world)
    self.eye = graphics3d.newCamera({clearColor = m.color('#FF9FC3DA'), farPlane = 60, exposure = 0.4, post = {toneMapping = 'neutral'}, effects = {'ambientOcclusion'}, antialiasing = 'temporal'})
    self:build()
    self:placeVases(nodes3d.tree(world))
    self:step()
    self:showCode()
    self:frame({
        hint = 'Each vase starts as a rough shape with a blurred glaze, and its finer detail comes from the file as the visitor walks up to it. A small budget lets go of the vases behind to make room for the one ahead.',
        controls = {
            ui.toggle{id = 'walks', text = 'The visitor walks', checked = true, onChange = function(event) self.byHand = not event.checked end},
            ui.formField{label = 'Place of the visitor', ui.slider{id = 'place', min = 0, max = 1, step = 0.01, value = 0, onChange = function(event) self:walkTo(event.value) end}},
            ui.formField{label = 'Budget in MB', ui.slider{id = 'budget', min = 0, max = 8, step = 0.5, value = self.budget, showValue = true, onChange = function(event) self:setBudget(event.value) end}},
            ui.toggle{id = 'lines', text = 'Lines of the triangles', checked = true, onChange = function(event) self:showLines(event.checked) end},
        },
        focus = 'walks',
    })
end

-- The hall of the gallery with a carpet, its pedestals and its light.
function StreamedDetail:build()
    local primitives = graphics3d.primitives
    local block = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(1, 1, 1), radius = 0.02, segments = 2}))
    local stone = graphics3d.newMaterial({baseColor = m.color('#FFD9D0BF'), roughness = 0.85})
    local plaster = graphics3d.newMaterial({baseColor = m.color('#FFF6E7C8'), roughness = 0.95})
    local carpet = graphics3d.newMaterial({baseColor = m.color('#FFB5483A'), roughness = 1})
    local wood = graphics3d.newMaterial({baseColor = m.color('#FFB07A45'), roughness = 0.7})
    local parts = {
        {material = stone, at = m.vec3(0, -0.1, -5), size = m.vec3(6, 0.2, 24)},
        {material = carpet, at = m.vec3(0, 0.01, -5), size = m.vec3(1.1, 0.03, 23)},
        {material = plaster, at = m.vec3(-2.9, 1.7, -5), size = m.vec3(0.2, 3.4, 24)},
        {material = plaster, at = m.vec3(2.9, 1.7, -5), size = m.vec3(0.2, 3.4, 24)},
        {material = plaster, at = m.vec3(0, 1.7, -16.9), size = m.vec3(6, 3.4, 0.2)},
        {material = wood, at = m.vec3(-2.78, 0.45, -5), size = m.vec3(0.06, 0.9, 23.6)},
        {material = wood, at = m.vec3(2.78, 0.45, -5), size = m.vec3(0.06, 0.9, 23.6)},
        {material = wood, at = m.vec3(0, 0.45, -16.78), size = m.vec3(5.6, 0.9, 0.06)},
    }
    for _, vase in ipairs(StreamedDetail.vases) do
        parts[#parts + 1] = {material = stone, at = vase.at + m.vec3(0, StreamedDetail.pedestal.y / 2, 0), size = StreamedDetail.pedestal}
    end
    for _, part in ipairs(parts) do
        self.world:add({mesh = block, materials = {part.material}, transform = m.compose(part.at, nil, part.size)})
    end
    self.world:addLight({type = 'hemisphere', color = {r = 0.9, g = 0.92, b = 1, a = 1}, groundColor = {r = 0.62, g = 0.55, b = 0.46, a = 1}, intensity = 3})
    self.world:addLight({type = 'directional', color = {r = 1, g = 0.95, b = 0.86, a = 1}, intensity = 4.5, direction = m.vec3(-0.35, -1, -0.45), castsShadows = true, shadowDistance = 24})
end

-- Places each vase of the model on its pedestal with a tag over it. The meshes that stream come in the order of the vases of the file.
function StreamedDetail:placeVases(tree)
    local model = assets.load(StreamedDetail.file, nil, {stream = true, barycentrics = true})
    local root = model:instantiate(tree)
    local streamed = {}
    for _, mesh in ipairs(model.meshes) do
        if mesh and mesh.streamed then
            streamed[#streamed + 1] = mesh
        end
    end
    self.entries = {}
    for index, vase in ipairs(StreamedDetail.vases) do
        local node = root:find(vase.name)
        node.position = vase.at + m.vec3(0, StreamedDetail.pedestal.y, 0)
        local anchor = graphics3d.newAnchor(self.eye, vase.at + m.vec3(0, StreamedDetail.tagHeight, 0), {scaleDistance = 5, minScale = 0.6})
        local tag = ui.mount(ui.panel{padding = 8, ui.label{id = 'detail', text = vase.name}}, {owner = self})
        tag:anchorTo(anchor)
        self.entries[index] = {vase = vase, mesh = streamed[index], material = model.materials[index], tag = tag}
    end
    if #streamed ~= #self.entries then
        self.results:set('detail', 'skip', StreamedDetail.claim, 'The files of the app folder hold no levels of detail. The command "haylen app run" prepares them.')
    end
    self:showLines(self.lines)
end

function StreamedDetail:showLines(shown)
    self.lines = shown
    for _, entry in ipairs(self.entries) do
        entry.material.wireframeWidth = shown and 1 or 0
        entry.material.wireframeColor = m.color('#66101418')
    end
end

function StreamedDetail:setBudget(value)
    self.budget = value
    graphics.setStreaming({budget = value * StreamedDetail.megabyte})
    self:showCode()
end

-- A hand on the place of the visitor stops it from walking by itself.
function StreamedDetail:walkTo(place)
    self.place, self.byHand = place, true
    self:set('walks', {checked = false})
end

-- The code card shows the calls with the budget that the person set.
function StreamedDetail:showCode()
    self:setCode(string.format([[
graphics.setStreaming({budget = %.1f * 1024 * 1024}) -- Bytes for every streamed texture and mesh.
local vases = assets.load('%s', nil, {stream = true})
vases:instantiate(tree)
for _, mesh in ipairs(vases.meshes) do
    if mesh and mesh.streamed then print(mesh.loadedLevel, #mesh.lods) end
end]], self.budget, StreamedDetail.file))
end

-- Stands the visitor at its place along the hall, whose gaze turns to the side of the vase ahead.
function StreamedDetail:step()
    local walk = StreamedDetail.walk
    local z = walk.from + (walk.to - walk.from) * self.place
    local gaze = 0
    for _, vase in ipairs(StreamedDetail.vases) do
        local ahead = z - vase.at.z
        gaze = gaze + vase.at.x * 0.8 * math.max(0, 1 - math.abs(ahead - 2) / 2)
    end
    self.eye.position = m.vec3(0, walk.height, z)
    self.eye:lookAt(m.vec3(gaze, 1.3, z - 2.4))
end

function StreamedDetail:update(dt)
    StreamedDetail.super.update(self, dt)
    if not self.byHand then
        self.time = self.time + dt
        self.place = 0.5 - 0.5 * math.cos(self.time / StreamedDetail.walk.seconds * math.pi)
        self:set('place', {value = self.place})
    end
    self:step()
    for _, entry in ipairs(self.entries) do
        self:showDetail(entry)
    end
    local streaming = graphics.streaming()
    local megabyte = StreamedDetail.megabyte
    self:status(string.format('Holds %.1f MB of %.1f MB, the view wants %.1f MB, loading %d', streaming.bytes / megabyte, streaming.budget / megabyte, streaming.wantedBytes / megabyte, streaming.loading))
end

-- Writes what a vase holds on its tag once it changes.
function StreamedDetail:showDetail(entry)
    if not entry.mesh then
        return
    end
    local shape, glaze = entry.mesh.loadedLevel, entry.material.baseColorTexture.loadedLevel
    if shape == entry.shape and glaze == entry.glaze then
        return
    end
    entry.shape, entry.glaze = shape, glaze
    entry.tag:set('detail', {text = string.format('%s\nShape %d of %d\nGlaze %d px', entry.vase.name, #entry.mesh.lods + 1 - shape, #entry.mesh.lods + 1, StreamedDetail.texels // 2 ^ glaze)})
    if shape == 0 and glaze == 0 then
        self.results:set('detail', 'pass', StreamedDetail.claim, string.format('The %s holds its finest shape and its whole glaze.', entry.vase.name:lower()))
    end
end

function StreamedDetail:isTouring()
    return self.results.byKey.detail.state == 'waiting'
end

function StreamedDetail:render()
    outdoors.render(self, self.world, self.eye)
end

function StreamedDetail:exit()
    StreamedDetail.super.exit(self)
    graphics.setStreaming({budget = self.appBudget})
end

return StreamedDetail
