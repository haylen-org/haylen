-- Tone mapping, grading and exposure: a row of glowing panels from a quarter of white to 32 times white next to colored spheres in the light of a sun, seen through one curve of tone mapping on the left of a line that the person drags and another on the right. The person picks the curve of each side among the curves of the engine and a soft curve that a shader of the test project adds, the look of AgX, a grading of the right side, the exposure in stops and the automatic exposure, and drags the sun across the sky, so the bright panels roll off toward white instead of clipping and every grading moves the colors of the right side. The code card shows the calls with the values on screen.
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local WipeStage = require('categories.graphics-3d.wipe-stage')
local shapes = require('categories.graphics-3d.shapes')

local ToneMapping = haylen.class('ToneMapping', WipeStage)

ToneMapping.curves = {{id = 'agx', text = 'AgX'}, {id = 'aces', text = 'ACES'}, {id = 'reinhard', text = 'Reinhard'}, {id = 'cineon', text = 'Cineon'}, {id = 'neutral', text = 'Neutral'}, {id = 'soft', text = 'Soft'}, {id = 'none', text = 'None'}}
ToneMapping.looks = {{id = 'base', text = 'Base'}, {id = 'punchy', text = 'Punchy'}, {id = 'golden', text = 'Golden'}}
ToneMapping.gradingItems = {{id = 'none', text = 'None'}, {id = 'lamp', text = 'Warm lamp'}, {id = 'shade', text = 'Cool shade'}, {id = 'bleach', text = 'Bleached'}, {id = 'film', text = 'Film'}}

-- The grading of each item, by its id, which stays out of the items that the stepper takes.
ToneMapping.gradings = {
    lamp = {temperature = 4200},
    shade = {temperature = 9000, tint = 0.1},
    bleach = {saturation = 0.35, contrast = 1.25},
    film = {hue = 0.05, saturation = 1.15, lift = m.vec3(0.03, 0.02, 0.05), gamma = m.vec3(1.05, 1, 0.95), gain = m.vec3(1.02, 1, 0.94)},
}

-- The grading of each item as the code card writes it.
ToneMapping.gradingCode = {
    lamp = '{temperature = 4200}',
    shade = '{temperature = 9000, tint = 0.1}',
    bleach = '{saturation = 0.35, contrast = 1.25}',
    film = '{hue = 0.05, saturation = 1.15, lift = m.vec3(0.03, 0.02, 0.05), gamma = m.vec3(1.05, 1, 0.95), gain = m.vec3(1.02, 1, 0.94)}',
}

-- The soft curve of the test project reads how fast it rolls off from the first of the settings of the camera.
ToneMapping.toneSettings = m.vec4(1.2, 0, 0, 0)
ToneMapping.center = m.vec3(0, 0.9, 0)

ToneMapping.code = [[
graphics3d.addToneMapping('soft', assets.shader('shaders/soft-tone.shader'), {owner = self})
camera.post = {toneMapping = 'agx', agxLook = 'base'}
camera.exposure = 1.00]]

function ToneMapping:enter()
    self:look({bounds = m.box3d({-3.8, 0, -1.2}, {3.8, 2.9, 1.6})})
    -- The soft curve of the test project joins the curves of the engine for as long as the test lasts.
    graphics3d.addToneMapping('soft', assets.shader('shaders/soft-tone.shader'), {owner = self})
    local world = self:renderWorld()
    local pane = self.orbit.panes[1]
    self:ground()
    -- The panels glow from a quarter of white to 32 times white, each twice the one before.
    local panel = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(1, 1, 1), radius = 0.04, segments = 3}))
    for index = 1, 8 do
        local glow = graphics3d.newMaterial({baseColor = {r = 0, g = 0, b = 0, a = 1}, roughness = 1, emissiveColor = {r = 1, g = 0.62, b = 0.3, a = 1}, emissiveStrength = 0.25 * 2 ^ (index - 1)})
        world:add({mesh = panel, materials = {glow}, transform = m.compose({(index - 4.5) * 0.9, 1.6, -1}, nil, {0.7, 0.7, 0.1})})
    end
    -- The spheres show saturated colors in direct light, where the curves and the gradings differ most.
    local colors = {{r = 0.85, g = 0.12, b = 0.1, a = 1}, {r = 0.95, g = 0.75, b = 0.1, a = 1}, {r = 0.15, g = 0.6, b = 0.25, a = 1}, {r = 0.12, g = 0.35, b = 0.85, a = 1}, {r = 0.7, g = 0.25, b = 0.75, a = 1}}
    local sphere = shapes.sphere(0.4)
    for index, color in ipairs(colors) do
        local material = graphics3d.newMaterial({baseColor = color, roughness = 0.4})
        world:add({mesh = sphere, materials = {material}, transform = m.compose({(index - 3) * 1.1, 0.4, 0.8})})
    end
    pane.sun.intensity = 4
    pane.sun.direction = m.vec3(-1, -2, -1.5)
    self.sunPoint = ToneMapping.center - pane.sun.direction:normalized() * 2.6

    self.right = {curve = 'agx', grading = 'none'}
    self.left = {curve = 'none'}
    self.agxLook = 'base'
    self.stops = 0
    Stage3D.changePost(self:eye(), {toneMapping = self.right.curve, toneSettings = ToneMapping.toneSettings})
    Stage3D.changePost(self.before, {toneMapping = self.left.curve, toneSettings = ToneMapping.toneSettings})
    self:showLabels()

    self:addHandle({id = 'sun', text = 'Sun', plane = 'sky', center = ToneMapping.center, color = Test.warm, get = function() return self.sunPoint end, set = function(point) self:moveSun(point) end})
    self:frame({
        hint = 'The panels double in brightness from left to right: a curve rolls the bright ones off toward white while None clips them to one flat color. Soft is a curve of the test project, a shader that adds itself as a tone mapping. The looks change the colors of every side that draws with AgX, a grading changes those of the right side alone, and the automatic exposure darkens the view toward middle gray over a second.',
        controls = {
            ui.formField{label = 'Right curve', ui.stepper{id = 'rightCurve', items = ToneMapping.curves, selected = 'agx', wrap = true, onChange = function(event) self:pickCurve(self:eye(), self.right, event.selected) end}},
            ui.formField{label = 'Left curve', ui.stepper{id = 'leftCurve', items = ToneMapping.curves, selected = 'none', wrap = true, onChange = function(event) self:pickCurve(self.before, self.left, event.selected) end}},
            ui.formField{label = 'AgX look', ui.stepper{id = 'look', items = ToneMapping.looks, selected = 'base', wrap = true, onChange = function(event) self:pickLook(event.selected) end}},
            ui.formField{label = 'Right grading', ui.stepper{id = 'grading', items = ToneMapping.gradingItems, selected = 'none', wrap = true, onChange = function(event) self:grade(event.selected) end}},
            ui.formField{label = 'Exposure in stops', ui.slider{id = 'stops', min = -3, max = 3, step = 0.25, value = 0, showValue = true, onChange = function(event) self:expose(event.value) end}},
            ui.toggle{id = 'auto', text = 'Automatic exposure', onChange = function(event) self:automate(event.checked) end},
        },
    })
end

-- The text of an item of a list by its id.
function ToneMapping.textOf(items, id)
    for _, item in ipairs(items) do
        if item.id == id then
            return item.text
        end
    end
    return id
end

-- The plates name the curve of each side, and the grading of the right side when it has one.
function ToneMapping:showLabels()
    local right = ToneMapping.textOf(ToneMapping.curves, self.right.curve)
    if self.right.grading ~= 'none' then
        right = right .. ', ' .. ToneMapping.textOf(ToneMapping.gradingItems, self.right.grading)
    end
    self:setLabels(ToneMapping.textOf(ToneMapping.curves, self.left.curve), right)
end

function ToneMapping:pickCurve(camera, side, curve)
    Stage3D.changePost(camera, {toneMapping = curve})
    side.curve = curve
    self:showLabels()
end

function ToneMapping:pickLook(look)
    self.agxLook = look
    Stage3D.changePost(self:eye(), {agxLook = look})
    Stage3D.changePost(self.before, {agxLook = look})
end

-- Takes the grading of the item the stepper names, or none, on the right side alone.
function ToneMapping:grade(id)
    local eye = self:eye()
    local post = eye.post
    post.grading = ToneMapping.gradings[id]
    eye.post = post
    self.right.grading = id
    self:showLabels()
end

function ToneMapping:expose(stops)
    self.stops = stops
    self:eye().exposure = 2 ^ stops
    self.before.exposure = 2 ^ stops
end

function ToneMapping:automate(on)
    local automatic = on and {speedUp = 2, speedDown = 2} or nil
    self:eye().autoExposure = automatic
    self.before.autoExposure = automatic
end

-- The sun shines from its handle toward the middle of the scene.
function ToneMapping:moveSun(point)
    self.sunPoint = point
    self.orbit.panes[1].sun.direction = (ToneMapping.center - point):normalized()
end

-- The card follows the curve, the look, the exposure and the grading of the right side, written again only when a value it shows changes.
function ToneMapping:showCode()
    local eye = self:eye()
    local post = string.format("toneMapping = '%s', agxLook = '%s'", self.right.curve, self.agxLook)
    if self.right.grading ~= 'none' then
        post = post .. ', grading = ' .. ToneMapping.gradingCode[self.right.grading]
    end
    local lines = {
        "graphics3d.addToneMapping('soft', assets.shader('shaders/soft-tone.shader'), {owner = self})",
        'camera.post = {' .. post .. '}',
        string.format('camera.exposure = %.2f', eye.exposure),
        string.format('camera.autoExposure = %s', eye.autoExposure and '{speedUp = 2, speedDown = 2}' or 'nil'),
    }
    local source = table.concat(lines, '\n')
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function ToneMapping:update(dt)
    ToneMapping.super.update(self, dt)
    self:showCode()
    local eye = self:eye()
    self:status(string.format('Left %s, right %s, AgX look %s, exposure %+.2f stops, %s', self.left.curve, self.right.curve, self.agxLook, self.stops, eye.autoExposure and 'automatic' or 'manual'))
end

return ToneMapping
