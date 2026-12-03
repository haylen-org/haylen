-- Lens flares: a low sun that sweeps across a sky behind a row of pillars and a lamp on a post, whose lights scatter the glow and the ghosts of a lens along the line through the middle of the view, which fade as a pillar slides in front of the sun, with the default elements, warm elements of the test or none.
local debugging = require('haylen.debug')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local LensFlares = haylen.class('LensFlares', Test)

local kModes = {{id = 'lensFlares', text = 'Default flares'}, {id = 'warmFlares', text = 'Warm flares'}, {id = 'none', text = 'No flares'}}

local kCode = [[
local sun = world:addLight({type = 'directional', intensity = 3, direction = m.vec3(0.3, -0.2, 1), lensFlare = true})
camera.postEffects = {'bloom', 'lensFlares'}
local warm = graphics3d.newLensFlares({intensity = 0.6, elements = {{distance = 0, size = 0.2, color = m.color(1, 0.8, 0.5, 1)}, {distance = 1.4, size = 0.06}}})
graphics3d.addPostEffect('warmFlares', warm, {owner = self})]]

function LensFlares:enter()
    self.time = 0
    self.world = graphics3d.newRenderWorld()
    local ground = graphics3d.newMaterial({baseColor = {r = 0.32, g = 0.3, b = 0.26, a = 1}, roughness = 0.9})
    local stone = graphics3d.newMaterial({baseColor = {r = 0.55, g = 0.5, b = 0.44, a = 1}, roughness = 0.8})
    self.world:add({mesh = shapes.floor(20), materials = {ground}})
    local pillar = shapes.box(1)
    for index = -3, 3 do
        self.world:add({mesh = pillar, materials = {stone}, transform = m.compose({index * 1.4, 1.5, -4}, nil, {0.35, 3, 0.35})})
    end
    self.world:add({mesh = pillar, materials = {stone}, transform = m.compose({2.2, 0.9, -1}, nil, {0.08, 1.8, 0.08})})
    self.world:addLight({type = 'hemisphere', color = {r = 0.55, g = 0.6, b = 0.75, a = 1}, groundColor = {r = 0.25, g = 0.2, b = 0.15, a = 1}, intensity = 0.6})
    self.sun = self.world:addLight({type = 'directional', color = {r = 1, g = 0.85, b = 0.65, a = 1}, intensity = 3, direction = m.vec3(0, -0.15, 1), lensFlare = true})
    self.world:addLight({type = 'point', color = {r = 1, g = 0.75, b = 0.45, a = 1}, intensity = 20, position = m.vec3(2.2, 1.9, -1), range = 8, lensFlare = true})
    self.warm = graphics3d.newLensFlares({intensity = 0.6, elements = {
        {distance = 0, size = 0.2, color = {r = 1, g = 0.8, b = 0.5, a = 1}},
        {distance = 0.6, size = 0.04, color = {r = 1, g = 0.6, b = 0.3, a = 1}},
        {distance = 1.4, size = 0.06, color = {r = 1, g = 0.7, b = 0.4, a = 1}},
        {distance = 1.8, size = 0.12, color = {r = 0.9, g = 0.5, b = 0.3, a = 1}},
    }})
    graphics3d.addPostEffect('warmFlares', self.warm, {owner = self})
    self.eye = graphics3d.newCamera({position = m.vec3(0, 1.2, 4), clearColor = {r = 0.45, g = 0.6, b = 0.85, a = 1}, antialiasing = 'temporal', postEffects = {'bloom', 'lensFlares'}})
    self.eye:lookAt(m.vec3(0, 1.6, -4))
    self:frame({
        hint = 'The sun sweeps behind the pillars: its glow and the ghosts across the middle of the view fade out while a pillar hides it and come back between them, and the lamp on its post keeps a small flare of its own.',
        code = kCode,
        controls = {
            ui.formField{label = 'Flares', ui.stepper{id = 'mode', items = kModes, selected = 'lensFlares', onChange = function(event) self:choose(event.value) end}},
        },
        focus = 'mode',
    })
end

function LensFlares:choose(mode)
    self.eye.postEffects = mode == 'none' and {'bloom'} or {'bloom', mode}
end

function LensFlares:update(dt)
    LensFlares.super.update(self, dt)
    self.time = self.time + dt
    self.sun.direction = m.vec3(math.sin(self.time * 0.25) * 0.5, -0.12, 1)
    local rendering = debugging.stats().rendering
    self:status(string.format('Passes %d, effects %d', rendering.passes or 0, rendering.effects3D or 0))
end

-- The view covers the play area, whose place on the screen the camera takes as a share of the visible area.
function LensFlares:render()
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

return LensFlares
