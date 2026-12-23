-- Camera effects: a colonnade on the plinth of the stage at dusk with spinning lanterns between its columns, seen by the camera of the stage through a depth of field that keeps the middle of the colonnade sharp and blurs the rest into round or six-bladed bokeh, a tilt-shift band that makes the scene a miniature, the motion blur of the spinning lanterns, a zoom or spin blur around the middle, or a lens with chromatic aberration, barrel distortion, a vignette and film grain.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')

local CameraEffects = haylen.class('CameraEffects', Stage3D)

CameraEffects.choices = {
    {id = 'focus', text = 'Depth of field'},
    {id = 'blades', text = 'Six-bladed bokeh'},
    {id = 'miniature', text = 'Tilt-shift miniature'},
    {id = 'motion', text = 'Motion blur'},
    {id = 'zoom', text = 'Zoom blur'},
    {id = 'spin', text = 'Spin blur'},
    {id = 'film', text = 'Lens and film'},
    {id = 'none', text = 'No effect'},
}

-- The rows of columns, the room between two rows and between the two sides, the height of a column, in meters, and the strength of the glow of a lantern in candela per square meter.
CameraEffects.rows = 6
CameraEffects.rowSpacing = 1.8
CameraEffects.halfWidth = 1.5
CameraEffects.columnHeight = 2.6
CameraEffects.glow = 25

-- The dusk that lets the lanterns glow: a weak sun and a dim sky.
CameraEffects.sunIntensity = 1.6
CameraEffects.skyIntensity = 0.6

CameraEffects.bounds = m.box3d({-1.9, 0, -2.2}, {1.9, 2.9, 2.2})
CameraEffects.yaw = math.rad(-14)
CameraEffects.pitch = math.rad(16)

-- The call that makes each effect, which the card shows with the calls that offer it to the camera.
CameraEffects.calls = {
    focus = "graphics3d.newDepthOfField({focusDistance = 6, focusRange = 1.5, maxBlur = 0.015})",
    blades = "graphics3d.newDepthOfField({focusDistance = 6, focusRange = 1.5, maxBlur = 0.02, blades = 6})",
    miniature = "graphics3d.newDepthOfField({mode = 'tiltShift', bandCenter = 0.55, bandWidth = 0.08, maxBlur = 0.02})",
    motion = "graphics3d.newMotionBlur({intensity = 1})",
    zoom = "graphics3d.newRadialBlur({mode = 'zoom', strength = 0.15})",
    spin = "graphics3d.newRadialBlur({mode = 'spin', strength = 0.08})",
    film = "graphics3d.newLens({chromaticAberration = 0.012, distortion = -0.15, vignette = 0.55, grain = 0.25, sharpen = 0.3})",
}

function CameraEffects:enter()
    self.time = 0
    -- The camera frames the middle of the colonnade, whose near and far rows reach out of the view, so the depth of field has something to blur in front and behind.
    self:look({bounds = CameraEffects.bounds, yaw = CameraEffects.yaw, pitch = CameraEffects.pitch})
    local length = (CameraEffects.rows - 1) * CameraEffects.rowSpacing
    self:ground({size = m.vec2(CameraEffects.halfWidth * 2 + Stage3D.plinthRoom * 2, length + Stage3D.plinthRoom * 2)})
    local world = self:renderWorld()
    local rig = self:rig()
    rig.sun.intensity = CameraEffects.sunIntensity
    rig.sky.intensity = CameraEffects.skyIntensity
    rig.sun.shadowCascades = 2
    rig.sun.shadowDistance = 40
    self:build(world)
    self.effects = {
        focus = graphics3d.newDepthOfField({focusDistance = 6, focusRange = 1.5, maxBlur = 0.015}),
        blades = graphics3d.newDepthOfField({focusDistance = 6, focusRange = 1.5, maxBlur = 0.02, blades = 6}),
        miniature = graphics3d.newDepthOfField({mode = 'tiltShift', bandCenter = 0.55, bandWidth = 0.08, maxBlur = 0.02}),
        motion = graphics3d.newMotionBlur({intensity = 1}),
        zoom = graphics3d.newRadialBlur({mode = 'zoom', strength = 0.15}),
        spin = graphics3d.newRadialBlur({mode = 'spin', strength = 0.08}),
        film = graphics3d.newLens({chromaticAberration = 0.012, distortion = -0.15, vignette = 0.55, grain = 0.25, sharpen = 0.3}),
    }
    for name, effect in pairs(self.effects) do
        graphics3d.addPostEffect(name, effect, {owner = self})
    end
    self:eye().antialiasing = 'temporal'
    self:frame({
        code = CameraEffects.source('focus'),
        hint = 'The depth of field keeps the lanterns in the middle of the colonnade sharp and blurs the near and far ones into discs, or hexagons with six blades. The tilt-shift band keeps one strip sharp, so the colonnade looks like a model. The motion blur smears the spinning lanterns along their motion, and the zoom and spin blurs streak around the middle. With reduced motion on, the motion, zoom and spin blurs draw nothing and the grain holds still.',
        controls = {ui.formField{label = 'Effect', ui.stepper{id = 'effect', items = CameraEffects.choices, selected = 'focus', wrap = true, onChange = function(event) self:choose(event.value) end}}},
    })
    self:choose('focus')
end

-- Builds the two rows of columns on their bases with their capitals, the beams that join their tops, and a lantern between every two columns of a side.
function CameraEffects:build(world)
    local primitives = graphics3d.primitives
    local height = CameraEffects.columnHeight
    local shaft = graphics3d.newMesh(primitives.cylinder({topRadius = 0.17, bottomRadius = 0.2, height = height - 0.3, radialSegments = 32}))
    local block = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(0.52, 0.15, 0.52), radius = 0.03, segments = 3}))
    local length = (CameraEffects.rows - 1) * CameraEffects.rowSpacing + 0.6
    local beam = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(0.5, 0.24, length), radius = 0.04, segments = 3}))
    local lantern = graphics3d.newMesh(primitives.torusKnot({radius = 0.16, tube = 0.045}))
    local marble = self:material('stone')
    local glow = self:material('accent', {emissive = CameraEffects.glow})
    local first = (CameraEffects.rows - 1) * CameraEffects.rowSpacing / 2
    self.lanterns = {}
    for side = -1, 1, 2 do
        local x = side * CameraEffects.halfWidth
        world:add({mesh = beam, materials = {marble}, transform = m.compose({x, height + 0.12, 0})})
        for row = 0, CameraEffects.rows - 1 do
            local z = first - row * CameraEffects.rowSpacing
            world:add({mesh = block, materials = {marble}, transform = m.compose({x, 0.075, z})})
            world:add({mesh = shaft, materials = {marble}, transform = m.compose({x, height / 2, z})})
            world:add({mesh = block, materials = {marble}, transform = m.compose({x, height - 0.075, z})})
            if row < CameraEffects.rows - 1 then
                local place = m.vec3(x * 0.7, 1.5, z - CameraEffects.rowSpacing / 2)
                self.lanterns[#self.lanterns + 1] = {instance = world:add({mesh = lantern, materials = {glow}}), place = place}
            end
        end
    end
end

-- The status names the effect that draws, in the words of its stepper, before the bloom that every choice keeps.
function CameraEffects:choose(name)
    local eye = self:eye()
    if self.effects[name] then
        Stage3D.changePost(self:eye(), {effects = {name, 'bloom'}})
    else
        Stage3D.changePost(self:eye(), {effects = {'bloom'}})
    end
    for _, item in ipairs(CameraEffects.choices) do
        if item.id == name then
            self:status(self.effects[name] and string.format('%s, then bloom', item.text) or 'Bloom alone')
        end
    end
    self:setCode(CameraEffects.source(name))
end

-- The calls that draw the effect of the name before the bloom, as the camera of the test draws it.
function CameraEffects.source(name)
    local call = CameraEffects.calls[name]
    if not call then
        return "camera.post = {effects = {'bloom'}}"
    end
    local lines = {
        string.format('local effect = %s', call),
        string.format("graphics3d.addPostEffect('%s', effect, {owner = self})", name),
        string.format("camera.post = {effects = {'%s', 'bloom'}}", name),
    }
    if name == 'focus' or name == 'blades' then
        lines[#lines + 1] = 'effect.focusDistance = (camera.position - middle):length()'
    end
    return table.concat(lines, '\n')
end

-- Spins the lanterns, and keeps the depth of field focused on the middle of the colonnade wherever the camera turns.
function CameraEffects:update(dt)
    CameraEffects.super.update(self, dt)
    self.time = self.time + dt
    local spin = m.fromAxisAngle(m.vec3(0.3, 1, 0.2):normalized(), self.time * 4)
    for _, lantern in ipairs(self.lanterns) do
        lantern.instance.transform = m.compose(lantern.place, spin)
    end
    local middle = (CameraEffects.bounds.min + CameraEffects.bounds.max) * 0.5
    local distance = (self:eye().position - middle):length()
    self.effects.focus.focusDistance = distance
    self.effects.blades.focusDistance = distance
end

return CameraEffects
