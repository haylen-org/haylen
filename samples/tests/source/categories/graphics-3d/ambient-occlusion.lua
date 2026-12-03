-- Ambient occlusion: a corner of a room with boxes, a stack and spheres on its floor under the sky, whose ambient light darkens in the creases, under the spheres and between the boxes with the built-in ambient occlusion of the camera, measured by the horizons or by the points of the hemisphere, at three radii, or stays flat without it.
local debugging = require('haylen.debug')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local AmbientOcclusion = haylen.class('AmbientOcclusion', Test)

local kModes = {{id = 'on', text = 'Occlusion on'}, {id = 'off', text = 'Occlusion off'}}
local kRadii = {{id = '0.25', text = 'Radius 0.25 m'}, {id = '0.5', text = 'Radius 0.5 m'}, {id = '1', text = 'Radius 1 m'}}
local kMethods = {{id = 'horizons', text = 'Horizons'}, {id = 'hemisphere', text = 'Hemisphere'}}

local kCode = [[
local occlusion = graphics3d.newAmbientOcclusion({radius = 0.5, method = 'horizons'})
graphics3d.addEffect('roomOcclusion', occlusion, {owner = self})
camera.effects = {'roomOcclusion'}]]

function AmbientOcclusion:enter()
    self.time = 0
    self.world = graphics3d.newRenderWorld()
    local plaster = graphics3d.newMaterial({baseColor = {r = 0.82, g = 0.8, b = 0.76, a = 1}, roughness = 0.95})
    local clay = graphics3d.newMaterial({baseColor = {r = 0.78, g = 0.45, b = 0.3, a = 1}, roughness = 0.8})
    local stone = graphics3d.newMaterial({baseColor = {r = 0.55, g = 0.62, b = 0.7, a = 1}, roughness = 0.7})
    local floor = shapes.floor(8)
    local box = shapes.box(0.8)
    local sphere = shapes.sphere(0.4)
    -- The floor and two walls meet in a corner behind the objects.
    self.world:add({mesh = floor, materials = {plaster}})
    self.world:add({mesh = floor, materials = {plaster}, transform = m.compose({0, 4, -2}, m.fromAxisAngle(m.right(), math.pi / 2))})
    self.world:add({mesh = floor, materials = {plaster}, transform = m.compose({-2.5, 4, 0}, m.fromAxisAngle(m.forward(), math.pi / 2))})
    self.world:add({mesh = box, materials = {clay}, transform = m.compose({-1.6, 0.4, -1.1})})
    self.world:add({mesh = box, materials = {clay}, transform = m.compose({-0.75, 0.4, -1.4}, m.fromAxisAngle(m.up(), 0.4))})
    self.world:add({mesh = box, materials = {stone}, transform = m.compose({-1.6, 1.2, -1.1}, m.fromAxisAngle(m.up(), 0.3))})
    for index = 1, 3 do
        self.world:add({mesh = sphere, materials = {stone}, transform = m.compose({(index - 1) * 0.95, 0.4, 0.2 - (index - 1) * 0.35})})
    end
    self.world:addLight({type = 'hemisphere', color = {r = 0.75, g = 0.82, b = 1, a = 1}, groundColor = {r = 0.4, g = 0.36, b = 0.3, a = 1}, intensity = 2.2})
    self.world:addLight({type = 'directional', color = {r = 1, g = 0.95, b = 0.85, a = 1}, intensity = 0.8, direction = m.vec3(1, -2, -1.5)})
    self.occlusion = graphics3d.newAmbientOcclusion({radius = 0.5, method = 'horizons'})
    graphics3d.addEffect('roomOcclusion', self.occlusion, {owner = self})
    self.eye = graphics3d.newCamera({position = m.vec3(1.8, 2.2, 4.2), clearColor = Test.stageColor, effects = {'roomOcclusion'}})
    self.eye:lookAt(m.vec3(-0.8, 0.5, -0.8))
    self:frame({
        hint = 'With occlusion the creases of the room, the floor under the spheres and the gaps between the boxes darken softly, while the open floor and the walls keep their light, and no dark halo crosses from an object onto the wall behind it. The horizons darken the creases most and gather over a few frames without noise.',
        code = kCode,
        controls = {
            ui.formField{label = 'Occlusion', ui.stepper{id = 'mode', items = kModes, selected = 'on', onChange = function(event) self.eye.effects = event.value == 'on' and {'roomOcclusion'} or {} end}},
            ui.formField{label = 'Radius', ui.stepper{id = 'radius', items = kRadii, selected = '0.5', onChange = function(event) self.occlusion.radius = tonumber(event.value) end}},
            ui.formField{label = 'Method', ui.stepper{id = 'method', items = kMethods, selected = 'horizons', onChange = function(event) self.occlusion.method = event.value end}},
        },
        focus = 'mode',
    })
end

function AmbientOcclusion:update(dt)
    AmbientOcclusion.super.update(self, dt)
    local rendering = debugging.stats().rendering
    self:status(string.format('Effects %d, passes %d', rendering.effects3D or 0, rendering.passes or 0))
end

-- The view covers the play area, whose place on the screen the camera takes as a share of the visible area.
function AmbientOcclusion:render()
    graphics2d.beginScreen({order = -1})
    local visible = viewport.visibleRect()
    graphics2d.drawRect(visible, ui.themeColor('background'))
    local stage = self.stage
    if not stage then
        return
    end
    self.eye.viewport = {x = (stage.x - visible.x) / visible.width, y = (stage.y - visible.y) / visible.height, width = stage.width / visible.width, height = stage.height / visible.height}
    graphics3d.render(self.world, self.eye)
end

return AmbientOcclusion
