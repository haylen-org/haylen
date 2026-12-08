-- Camera effects: a colonnade with spinning lanterns that a camera glides along, seen through a depth of field that keeps the middle sharp and blurs the rest into round or six-bladed bokeh, a tilt-shift band that makes the scene a miniature, the motion blur of the spinning lanterns, a zoom or spin blur around the middle, or a lens with chromatic aberration, barrel distortion, a vignette and film grain.
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')

local CameraEffects = haylen.class('CameraEffects', Test)

local kEffects = {
    {id = 'focus', text = 'Depth of field'},
    {id = 'blades', text = 'Six-bladed bokeh'},
    {id = 'miniature', text = 'Tilt-shift miniature'},
    {id = 'motion', text = 'Motion blur'},
    {id = 'zoom', text = 'Zoom blur'},
    {id = 'spin', text = 'Spin blur'},
    {id = 'lens', text = 'Lens and film'},
    {id = 'none', text = 'No effect'},
}

local kCode = [[
local focus = graphics3d.newDepthOfField({focusDistance = 6, focusRange = 1, blades = 6})
graphics3d.addPostEffect('portrait', focus, {owner = self})
local film = graphics3d.newLens({chromaticAberration = 0.01, distortion = 0.15, vignette = 0.5, grain = 0.2})
graphics3d.addPostEffect('film', film, {owner = self})
camera.postEffects = {'portrait', 'film'}]]

function CameraEffects:enter()
    self.time = 0
    self.world = graphics3d.newRenderWorld()
    local primitives = graphics3d.primitives
    local marble = graphics3d.newMaterial({baseColor = {r = 0.85, g = 0.82, b = 0.78, a = 1}, roughness = 0.4})
    local floor = graphics3d.newMaterial({baseColor = {r = 0.25, g = 0.22, b = 0.2, a = 1}, roughness = 0.3})
    local lamp = graphics3d.newMaterial({baseColor = {r = 0, g = 0, b = 0, a = 1}, emissiveColor = {r = 1, g = 0.7, b = 0.35, a = 1}, emissiveStrength = 20})
    self.world:add({mesh = graphics3d.newMesh(primitives.plane({size = m.vec2(12, 40)})), materials = {floor}})
    local column = graphics3d.newMesh(primitives.cylinder({topRadius = 0.22, bottomRadius = 0.25, height = 3}))
    local lantern = graphics3d.newMesh(primitives.torusKnot({radius = 0.18, tube = 0.05}))
    self.lanterns = {}
    for row = 0, 9 do
        for side = -1, 1, 2 do
            self.world:add({mesh = column, materials = {marble}, transform = m.compose({side * 2, 1.5, -row * 2.5})})
            self.lanterns[#self.lanterns + 1] = {instance = self.world:add({mesh = lantern, materials = {lamp}}), place = m.vec3(side * 1.4, 1.6, -row * 2.5 - 1.25)}
        end
    end
    self.world:addLight({type = 'hemisphere', color = {r = 0.25, g = 0.28, b = 0.4, a = 1}, groundColor = {r = 0.08, g = 0.07, b = 0.06, a = 1}, intensity = 1})
    self.world:addLight({type = 'directional', direction = m.vec3(-0.3, -1, -0.4), intensity = 1.5})
    self.effects = {
        focus = graphics3d.newDepthOfField({focusDistance = 6, focusRange = 1.5, maxBlur = 0.015}),
        blades = graphics3d.newDepthOfField({focusDistance = 6, focusRange = 1.5, maxBlur = 0.02, blades = 6}),
        miniature = graphics3d.newDepthOfField({mode = 'tiltShift', bandCenter = 0.55, bandWidth = 0.08, maxBlur = 0.02}),
        motion = graphics3d.newMotionBlur({intensity = 1}),
        zoom = graphics3d.newRadialBlur({mode = 'zoom', strength = 0.15}),
        spin = graphics3d.newRadialBlur({mode = 'spin', strength = 0.08}),
        lens = graphics3d.newLens({chromaticAberration = 0.012, distortion = 0.15, vignette = 0.55, grain = 0.25, sharpen = 0.3}),
    }
    for name, effect in pairs(self.effects) do
        graphics3d.addPostEffect('cameraEffects' .. name, effect, {owner = self})
    end
    self.eye = graphics3d.newCamera({position = m.vec3(0, 1.7, 3), clearColor = {r = 0.04, g = 0.04, b = 0.07, a = 1}, antialiasing = 'temporal', postEffects = {'bloom'}})
    self:frame({
        hint = 'The depth of field keeps the lanterns about 6 meters away sharp and blurs the near and far ones into discs, or hexagons with six blades. The tilt-shift band keeps one strip sharp, so the colonnade looks like a model. The motion blur smears the spinning lanterns along their motion, and the zoom and spin blurs streak around the middle. With reduced motion on, the motion, zoom and spin blurs draw nothing and the grain holds still.',
        code = kCode,
        controls = {ui.formField{label = 'Effect', ui.stepper{id = 'effect', items = kEffects, selected = 'focus', onChange = function(event) self:choose(event.value) end}}},
        focus = 'effect',
    })
    self:choose('focus')
end

-- The status names the effect that draws, in the words of its stepper, before the bloom that every choice keeps.
function CameraEffects:choose(name)
    if self.effects[name] then
        self.eye.postEffects = {'cameraEffects' .. name, 'bloom'}
    else
        self.eye.postEffects = {'bloom'}
    end
    for _, item in ipairs(kEffects) do
        if item.id == name then
            self:status(self.effects[name] and string.format('%s, then bloom', item.text) or 'Bloom alone')
        end
    end
end

function CameraEffects:update(dt)
    CameraEffects.super.update(self, dt)
    self.time = self.time + dt
    local spin = m.fromAxisAngle(m.vec3(0.3, 1, 0.2):normalized(), self.time * 4)
    for _, lantern in ipairs(self.lanterns) do
        lantern.instance.transform = m.compose(lantern.place, spin)
    end
    local glide = math.sin(self.time * 0.3) * 0.6
    self.eye.position = m.vec3(glide, 1.7, 3)
    self.eye:lookAt(m.vec3(glide * 0.5, 1.4, -8))
end

-- The view covers the play area, whose place on the screen the camera takes as a share of the visible area.
function CameraEffects:render()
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

return CameraEffects
