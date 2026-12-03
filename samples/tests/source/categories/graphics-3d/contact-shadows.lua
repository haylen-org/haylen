-- Contact shadows: blocks, a ball and thin posts standing on a floor under a low sun, whose shadow maps miss where the objects meet the floor, and whose contact shadows ground each object with a short shadow on the side away from the sun, at three lengths, with the shadow maps on or off.
local debugging = require('haylen.debug')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local ContactShadows = haylen.class('ContactShadows', Test)

local kModes = {{id = 'on', text = 'Contact shadows on'}, {id = 'off', text = 'Contact shadows off'}}
local kLengths = {{id = '0.1', text = 'Length 0.1 m'}, {id = '0.25', text = 'Length 0.25 m'}, {id = '0.5', text = 'Length 0.5 m'}}
local kMaps = {{id = 'on', text = 'Shadow maps on'}, {id = 'off', text = 'Shadow maps off'}}

local kCode = [[
local sun = world:addLight({type = 'directional', intensity = 3, direction = m.vec3(-1, -0.35, -0.4), castsShadows = true, contactShadows = true})
local contact = graphics3d.newContactShadows({length = 0.25})
graphics3d.addEffect('groundContact', contact, {owner = self})
camera.effects = {'ambientOcclusion', 'groundContact'}]]

function ContactShadows:enter()
    self.world = graphics3d.newRenderWorld()
    local ground = graphics3d.newMaterial({baseColor = {r = 0.72, g = 0.7, b = 0.64, a = 1}, roughness = 0.9})
    local clay = graphics3d.newMaterial({baseColor = {r = 0.8, g = 0.48, b = 0.32, a = 1}, roughness = 0.8})
    local stone = graphics3d.newMaterial({baseColor = {r = 0.52, g = 0.6, b = 0.7, a = 1}, roughness = 0.6})
    self.world:add({mesh = shapes.floor(10), materials = {ground}})
    local block = shapes.box(0.5)
    for index = 0, 2 do
        self.world:add({mesh = block, materials = {clay}, transform = m.compose({-1.4 + index * 1.1, 0.25, -0.6 + index * 0.4}, m.fromAxisAngle(m.up(), index * 0.5))})
    end
    self.world:add({mesh = shapes.sphere(0.3), materials = {stone}, transform = m.compose({0.9, 0.3, 0.9})})
    local post = shapes.box(0.12)
    for index = 0, 3 do
        self.world:add({mesh = post, materials = {stone}, transform = m.compose({-1.2 + index * 0.55, 0.6, 1.2}, nil, {1, 10, 1})})
    end
    self.world:addLight({type = 'hemisphere', color = {r = 0.7, g = 0.8, b = 1, a = 1}, groundColor = {r = 0.4, g = 0.35, b = 0.3, a = 1}, intensity = 0.7})
    self.sun = self.world:addLight({type = 'directional', color = {r = 1, g = 0.93, b = 0.82, a = 1}, intensity = 3, direction = m.vec3(-1, -0.35, -0.4), castsShadows = true, contactShadows = true})
    self.contact = graphics3d.newContactShadows({length = 0.25})
    graphics3d.addEffect('groundContact', self.contact, {owner = self})
    self.eye = graphics3d.newCamera({position = m.vec3(2.6, 2.4, 4.4), clearColor = Test.stageColor, effects = {'ambientOcclusion', 'groundContact'}})
    self.eye:lookAt(m.vec3(-0.2, 0.2, 0.2))
    self:frame({
        hint = 'With contact shadows each block, the ball and every post sit on the floor with a short dark shadow where they meet it on the side away from the sun, which the shadow maps alone draw thin or not at all. A longer ray reaches farther from each object, and without shadow maps only the contact shadows ground the objects.',
        code = kCode,
        controls = {
            ui.formField{label = 'Contact', ui.stepper{id = 'mode', items = kModes, selected = 'on', onChange = function(event) self.eye.effects = event.value == 'on' and {'ambientOcclusion', 'groundContact'} or {'ambientOcclusion'} end}},
            ui.formField{label = 'Length', ui.stepper{id = 'length', items = kLengths, selected = '0.25', onChange = function(event) self.contact.length = tonumber(event.value) end}},
            ui.formField{label = 'Shadow maps', ui.stepper{id = 'maps', items = kMaps, selected = 'on', onChange = function(event) self.sun.castsShadows = event.value == 'on' end}},
        },
        focus = 'mode',
    })
end

function ContactShadows:update(dt)
    ContactShadows.super.update(self, dt)
    local rendering = debugging.stats().rendering
    self:status(string.format('Effects %d, passes %d, tier %s', rendering.effects3D or 0, rendering.passes or 0, graphics3d.tier()))
end

-- The view covers the play area, whose place on the screen the camera takes as a share of the visible area.
function ContactShadows:render()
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

return ContactShadows
