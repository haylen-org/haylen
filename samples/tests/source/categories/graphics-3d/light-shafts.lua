-- Light shafts: a low sun behind a colonnade and a canopy of beams, whose light casts rays through the gaps between the pillars and the beams as it sweeps across a hazy sky, with the default shafts, long golden shafts of the test or none.
local debugging = require('haylen.debug')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local LightShafts = haylen.class('LightShafts', Test)

local kModes = {{id = 'lightShafts', text = 'Default shafts'}, {id = 'goldenShafts', text = 'Golden shafts'}, {id = 'none', text = 'No shafts'}}

local kCode = [[
local sun = world:addLight({type = 'directional', intensity = 3, direction = m.vec3(0.2, -0.15, 1), lightShafts = true})
camera.postEffects = {'lightShafts'}
local golden = graphics3d.newLightShafts({intensity = 1.5, radius = 0.4, length = 1})
graphics3d.addPostEffect('goldenShafts', golden, {owner = self})]]

function LightShafts:enter()
    self.time = 0
    self.world = graphics3d.newRenderWorld()
    local ground = graphics3d.newMaterial({baseColor = {r = 0.34, g = 0.3, b = 0.24, a = 1}, roughness = 0.9})
    local stone = graphics3d.newMaterial({baseColor = {r = 0.52, g = 0.47, b = 0.4, a = 1}, roughness = 0.8})
    local wood = graphics3d.newMaterial({baseColor = {r = 0.36, g = 0.24, b = 0.15, a = 1}, roughness = 0.7})
    self.world:add({mesh = shapes.floor(20), materials = {ground}})
    local box = shapes.box(1)
    for index = -4, 4 do
        self.world:add({mesh = box, materials = {stone}, transform = m.compose({index * 1.1, 1.6, -5}, nil, {0.45, 3.2, 0.45})})
    end
    for index = -3, 3 do
        self.world:add({mesh = box, materials = {wood}, transform = m.compose({0, 3.35, -5 + index * 0.6}, nil, {10, 0.18, 0.22})})
    end
    self.world:addLight({type = 'hemisphere', color = {r = 0.55, g = 0.6, b = 0.7, a = 1}, groundColor = {r = 0.25, g = 0.2, b = 0.15, a = 1}, intensity = 0.5})
    self.sun = self.world:addLight({type = 'directional', color = {r = 1, g = 0.82, b = 0.6, a = 1}, intensity = 3, direction = m.vec3(0, -0.15, 1), lightShafts = true})
    self.golden = graphics3d.newLightShafts({intensity = 1.5, radius = 0.4, length = 1})
    graphics3d.addPostEffect('goldenShafts', self.golden, {owner = self})
    self.eye = graphics3d.newCamera({position = m.vec3(0, 1.4, 3), clearColor = {r = 0.62, g = 0.6, b = 0.56, a = 1}, antialiasing = 'temporal', postEffects = {'lightShafts'}})
    self.eye:lookAt(m.vec3(0, 2, -5))
    self:frame({
        hint = 'The sun sweeps behind the colonnade: rays of its light fan out through every gap between the pillars and under the beams, and the shafts move with the sun.',
        code = kCode,
        controls = {
            ui.formField{label = 'Shafts', ui.stepper{id = 'mode', items = kModes, selected = 'lightShafts', onChange = function(event) self:choose(event.value) end}},
        },
        focus = 'mode',
    })
end

function LightShafts:choose(mode)
    self.eye.postEffects = mode == 'none' and {} or {mode}
end

function LightShafts:update(dt)
    LightShafts.super.update(self, dt)
    self.time = self.time + dt
    self.sun.direction = m.vec3(math.sin(self.time * 0.2) * 0.4, -0.15, 1)
    local rendering = debugging.stats().rendering
    self:status(string.format('Passes %d, effects %d', rendering.passes or 0, rendering.effects3D or 0))
end

-- The view covers the play area, whose place on the screen the camera takes as a share of the visible area.
function LightShafts:render()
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

return LightShafts
