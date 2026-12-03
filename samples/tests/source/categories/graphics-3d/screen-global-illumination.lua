-- Global illumination of the screen: a white room with a red wall and a green wall lit by a spot light on its floor, whose walls and floor take the colored light that the lit surfaces bounce onto them through the global illumination of the screen on the modern tier, or keep the light of the sky alone without it and on the portable tier.
local debugging = require('haylen.debug')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local ScreenGlobalIllumination = haylen.class('ScreenGlobalIllumination', Test)

local kModes = {{id = 'on', text = 'Bounced light on'}, {id = 'off', text = 'Bounced light off'}}
local kDistances = {{id = '1', text = 'Distance 1 m'}, {id = '2', text = 'Distance 2 m'}, {id = '4', text = 'Distance 4 m'}}

local kCode = [[
local bounce = graphics3d.newScreenGlobalIllumination({distance = 2})
graphics3d.addEffect('roomBounce', bounce, {owner = self})
camera.effects = {'ambientOcclusion', 'roomBounce'}
print(bounce:support().state, graphics3d.tier())]]

function ScreenGlobalIllumination:enter()
    self.world = graphics3d.newRenderWorld()
    local white = graphics3d.newMaterial({baseColor = {r = 0.85, g = 0.85, b = 0.82, a = 1}, roughness = 0.9})
    local red = graphics3d.newMaterial({baseColor = {r = 0.85, g = 0.15, b = 0.12, a = 1}, roughness = 0.9})
    local green = graphics3d.newMaterial({baseColor = {r = 0.15, g = 0.7, b = 0.25, a = 1}, roughness = 0.9})
    local wall = shapes.floor(4)
    self.world:add({mesh = wall, materials = {white}})
    self.world:add({mesh = wall, materials = {white}, transform = m.compose({0, 2, -2}, m.fromAxisAngle(m.right(), math.pi / 2))})
    self.world:add({mesh = wall, materials = {red}, transform = m.compose({-2, 2, 0}, m.fromAxisAngle(m.forward(), math.pi / 2))})
    self.world:add({mesh = wall, materials = {green}, transform = m.compose({2, 2, 0}, m.fromAxisAngle(m.forward(), -math.pi / 2))})
    self.world:add({mesh = shapes.box(0.8), materials = {white}, transform = m.compose({0.4, 0.4, -0.6}, m.fromAxisAngle(m.up(), 0.4))})
    self.world:addLight({type = 'ambient', intensity = 0.05})
    self.world:addLight({type = 'spot', intensity = 120, position = m.vec3(0, 3.6, 0.6), direction = m.vec3(-0.35, -1, -0.1), range = 8, outerConeAngle = 0.7, innerConeAngle = 0.4, castsShadows = true})
    self.bounce = graphics3d.newScreenGlobalIllumination({distance = 2})
    graphics3d.addEffect('roomBounce', self.bounce, {owner = self})
    self.eye = graphics3d.newCamera({position = m.vec3(0, 1.8, 5.2), clearColor = Test.stageColor, effects = {'ambientOcclusion', 'roomBounce'}})
    self.eye:lookAt(m.vec3(0, 1.1, -0.5))
    self:frame({
        hint = 'With bounced light the floor near the red wall and the side of the box that faces it turn reddish, the floor near the green wall greenish, and the shadowed corners lighten with the light of the lit floor, while without it they keep the faint light of the sky. On the portable tier the global illumination falls back to the light of the sky, which the status says.',
        code = kCode,
        controls = {
            ui.formField{label = 'Bounced light', ui.stepper{id = 'mode', items = kModes, selected = 'on', onChange = function(event) self.eye.effects = event.value == 'on' and {'ambientOcclusion', 'roomBounce'} or {'ambientOcclusion'} end}},
            ui.formField{label = 'Distance', ui.stepper{id = 'distance', items = kDistances, selected = '2', onChange = function(event) self.bounce.distance = tonumber(event.value) end}},
        },
        focus = 'mode',
    })
end

function ScreenGlobalIllumination:update(dt)
    ScreenGlobalIllumination.super.update(self, dt)
    local rendering = debugging.stats().rendering
    self:status(string.format('Effects %d, passes %d, tier %s, global illumination %s', rendering.effects3D or 0, rendering.passes or 0, graphics3d.tier(), self.bounce:support().state))
end

-- The view covers the play area, whose place on the screen the camera takes as a share of the visible area.
function ScreenGlobalIllumination:render()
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

return ScreenGlobalIllumination
