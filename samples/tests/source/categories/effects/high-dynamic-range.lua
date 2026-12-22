-- High dynamic range: a world canvas with lighting and bloom whose `highDynamicRange` keeps its images in half floats, so three neon signs that glow with an emission of 1, 3 and 8, a sun of a Radiance `.hdr` image whose core is 16 times white and a lamp at the cursor bloom by how bright they are, while the same canvas in 8 bits blooms them all alike, and whose `toneMapping` and `exposure` take that light to the screen through the curves of 3D.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local lighting2d = require('haylen.lighting2d')
local ui = require('haylen.ui')

local ParticleTest = require('categories.particles-2d.particle-test')

local HighDynamicRange = haylen.class('HighDynamicRange', ParticleTest)

HighDynamicRange.code = [[
local sun = assets.texture('effects/hdr-sun.hdr', {filter = 'linear'})  -- Linear light up to 16.
graphics2d.beginWorld(camera, {ambientLight = '#FF181C2C', highDynamicRange = graphics2d.hdrLighting(),
    toneMapping = 'agx', exposure = 1, postProcess = {bloomStrength = 0.6, bloomThreshold = 1, bloomRadius = 28}})
graphics2d.drawShape({320, -40, 240, 80}, {radius = 40, color = '#00000000', borderWidth = 10, borderColor = '#FFFF4FA8', emission = 8})
graphics2d.draw(sun, 600, -330, {width = 320, height = 320, unshaded = true})]]

HighDynamicRange.ambientLight = '#FF181C2C'
HighDynamicRange.floor = 300
HighDynamicRange.toneMappings = {
    {id = 'none', text = 'None, clipped at 1'},
    {id = 'agx', text = 'AgX'},
    {id = 'aces', text = 'ACES'},
    {id = 'reinhard', text = 'Reinhard'},
    {id = 'cineon', text = 'Cineon'},
    {id = 'neutral', text = 'Neutral'},
}
HighDynamicRange.signs = {
    {x = -560, emission = 1, color = '#FF4FD8FF', text = 'Emission 1'},
    {x = -120, emission = 3, color = '#FF9CFF6A', text = 'Emission 3'},
    {x = 320, emission = 8, color = '#FFFF4FA8', text = 'Emission 8'},
}

function HighDynamicRange:init(entry)
    HighDynamicRange.super.init(self, entry)
    self.sun = assets.texture('effects/hdr-sun.hdr', {filter = 'linear'})
    self.supported = graphics2d.hdrLighting()
    self.highDynamicRange = self.supported
    self.post = {bloomStrength = 0.6, bloomThreshold = 1, bloomRadius = 28}
    self.toneMapping = 'agx'
    self.exposure = 1
    self.lamp = lighting2d.newLight({radius = 320, color = '#FFFFD8A0', intensity = 3})
end

function HighDynamicRange:enter()
    local hint = 'The lamp follows the cursor. Switch the half floats off to see every bright color bloom like white, and pick a tone mapping to roll the sun off into white.'
    if not self.supported then
        hint = 'This graphics API does not render, blend and filter half floats, so the canvas keeps 8 bits and every bright color blooms like white.'
    end
    self:frame{
        hint = hint,
        code = HighDynamicRange.code,
        cursor = true,
        controls = {
            ui.toggle{id = 'range', text = 'Half floats in the canvas', checked = self.highDynamicRange, enabled = self.supported, onChange = function(event) self.highDynamicRange = event.checked end},
            ui.formField{label = 'Tone mapping', ui.combo{id = 'toneMapping', items = HighDynamicRange.toneMappings, selected = self.toneMapping, onChange = function(event) self.toneMapping = event.value end}},
            ui.formField{label = 'Exposure', ui.slider{id = 'exposure', min = 0.25, max = 4, value = self.exposure, showValue = true, onChange = function(event) self.exposure = event.value end}},
            ui.formField{label = 'Bloom strength', ui.slider{id = 'strength', min = 0, max = 1.5, value = self.post.bloomStrength, showValue = true, onChange = function(event) self.post.bloomStrength = event.value end}},
            ui.formField{label = 'Bloom threshold', ui.slider{id = 'threshold', min = 0.5, max = 4, value = self.post.bloomThreshold, showValue = true, onChange = function(event) self.post.bloomThreshold = event.value end}},
            ui.formField{label = 'Lamp intensity', ui.slider{id = 'intensity', min = 0, max = 8, value = self.lamp.intensity, showValue = true, onChange = function(event) self.lamp.intensity = event.value end}},
        },
    }
end

function HighDynamicRange:update(dt)
    HighDynamicRange.super.update(self, dt)
    self.lamp.x, self.lamp.y = self.cursorX, self.cursorY
    local range = self.highDynamicRange and 'half floats, so the brightest sign blooms eight times as strongly as the first' or '8 bits, so every color stops at 1 before the bloom'
    self:report('The canvas keeps its images in %s, and the tone mapping %s takes its light to the screen.', range, self.toneMapping)
end

function HighDynamicRange:render()
    if not self.area then
        return
    end
    graphics2d.beginWorld(self.camera, {ambientLight = HighDynamicRange.ambientLight, postProcess = self.post, highDynamicRange = self.highDynamicRange, toneMapping = self.toneMapping, exposure = self.exposure})
    self:draw(self.area)
end

function HighDynamicRange:draw(area)
    ParticleTest.backdrop({0.04, 0.05, 0.12}, {0.12, 0.09, 0.18})
    ParticleTest.paveFloor('stone', HighDynamicRange.floor, 160, '#FF8088A0')
    graphics2d.draw(self.sun, 600, -330, {width = 320, height = 320, unshaded = true, layer = -6})
    for _, sign in ipairs(HighDynamicRange.signs) do
        graphics2d.drawShape({sign.x, -40, 240, 80}, {radius = 40, color = '#00000000', borderWidth = 10, borderColor = sign.color, emission = sign.emission, layer = 1})
        graphics2d.drawRect({sign.x + 114, 40, 12, HighDynamicRange.floor - 40}, '#FF2A2E44', {layer = 0})
        ParticleTest.label(sign.text, sign.x + 120, 90)
    end
    graphics2d.drawCircle(self.lamp.x, self.lamp.y, 22, '#FFFFE8B0', {unshaded = true, layer = 2})
    graphics2d.drawLight(self.lamp)
end

return HighDynamicRange
