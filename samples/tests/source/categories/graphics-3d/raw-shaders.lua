-- Raw shaders: a hologram globe over a projector and a blob of two balls that melt together and part, each drawn by a raw shader of the test project that writes its own vertex and fragment stages, the blob marching its rays and writing its depth, so it casts its shadow, darkens the plinth under it through the ambient occlusion of the stage and takes an outline, with the time of the world running or held still.
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')

local RawShaders = haylen.class('RawShaders', Stage3D)

RawShaders.times = {{id = '1', text = 'Running'}, {id = '0', text = 'Held still'}}
RawShaders.outlines = {{id = 'on', text = 'On'}, {id = 'off', text = 'Off'}}

-- The middle of the projector and of the blob on the plinth, the radius of the globe and of the balls, the height of the middle of each, and the size of the box that the blob marches inside, in meters.
RawShaders.projectorAt = m.vec3(-0.85, 0, 0)
RawShaders.blobAt = m.vec3(0.75, 0, 0)
RawShaders.globeRadius = 0.42
RawShaders.globeHeight = 0.72
RawShaders.ballRadius = 0.28
RawShaders.blobHeight = 0.42
RawShaders.blobBox = m.vec3(1.3, 0.84, 0.84)

RawShaders.bounds = m.box3d({-1.35, 0, -0.5}, {1.45, 1.15, 0.5})
RawShaders.yaw = math.rad(-12)
RawShaders.pitch = math.rad(22)

RawShaders.code = [[
local blob = graphics3d.newMaterial({model = 'unlit', shader = assets.shader('shaders/raw-blob.shader')})
blob:set('blob_color', {0.95, 0.62, 0.08, 1})
blob:set('blob_center', {0.75, 0.42, 0, 0.28})
blob:set('blob_motion', {0.3, 0.2, 0.12, 0})
world:add({mesh = box, materials = {blob}, outline = true})]]

function RawShaders:enter()
    self:look({bounds = RawShaders.bounds, yaw = RawShaders.yaw, pitch = RawShaders.pitch})
    self:ground()
    local world = self:renderWorld()
    self:addHologram(world)
    self:addBlob(world)
    self:label({text = 'Hologram, raw shader', at = RawShaders.projectorAt + m.vec3(0, RawShaders.globeHeight + RawShaders.globeRadius * 0.7, 0), around = RawShaders.bounds})
    self:label({text = 'Marched blob, raw shader that writes its depth', at = RawShaders.blobAt + m.vec3(RawShaders.ballRadius, RawShaders.blobHeight + RawShaders.ballRadius * 0.8, 0), around = RawShaders.bounds})
    self:frame({
        hint = 'The bands of the hologram scroll up the globe and the two balls melt into one blob and part. The blob casts its shadow, darkens the plinth where it nears it and keeps its outline, while the time held still freezes both.',
        controls = {
            ui.formField{label = 'Time', ui.stepper{id = 'time', items = RawShaders.times, selected = '1', wrap = true, onChange = function(event) world.timeScale = tonumber(event.selected) end}},
            ui.formField{label = 'Outline', ui.stepper{id = 'outline', items = RawShaders.outlines, selected = 'on', wrap = true, onChange = function(event) self.blob.outline = event.selected == 'on' end}},
        },
    })
end

-- The hologram globe floats over a projector of the scenery and draws blended in its own light from both sides.
function RawShaders:addHologram(world)
    local at = RawShaders.projectorAt
    local projector = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = 0.26, bottomRadius = 0.32, height = 0.1, radialSegments = 48}))
    world:add({mesh = projector, materials = {self:material('scenery')}, transform = m.compose(at + m.vec3(0, 0.05, 0))})
    local hologram = graphics3d.newMaterial({model = 'unlit', alphaMode = 'blend', doubleSided = true, shader = assets.shader('shaders/raw-hologram.shader')})
    hologram:set('hologram_color', {0.25, 0.85, 1, 3})
    hologram:set('hologram_bands', {14, 0.25, 0, 0})
    local globe = graphics3d.newMesh(graphics3d.primitives.sphere({radius = RawShaders.globeRadius, widthSegments = 64, heightSegments = 32}))
    world:add({mesh = globe, materials = {hologram}, transform = m.compose(at + m.vec3(0, RawShaders.globeHeight, 0)), castsShadows = false})
end

-- The blob marches inside a box around the reach of its balls, which the box never shows itself.
function RawShaders:addBlob(world)
    local at = RawShaders.blobAt
    local middle = at + m.vec3(0, RawShaders.blobHeight, 0)
    local blob = graphics3d.newMaterial({model = 'unlit', shader = assets.shader('shaders/raw-blob.shader')})
    blob:set('blob_color', {0.95, 0.62, 0.08, 1})
    blob:set('blob_center', {middle.x, middle.y, middle.z, RawShaders.ballRadius})
    blob:set('blob_motion', {0.3, 0.2, 0.12, 0})
    local box = graphics3d.newMesh(graphics3d.primitives.box({size = RawShaders.blobBox}))
    self.blob = world:add({mesh = box, materials = {blob}, transform = m.compose(middle), outline = true})
end

function RawShaders:update(dt)
    RawShaders.super.update(self, dt)
    self:status(string.format('World time %.1f s', self:renderWorld().time))
end

return RawShaders
