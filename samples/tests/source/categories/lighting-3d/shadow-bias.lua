-- Shadow bias: a slanted roof on a post, a crate and a thin plank on the plinth under a sun that the person drags low across the sky, with the depth bias and the normal bias of the shadows of the sun to set. Without bias the lit faces fill with the stripes of shadow acne, most on the slanted roof, and with too much the shadows come loose from what casts them, most under the thin plank, while the defaults keep both away. The code card shows the biases on screen.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local Test = require('harness.test')

local ShadowBias = haylen.class('ShadowBias', Stage3D)

ShadowBias.yaw = math.rad(-30)
ShadowBias.pitch = math.rad(30)

-- The box of the scene that the camera frames, which holds the sun as it starts.
ShadowBias.bounds = m.box3d({-2.4, 0, -1.6}, {2.4, 1.9, 1.6})

-- The middle of the scene that the sun shines on, how far its handle stands from it and the direction the sun shines along at the start.
ShadowBias.center = m.vec3(0, 0.5, 0)
ShadowBias.sunReach = 2.6
ShadowBias.sunStart = m.vec3(-0.8, -0.45, -0.5)

-- The biases of the sun as the engine sets them, which the button brings back.
ShadowBias.defaultBias = 1
ShadowBias.defaultNormalBias = 1

ShadowBias.code = [[
sun.castsShadows = true
sun.shadowBias = 1
sun.shadowNormalBias = 1]]

function ShadowBias:enter()
    self:look({bounds = ShadowBias.bounds, yaw = ShadowBias.yaw, pitch = ShadowBias.pitch})
    self:ground()
    local world = self:renderWorld()
    local primitives = graphics3d.primitives

    local roof = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(1.8, 0.06, 1.3), radius = 0.02, segments = 2}))
    world:add({mesh = roof, materials = {self:material('bad')}, transform = m.compose({-1.1, 1.3, 0}, m.fromAxisAngle(m.forward(), math.rad(22)))})
    local post = graphics3d.newMesh(primitives.cylinder({topRadius = 0.05, bottomRadius = 0.05, height = 1.25, radialSegments = 20}))
    world:add({mesh = post, materials = {self:material('wood')}, transform = m.compose({-1.1, 0.625, 0})})
    world:add({mesh = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(0.6, 0.6, 0.6), radius = 0.03, segments = 3})), materials = {self:material('wood')}, transform = m.compose({0.9, 0.3, -0.6}, m.fromAxisAngle(m.up(), 0.4))})
    world:add({mesh = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(1.2, 0.04, 0.3), radius = 0.015, segments = 2})), materials = {self:material('body')}, transform = m.compose({1, 0.02, 0.8}, m.fromAxisAngle(m.up(), -0.3))})
    self:label({text = 'Slanted roof', at = m.vec3(-1.1, 1.65, 0)})
    self:label({text = 'Thin plank', at = m.vec3(1, 0.04, 0.8)})

    -- The sun casts one cascade over a short distance, so each texel of its shadow map is small and the bias alone tells the shadows apart.
    local rig = self:rig()
    self.sun = rig.sun
    self.sun.castsShadows = true
    self.sun.shadowCascades = 1
    self.sun.shadowDistance = 8
    self.sun.shadowFilter = 'pcf'
    self:moveSun(ShadowBias.center - ShadowBias.sunStart:normalized() * ShadowBias.sunReach)

    self:addHandle({id = 'sun', text = 'Sun', plane = 'sky', center = ShadowBias.center, color = Test.warm, get = function() return self.sunPoint end, set = function(point) self:moveSun(point) end})
    self:frame({
        hint = 'Set both biases to 0 and the lit faces fill with stripes, worst on the slanted roof where the sun grazes it. Raise them far and the shadows come loose from what casts them, so the plank seems to float. A lower sun grazes more faces and needs more bias, which the normal bias gives where a face turns from the light.',
        controls = {
            ui.formField{label = 'Depth bias in texels', ui.slider{id = 'bias', min = 0, max = 10, step = 0.25, value = ShadowBias.defaultBias, showValue = true, onChange = function(event) self:bias('shadowBias', event.value) end}},
            ui.formField{label = 'Normal bias', ui.slider{id = 'normalBias', min = 0, max = 8, step = 0.25, value = ShadowBias.defaultNormalBias, showValue = true, onChange = function(event) self:bias('shadowNormalBias', event.value) end}},
            ui.button{id = 'defaults', text = 'Defaults', onClick = function() self:defaults() end},
        },
    })
end

-- The sun shines from its handle toward the middle of the scene.
function ShadowBias:moveSun(point)
    self.sunPoint = point
    self.sun.direction = (ShadowBias.center - point):normalized()
end

-- Sets one bias of the sun and writes the card.
function ShadowBias:bias(key, value)
    self.sun[key] = value
    self:setCode(string.format('sun.castsShadows = true\nsun.shadowBias = %.2f\nsun.shadowNormalBias = %.2f', self.sun.shadowBias, self.sun.shadowNormalBias))
end

-- Brings both biases back to the values the engine starts a light with.
function ShadowBias:defaults()
    self:set('bias', {value = ShadowBias.defaultBias})
    self:set('normalBias', {value = ShadowBias.defaultNormalBias})
    self:bias('shadowBias', ShadowBias.defaultBias)
    self:bias('shadowNormalBias', ShadowBias.defaultNormalBias)
end

function ShadowBias:update(dt)
    ShadowBias.super.update(self, dt)
    local elevation = math.deg(math.asin(-self.sun.direction.y))
    self:status(string.format('Sun %.0f degrees above the horizon, depth bias %.2f texels, normal bias %.2f', elevation, self.sun.shadowBias, self.sun.shadowNormalBias))
end

return ShadowBias
