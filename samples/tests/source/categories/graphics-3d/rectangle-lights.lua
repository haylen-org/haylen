-- Rectangle lights: a glowing panel that swings above a floor of three strips, rough, polished in the middle and in between, and a sphere, whose highlights stretch with the shape of the panel on the polished strip and soften into a broad glow on the rough one, with the panel wide, square or a narrow tube.
local debugging = require('haylen.debug')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local RectangleLights = haylen.class('RectangleLights', Test)

local kShapes = {{id = 'wide', text = 'Wide panel'}, {id = 'square', text = 'Square panel'}, {id = 'tube', text = 'Narrow tube'}}
local kSizes = {wide = m.vec2(2.4, 0.8), square = m.vec2(1.2, 1.2), tube = m.vec2(2.4, 0.12)}

local kCode = [[
local panel = world:addLight({type = 'rectangle', intensity = 30,
    position = m.vec3(0, 2.2, 0), direction = m.vec3(0, -1, 0),
    size = m.vec2(2.4, 0.8), widthAxis = m.vec3(1, 0, 0), range = 12})]]

function RectangleLights:enter()
    self.time = 0
    self.world = graphics3d.newRenderWorld()
    local strip = shapes.floor(2)
    for index, roughness in ipairs({0.9, 0.12, 0.45}) do
        local material = graphics3d.newMaterial({baseColor = {r = 0.42, g = 0.44, b = 0.48, a = 1}, roughness = roughness})
        self.world:add({mesh = strip, materials = {material}, transform = m.compose({(index - 2) * 2, 0, 0}, nil, {1, 1, 3})})
    end
    local copper = graphics3d.newMaterial({baseColor = {r = 0.95, g = 0.64, b = 0.54, a = 1}, metallic = 1, roughness = 0.3})
    self.world:add({mesh = shapes.sphere(0.5), materials = {copper}, transform = m.compose({0, 0.5, -1.2})})
    -- The panel shows as a glowing quad on the side that the light leaves.
    self.glow = graphics3d.newMaterial({model = 'unlit', baseColor = {r = 1, g = 0.95, b = 0.85, a = 1}, doubleSided = true})
    self.quad = self.world:add({mesh = shapes.floor(1), materials = {self.glow}})
    self.world:addLight({type = 'ambient', intensity = 0.15})
    self.panel = self.world:addLight({type = 'rectangle', color = {r = 1, g = 0.95, b = 0.85, a = 1}, intensity = 30, position = m.vec3(0, 2.2, 0), direction = m.vec3(0, -1, 0), size = kSizes.wide, widthAxis = m.vec3(1, 0, 0), range = 12})
    self.eye = graphics3d.newCamera({position = m.vec3(0, 3.2, 6.2), clearColor = Test.stageColor})
    self.eye:lookAt(m.vec3(0, 0.3, 0))
    self:place()
    self:frame({
        hint = 'The polished middle strip mirrors the panel as a soft rectangle that turns with it, the strip on the right blurs it and the rough strip on the left takes a broad glow, while the copper sphere mirrors the panel as a soft bar.',
        code = kCode,
        controls = {
            ui.formField{label = 'Shape', ui.stepper{id = 'shape', items = kShapes, selected = 'wide', onChange = function(event) self.panel.size = kSizes[event.value] self:place() end}},
        },
        focus = 'shape',
    })
end

-- The panel swings slowly around the vertical axis, tilted a little toward the camera, and its glowing quad follows it.
function RectangleLights:place()
    local turn = math.sin(self.time * 0.4) * 0.6
    local tilt = m.fromAxisAngle(m.right(), 0.25)
    local spin = m.fromAxisAngle(m.up(), turn)
    local rotation = spin * tilt
    local direction = rotation:rotate(m.vec3(0, -1, 0))
    local widthAxis = rotation:rotate(m.vec3(1, 0, 0))
    self.panel.direction = direction
    self.panel.widthAxis = widthAxis
    local size = self.panel.size
    -- The quad faces up as a floor does, so it turns over to face along the light.
    local flip = m.fromAxisAngle(m.right(), math.pi)
    self.quad.transform = m.compose(self.panel.position + direction * 0.01, rotation * flip, {size.x, 1, size.y})
end

function RectangleLights:update(dt)
    RectangleLights.super.update(self, dt)
    self.time = self.time + dt
    self:place()
    local rendering = debugging.stats().rendering
    self:status(string.format('Lights %d, draw calls %d', rendering.lights3D or 0, rendering.drawCalls or 0))
end

-- The view covers the play area, whose place on the screen the camera takes as a share of the visible area.
function RectangleLights:render()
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

return RectangleLights
