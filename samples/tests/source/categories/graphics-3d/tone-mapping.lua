-- Tone mapping, grading and exposure: a row of glowing panels from dim to many times brighter than white, next to colored spheres in the light of a sun, through each curve of tone mapping and look of AgX, a soft curve of the test project that a shader adds, and through gradings of a warm lamp, a cool shade, a bleached look and a film look, and with a manual or an automatic exposure, so the bright panels roll off toward white instead of clipping and every grading moves the colors of the whole view.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local ToneMapping = haylen.class('ToneMapping', Test)

local kCurves = {{id = 'agx', text = 'AgX'}, {id = 'aces', text = 'ACES'}, {id = 'reinhard', text = 'Reinhard'}, {id = 'cineon', text = 'Cineon'}, {id = 'neutral', text = 'Neutral'}, {id = 'soft', text = 'Soft (shader)'}, {id = 'none', text = 'None'}}
local kLooks = {{id = 'base', text = 'Base'}, {id = 'punchy', text = 'Punchy'}, {id = 'golden', text = 'Golden'}}
local kExposures = {{id = 'manual', text = 'Manual'}, {id = 'auto', text = 'Automatic'}}
local kGradings = {{id = 'none', text = 'None'}, {id = 'lamp', text = 'Warm lamp'}, {id = 'shade', text = 'Cool shade'}, {id = 'bleach', text = 'Bleached'}, {id = 'film', text = 'Film'}}
-- The grading of each item, by its id, which stays out of the items that the stepper takes.
local kGradingValues = {
    lamp = {temperature = 4200},
    shade = {temperature = 9000, tint = 0.1},
    bleach = {saturation = 0.35, contrast = 1.25},
    film = {hue = 0.05, saturation = 1.15, lift = m.vec3(0.03, 0.02, 0.05), gamma = m.vec3(1.05, 1, 0.95), gain = m.vec3(1.02, 1, 0.94)},
}

local kCode = [[
graphics3d.addToneMapping('soft', assets.shader('shaders/soft-tone.shader'))
local camera = graphics3d.newCamera({toneMapping = 'agx', agxLook = 'punchy'})
camera.grading = {temperature = 4200, saturation = 1.1, contrast = 1.05}
local soft = graphics3d.newCamera({toneMapping = 'reinhard', whitePoint = 6})
camera.autoExposure = {compensation = 0.5}]]

function ToneMapping:enter()
    self.time = 0
    -- The soft curve of the test project joins the curves of the engine for as long as the test lasts.
    graphics3d.addToneMapping('soft', assets.shader('shaders/soft-tone.shader'), {owner = self})
    self.world = graphics3d.newRenderWorld()
    local floor = graphics3d.newMaterial({baseColor = {r = 0.55, g = 0.53, b = 0.5, a = 1}, roughness = 0.85})
    self.world:add({mesh = shapes.floor(14), materials = {floor}})
    -- The panels glow from a quarter of white to 32 times white, each twice the one before.
    local panel = shapes.box(1)
    for index = 1, 8 do
        local glow = graphics3d.newMaterial({baseColor = {r = 0, g = 0, b = 0, a = 1}, roughness = 1, emissiveColor = {r = 1, g = 0.62, b = 0.3, a = 1}, emissiveStrength = 0.25 * 2 ^ (index - 1)})
        self.world:add({mesh = panel, materials = {glow}, transform = m.compose({(index - 4.5) * 0.9, 1.6, -1}, nil, {0.7, 0.7, 0.1})})
    end
    -- The spheres show saturated colors in direct light, where the curves and the gradings differ most.
    local colors = {{r = 0.85, g = 0.12, b = 0.1, a = 1}, {r = 0.95, g = 0.75, b = 0.1, a = 1}, {r = 0.15, g = 0.6, b = 0.25, a = 1}, {r = 0.12, g = 0.35, b = 0.85, a = 1}, {r = 0.7, g = 0.25, b = 0.75, a = 1}}
    local sphere = shapes.sphere(0.4)
    for index, color in ipairs(colors) do
        local material = graphics3d.newMaterial({baseColor = color, roughness = 0.4})
        self.world:add({mesh = sphere, materials = {material}, transform = m.compose({(index - 3) * 1.1, 0.4, 0.8})})
    end
    self.world:addLight({type = 'directional', color = {r = 1, g = 0.97, b = 0.9, a = 1}, intensity = 4, direction = m.vec3(-1, -2, -1.5)})
    self.world:addLight({type = 'hemisphere', color = {r = 0.5, g = 0.65, b = 1, a = 1}, groundColor = {r = 0.3, g = 0.25, b = 0.2, a = 1}, intensity = 0.6})
    self.eye = graphics3d.newCamera({position = m.vec3(0, 2.4, 6.2), clearColor = Test.stageColor, toneSettings = m.vec4(1.2, 0, 0, 0)})
    self.eye:lookAt(m.vec3(0, 0.9, 0))
    self:frame({
        hint = 'The panels double in brightness from left to right: a curve rolls the bright ones off toward white while None clips them to one flat color. Soft is a curve of the test project, a shader that adds itself as a tone mapping. The looks of AgX and the gradings change the colors of the whole view, and the automatic exposure darkens the view toward middle gray over a second.',
        code = kCode,
        controls = {
            ui.formField{label = 'Tone mapping', ui.stepper{id = 'curve', items = kCurves, selected = 'agx', wrap = true, onChange = function(event) self.eye.toneMapping = event.value end}},
            ui.formField{label = 'AgX look', ui.stepper{id = 'look', items = kLooks, selected = 'base', wrap = true, onChange = function(event) self.eye.agxLook = event.value end}},
            ui.formField{label = 'Grading', ui.stepper{id = 'grading', items = kGradings, selected = 'none', wrap = true, onChange = function(event) self:grade(event.value) end}},
            ui.formField{label = 'Exposure', ui.stepper{id = 'exposure', items = kExposures, selected = 'manual', wrap = true, onChange = function(event) self.eye.autoExposure = event.value == 'auto' and {speedUp = 2, speedDown = 2} or nil end}},
        },
        focus = 'curve',
    })
end

-- Takes the grading of the item the stepper names, or none.
function ToneMapping:grade(id)
    self.eye.grading = kGradingValues[id]
end

function ToneMapping:update(dt)
    ToneMapping.super.update(self, dt)
    self.time = self.time + dt
    -- The camera drifts a little, so the highlights of the spheres move.
    self.eye.position = m.vec3(math.sin(self.time * 0.3) * 0.6, 2.4, 6.2)
    self.eye:lookAt(m.vec3(0, 0.9, 0))
    self:status(string.format('Curve %s, look %s, temperature %d K, exposure %s', self.eye.toneMapping, self.eye.agxLook, math.floor(self.eye.grading.temperature), self.eye.autoExposure and 'automatic' or 'manual'))
end

-- The view covers the play area, whose place on the screen the camera takes as a share of the visible area.
function ToneMapping:render()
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

return ToneMapping
