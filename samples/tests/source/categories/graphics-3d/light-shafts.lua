-- Light shafts: a low sun behind a colonnade under a pergola of beams in a hazy sky, whose light casts rays through the gaps between the pillars and the beams. The person drags the sun across the sky, or taps the sky to put it there, turns the shafts on and off and sets their intensity, the radius of the glow of the open sky around the sun and the length of the way that each pixel gathers it along. The code card shows the calls with the values on screen.
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local LowSun = require('categories.graphics-3d.low-sun')
local shapes = require('categories.graphics-3d.shapes')

local LightShafts = haylen.class('LightShafts', Stage3D)

LightShafts.yaw = math.rad(-10)
LightShafts.pitch = math.rad(4)

-- The middle of the colonnade, which the sun shines toward.
LightShafts.center = m.vec3(0, 2, 0)

LightShafts.code = [[
sun.lightShafts = true
sun.direction = m.vec3(-0.14, -0.06, 0.99)
local shafts = graphics3d.newLightShafts({intensity = 1.00, radius = 0.40, length = 0.80})
graphics3d.addPostEffect('shafts', shafts, {owner = self})
camera.post = {effects = {'shafts'}}]]

function LightShafts:enter()
    self:look({bounds = m.box3d({-5, 0, -2}, {5, 4.4, 2}), yaw = LightShafts.yaw, pitch = LightShafts.pitch})
    local world = self:renderWorld()
    local pane = self.orbit.panes[1]
    local ground = graphics3d.newMaterial({baseColor = {r = 0.34, g = 0.3, b = 0.24, a = 1}, roughness = 0.9})
    local stone = graphics3d.newMaterial({baseColor = {r = 0.52, g = 0.47, b = 0.4, a = 1}, roughness = 0.8})
    local wood = graphics3d.newMaterial({baseColor = {r = 0.36, g = 0.24, b = 0.15, a = 1}, roughness = 0.7})
    world:add({mesh = shapes.floor(400), materials = {ground}})
    local block = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(1, 1, 1), radius = 0.04, segments = 3}))
    for index = -4, 4 do
        world:add({mesh = block, materials = {stone}, transform = m.compose({index * 1.1, 2, -1.5}, nil, {0.45, 4, 0.45})})
    end
    for index = -3, 3 do
        world:add({mesh = block, materials = {wood}, transform = m.compose({0, 4.15, index * 0.55}, nil, {10, 0.18, 0.22})})
    end
    pane.sky.color = {r = 0.55, g = 0.6, b = 0.7, a = 1}
    pane.sky.groundColor = {r = 0.25, g = 0.2, b = 0.15, a = 1}
    pane.sky.intensity = 0.5
    pane.sun.color = {r = 1, g = 0.82, b = 0.6, a = 1}
    pane.sun.lightShafts = true
    self.sun = LowSun(pane.sun, LightShafts.center, m.vec3(-0.14, -0.06, 0.99))

    self.shafts = graphics3d.newLightShafts({radius = 0.4})
    graphics3d.addPostEffect('shafts', self.shafts, {owner = self})
    local eye = self:eye()
    eye.clear = 'color'
    eye.clearColor = {r = 0.62, g = 0.6, b = 0.56, a = 1}
    eye.antialiasing = 'temporal'
    Stage3D.changePost(self:eye(), {effects = {'shafts'}})

    self:addHandle({id = 'sun', text = 'Sun', plane = 'sky', center = LightShafts.center, color = Test.warm, get = function() return self.sun:getPoint() end, set = function(point) self.sun:move(point) end})
    self:frame({
        hint = 'Rays of the sun fan out through every gap between the pillars and the beams and move with the sun. A wider radius lights more of the sky around the sun, so the rays grow wider and brighter, and a shorter length ends them closer to the sun.',
        act = 'Put the sun where you point',
        controls = {
            ui.toggle{id = 'shafts', text = 'Light shafts', checked = true, onChange = function(event) Stage3D.changePost(self:eye(), {effects = event.checked and {'shafts'} or {}}) end},
            ui.formField{label = 'Intensity', ui.slider{id = 'intensity', min = 0, max = 3, value = self.shafts.intensity, showValue = true, onChange = function(event) self.shafts.intensity = event.value end}},
            ui.formField{label = 'Radius of the glow', ui.slider{id = 'radius', min = 0.05, max = 0.8, value = self.shafts.radius, showValue = true, onChange = function(event) self.shafts.radius = event.value end}},
            ui.formField{label = 'Length', ui.slider{id = 'length', min = 0.1, max = 1, value = self.shafts.length, showValue = true, onChange = function(event) self.shafts.length = event.value end}},
        },
    })
end

function LightShafts:act(ray)
    self.sun:aim(ray)
end

-- The card follows the sun and the shafts on screen, written again only when a value it shows changes.
function LightShafts:showCode()
    local direction = self.sun.light.direction
    local shafts = self.shafts
    local lines = {
        'sun.lightShafts = true',
        string.format('sun.direction = m.vec3(%.2f, %.2f, %.2f)', direction.x, direction.y, direction.z),
        string.format('local shafts = graphics3d.newLightShafts({intensity = %.2f, radius = %.2f, length = %.2f})', shafts.intensity, shafts.radius, shafts.length),
        "graphics3d.addPostEffect('shafts', shafts, {owner = self})",
        #self:eye().post.effects > 0 and "camera.post = {effects = {'shafts'}}" or 'camera.post = {effects = {}}',
    }
    local source = table.concat(lines, '\n')
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function LightShafts:update(dt)
    LightShafts.super.update(self, dt)
    self:showCode()
    local rendering = debugging.stats().rendering
    self:status(string.format('Sun %d degrees high, effects %d, passes %d', self.sun:getElevation(), rendering.effects3D or 0, rendering.passes or 0))
end

return LightShafts
