-- Bloom and glow: neon tubes, glowing panels from 2 to 40 times white, a polished ball and a glowing orb at night, whose bright light spreads a glow around itself through a bloom of the camera. The person turns the bloom on and off, sets the intensity, the threshold and the levels that spread it, which the post chain of the camera gives the bloom as its settings, drags the orb across the floor and sets how bright it glows. The code card shows the calls with the values on screen.
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local Bloom = haylen.class('Bloom', Stage3D)

Bloom.yaw = math.rad(-15)
Bloom.pitch = math.rad(18)

-- How bright each panel glows, in times white, the height the orb floats at and the part of the floor it stays over.
Bloom.strengths = {2, 6, 15, 40}
Bloom.orbHeight = 0.5
Bloom.orbBox = m.box3d({-3.5, Bloom.orbHeight, -1}, {3.5, Bloom.orbHeight, 2.5})

-- The box of a glowing panel around its middle, which its label stays off.
Bloom.panelBox = m.box3d({-0.35, -0.35, -0.03}, {0.35, 0.35, 0.03})

-- The color of the orb, which its light shares.
Bloom.orbColor = {r = 0.55, g = 1, b = 0.7, a = 1}

Bloom.code = [[
local glow = graphics3d.newBloom()
graphics3d.addPostEffect('glow', glow, {owner = self})
camera.post = {effects = {'glow'}, glow = {intensity = 0.04, threshold = 0.00, levels = 6}}
orb.emissiveStrength = 20]]

function Bloom:enter()
    self:look({bounds = m.box3d({-2.6, 0, -1.4}, {2.6, 2.1, 1.8}), yaw = Bloom.yaw, pitch = Bloom.pitch})
    self.time = 0
    local world = self:renderWorld()
    local pane = self.orbit.panes[1]
    local ground = graphics3d.newMaterial({baseColor = {r = 0.08, g = 0.08, b = 0.1, a = 1}, roughness = 0.35})
    local chrome = graphics3d.newMaterial({baseColor = {r = 0.9, g = 0.9, b = 0.92, a = 1}, metallic = 1, roughness = 0.15})
    world:add({mesh = shapes.floor(12), materials = {ground}})
    world:add({mesh = shapes.sphere(0.45), materials = {chrome}, transform = m.compose({0.9, 0.45, 0.6})})
    local panel = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(1, 1, 1), radius = 0.04, segments = 3}))
    self.panels = {}
    for index, strength in ipairs(Bloom.strengths) do
        local glow = graphics3d.newMaterial({baseColor = {r = 0, g = 0, b = 0, a = 1}, emissiveColor = {r = 1, g = 0.85, b = 0.6, a = 1}, emissiveStrength = strength})
        self.panels[index] = m.vec3(-2.6 + index * 1.05, 1.6, -1.2)
        world:add({mesh = panel, materials = {glow}, transform = m.compose(self.panels[index], nil, {0.7, 0.7, 0.05})})
        self:label({text = string.format('Strength %d', strength), at = self.panels[index], box = Bloom.panelBox, side = 'below'})
    end
    local pink = graphics3d.newMaterial({baseColor = {r = 0, g = 0, b = 0, a = 1}, emissiveColor = {r = 1, g = 0.2, b = 0.6, a = 1}, emissiveStrength = 12})
    local cyan = graphics3d.newMaterial({baseColor = {r = 0, g = 0, b = 0, a = 1}, emissiveColor = {r = 0.2, g = 0.85, b = 1, a = 1}, emissiveStrength = 12})
    self.tubes = {world:add({mesh = panel, materials = {pink}}), world:add({mesh = panel, materials = {cyan}})}
    world:addLight({type = 'point', color = {r = 1, g = 0.3, b = 0.7, a = 1}, intensity = 6, position = m.vec3(-0.8, 0.6, 0.6), range = 6})

    self.orbMaterial = graphics3d.newMaterial({baseColor = {r = 0, g = 0, b = 0, a = 1}, emissiveColor = Bloom.orbColor, emissiveStrength = 20})
    self.orbPoint = m.vec3(-1.6, Bloom.orbHeight, 1.2)
    self.orb = world:add({mesh = shapes.sphere(0.18), materials = {self.orbMaterial}, castsShadows = false})
    self.orbLight = world:addLight({type = 'point', color = Bloom.orbColor, intensity = 4, range = 4})

    -- The night keeps a faint moon and a dark sky, so only what glows stands out.
    pane.sky.color = {r = 0.12, g = 0.14, b = 0.22, a = 1}
    pane.sky.groundColor = {r = 0.04, g = 0.03, b = 0.05, a = 1}
    pane.sky.intensity = 0.6
    pane.sun.color = {r = 0.6, g = 0.7, b = 1, a = 1}
    pane.sun.intensity = 0.15
    local eye = self:eye()
    eye.clear = 'color'
    eye.clearColor = {r = 0.01, g = 0.01, b = 0.02, a = 1}
    eye.antialiasing = 'temporal'
    self.glow = graphics3d.newBloom()
    graphics3d.addPostEffect('glow', self.glow, {owner = self})
    self.blooming = true
    self.settings = {intensity = self.glow.intensity, threshold = self.glow.threshold, levels = self.glow.levels}
    self:applyPost()

    self:addHandle({id = 'orb', text = 'Orb', box = Bloom.orbBox, color = Test.green, get = function() return self.orbPoint end, set = function(point) self.orbPoint = point end})
    self:frame({
        hint = 'The panels glow more the brighter they are: the one at twice white barely glows with the physical bloom, which has no threshold, and the one at 40 times white spreads a wide halo. A threshold of 1 keeps everything under white from glowing, so the tubes and the panels glow strongly and the ball only where it mirrors them. More levels spread the glow farther.',
        act = 'Put the orb where you point',
        controls = {
            ui.toggle{id = 'bloom', text = 'Bloom', checked = true, onChange = function(event) self:showBloom(event.checked) end},
            ui.formField{label = 'Intensity', ui.slider{id = 'intensity', min = 0, max = 0.3, value = self.settings.intensity, showValue = true, onChange = function(event) self:setting('intensity', event.value) end}},
            ui.formField{label = 'Threshold', ui.slider{id = 'threshold', min = 0, max = 4, value = self.settings.threshold, showValue = true, onChange = function(event) self:setting('threshold', event.value) end}},
            ui.formField{label = 'Levels', ui.stepper{id = 'levels', min = 1, max = 8, value = self.settings.levels, onChange = function(event) self:setting('levels', event.value) end}},
            ui.formField{label = 'Brightness of the orb', ui.slider{id = 'orb', min = 0, max = 60, step = 1, value = 20, showValue = true, decimals = 0, onChange = function(event) self:brighten(event.value) end}},
        },
    })
end

-- The post chain of the camera names the bloom while it is on and gives it the settings on screen, so the one bloom of the app keeps its own options for every other camera.
function Bloom:applyPost()
    local post = self:eye().post
    post.effects = self.blooming and {'glow'} or {}
    post.glow = self.blooming and {intensity = self.settings.intensity, threshold = self.settings.threshold, levels = self.settings.levels} or nil
    self:eye().post = post
end

function Bloom:showBloom(shown)
    self.blooming = shown
    self:applyPost()
end

function Bloom:setting(key, value)
    self.settings[key] = value
    self:applyPost()
end

-- The orb lights the floor around it by as much as it glows.
function Bloom:brighten(strength)
    self.orbMaterial.emissiveStrength = strength
    self.orbLight.intensity = strength / 5
end

-- A tap or the action button puts the orb over the point of the floor that the ray meets.
function Bloom:act(ray)
    local hit = ray:cast(m.plane3dFromPoint(m.vec3(0, 1, 0), self.orbPoint))
    if hit then
        local box = Bloom.orbBox
        self.orbPoint = m.vec3(m.clamp(hit.point.x, box.min.x, box.max.x), Bloom.orbHeight, m.clamp(hit.point.z, box.min.z, box.max.z))
    end
end

-- The card follows the bloom and the orb on screen, written again only when a value it shows changes.
function Bloom:showCode()
    local settings = self.settings
    local lines = {
        'local glow = graphics3d.newBloom()',
        "graphics3d.addPostEffect('glow', glow, {owner = self})",
        self.blooming and string.format("camera.post = {effects = {'glow'}, glow = {intensity = %.2f, threshold = %.2f, levels = %d}}", settings.intensity, settings.threshold, settings.levels) or 'camera.post = {effects = {}}',
        string.format('orb.emissiveStrength = %d', math.floor(self.orbMaterial.emissiveStrength + 0.5)),
    }
    local source = table.concat(lines, '\n')
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function Bloom:update(dt)
    Bloom.super.update(self, dt)
    self.time = self.time + dt
    local swing = math.sin(self.time * 0.8) * 0.4
    self.tubes[1].transform = m.compose({-0.9, 0.9 + swing * 0.3, 0.2}, m.fromAxisAngle(m.vec3(0, 0, 1), 0.3 + swing), {1.2, 0.06, 0.06})
    self.tubes[2].transform = m.compose({1.6, 1.0, -0.4}, m.fromAxisAngle(m.vec3(0, 0, 1), 1.2 - swing), {1, 0.06, 0.06})
    self.orb.transform = m.compose(self.orbPoint)
    self.orbLight.position = self.orbPoint
    self:showCode()
    local rendering = debugging.stats().rendering
    self:status(string.format('Effects %d, passes %d, orb at %d times white', rendering.effects3D or 0, rendering.passes or 0, math.floor(self.orbMaterial.emissiveStrength + 0.5)))
end

return Bloom
