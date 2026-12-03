-- Bloom and glow: neon tubes, glowing panels from 2 to 40 times white and a polished ball at night, whose bright light spreads a glow around itself through the bloom of the camera, physical by default, with a threshold for a stylized look, or none.
local debugging = require('haylen.debug')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local Bloom = haylen.class('Bloom', Test)

local kModes = {{id = 'bloom', text = 'Physical bloom'}, {id = 'neon', text = 'Threshold of white'}, {id = 'none', text = 'No bloom'}}
local kIntensities = {{id = '0.04', text = 'Intensity 0.04'}, {id = '0.1', text = 'Intensity 0.1'}, {id = '0.2', text = 'Intensity 0.2'}}

local kCode = [[
camera.postEffects = {'bloom'}
local neon = graphics3d.newBloom({intensity = 0.1, threshold = 1, knee = 0.3})
graphics3d.addPostEffect('neon', neon, {owner = self})
camera.postEffects = {'neon'}]]

function Bloom:enter()
    self.time = 0
    self.world = graphics3d.newRenderWorld()
    local ground = graphics3d.newMaterial({baseColor = {r = 0.08, g = 0.08, b = 0.1, a = 1}, roughness = 0.35})
    local chrome = graphics3d.newMaterial({baseColor = {r = 0.9, g = 0.9, b = 0.92, a = 1}, metallic = 1, roughness = 0.15})
    self.world:add({mesh = shapes.floor(12), materials = {ground}})
    self.world:add({mesh = shapes.sphere(0.45), materials = {chrome}, transform = m.compose({0.9, 0.45, 0.6})})
    local panel = shapes.box(1)
    local strengths = {2, 6, 15, 40}
    for index, strength in ipairs(strengths) do
        local glow = graphics3d.newMaterial({baseColor = {r = 0, g = 0, b = 0, a = 1}, emissiveColor = {r = 1, g = 0.85, b = 0.6, a = 1}, emissiveStrength = strength})
        self.world:add({mesh = panel, materials = {glow}, transform = m.compose({-2.1 + index * 0.75, 1.6, -1.2}, nil, {0.5, 0.5, 0.05})})
    end
    local pink = graphics3d.newMaterial({baseColor = {r = 0, g = 0, b = 0, a = 1}, emissiveColor = {r = 1, g = 0.2, b = 0.6, a = 1}, emissiveStrength = 12})
    local cyan = graphics3d.newMaterial({baseColor = {r = 0, g = 0, b = 0, a = 1}, emissiveColor = {r = 0.2, g = 0.85, b = 1, a = 1}, emissiveStrength = 12})
    self.tubes = {
        self.world:add({mesh = panel, materials = {pink}}),
        self.world:add({mesh = panel, materials = {cyan}}),
    }
    self.world:addLight({type = 'hemisphere', color = {r = 0.12, g = 0.14, b = 0.22, a = 1}, groundColor = {r = 0.04, g = 0.03, b = 0.05, a = 1}, intensity = 1})
    self.world:addLight({type = 'point', color = {r = 1, g = 0.3, b = 0.7, a = 1}, intensity = 6, position = m.vec3(-0.8, 0.6, 0.6), range = 6})
    self.neon = graphics3d.newBloom({intensity = 0.1, threshold = 1, knee = 0.3})
    graphics3d.addPostEffect('neonGlow', self.neon, {owner = self})
    self.physical = graphics3d.newBloom()
    graphics3d.addPostEffect('physicalGlow', self.physical, {owner = self})
    self.eye = graphics3d.newCamera({position = m.vec3(0, 1.3, 4), clearColor = {r = 0.01, g = 0.01, b = 0.02, a = 1}, antialiasing = 'temporal', postEffects = {'physicalGlow'}})
    self.eye:lookAt(m.vec3(0, 0.9, -0.5))
    self:frame({
        hint = 'The panels glow more the brighter they are: the dimmest, twice white, barely glows with the physical bloom, and the brightest spreads a wide halo. The threshold of white makes everything above white glow strongly and nothing below it, and the ball reflects the tubes with a glow of its own.',
        code = kCode,
        controls = {
            ui.formField{label = 'Bloom', ui.stepper{id = 'mode', items = kModes, selected = 'bloom', onChange = function(event) self:choose(event.value) end}},
            ui.formField{label = 'Intensity', ui.stepper{id = 'intensity', items = kIntensities, selected = '0.04', onChange = function(event) self.physical.intensity = tonumber(event.value) end}},
        },
        focus = 'mode',
    })
end

function Bloom:choose(mode)
    if mode == 'bloom' then
        self.eye.postEffects = {'physicalGlow'}
    elseif mode == 'neon' then
        self.eye.postEffects = {'neonGlow'}
    else
        self.eye.postEffects = {}
    end
end

function Bloom:update(dt)
    Bloom.super.update(self, dt)
    self.time = self.time + dt
    local swing = math.sin(self.time * 0.8) * 0.4
    self.tubes[1].transform = m.compose({-0.9, 0.9 + swing * 0.3, 0.2}, m.fromAxisAngle(m.vec3(0, 0, 1), 0.3 + swing), {1.2, 0.06, 0.06})
    self.tubes[2].transform = m.compose({1.6, 1.0, -0.4}, m.fromAxisAngle(m.vec3(0, 0, 1), 1.2 - swing), {1, 0.06, 0.06})
    local rendering = debugging.stats().rendering
    self:status(string.format('Passes %d, effects %d', rendering.passes or 0, rendering.effects3D or 0))
end

-- The view covers the play area, whose place on the screen the camera takes as a share of the visible area.
function Bloom:render()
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

return Bloom
