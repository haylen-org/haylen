-- First-person view: a tool held in front of a camera that walks up to a wall and back, drawn by a second camera with a field of view of its own that clears only the depth, so the tool never sinks into the wall, or drawn with the world, where it sinks into the wall as the camera comes close.
local debugging = require('haylen.debug')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local FirstPerson = haylen.class('FirstPerson', Test)

local kWorldLayer = 1
local kHeldLayer = 2
local kModes = {{id = 'apart', text = 'Own view'}, {id = 'world', text = 'With the world'}}

local kCode = [[
local tool = world:add({mesh = blade, materials = {steel}, layers = 2})
local held = graphics3d.newCamera({fieldOfView = 0.8, clear = 'depth', layers = 2})
tool.transform = eye.worldMatrix * m.compose({0.22, -0.18, -0.45})
graphics3d.render(world, eye)
graphics3d.render(world, held, {order = 1})]]

function FirstPerson:enter()
    self.time = 0
    self.world = graphics3d.newRenderWorld()
    local floor = graphics3d.newMaterial({baseColor = {r = 0.62, g = 0.6, b = 0.56, a = 1}, roughness = 0.9})
    local brick = graphics3d.newMaterial({baseColor = {r = 0.72, g = 0.42, b = 0.3, a = 1}, roughness = 0.8})
    local steel = graphics3d.newMaterial({baseColor = {r = 0.8, g = 0.82, b = 0.86, a = 1}, metallic = 1, roughness = 0.35})
    local grip = graphics3d.newMaterial({baseColor = {r = 0.25, g = 0.18, b = 0.14, a = 1}, roughness = 0.7})
    local box = shapes.box(1)
    self.world:add({mesh = shapes.floor(20), materials = {floor}, layers = kWorldLayer})
    self.world:add({mesh = box, materials = {brick}, transform = m.compose({0, 1.5, -3}, nil, {6, 3, 0.4}), layers = kWorldLayer})
    self.world:add({mesh = box, materials = {brick}, transform = m.compose({-2.5, 1.5, 0}, nil, {0.4, 3, 6}), layers = kWorldLayer})
    -- The tool is a blade on a grip, placed in front of the camera every frame.
    self.blade = self.world:add({mesh = box, materials = {steel}, layers = kHeldLayer})
    self.grip = self.world:add({mesh = box, materials = {grip}, layers = kHeldLayer})
    self.world:addLight({type = 'hemisphere', color = {r = 0.55, g = 0.7, b = 1, a = 1}, groundColor = {r = 0.35, g = 0.28, b = 0.2, a = 1}, intensity = 0.8})
    self.world:addLight({type = 'directional', color = {r = 1, g = 0.96, b = 0.88, a = 1}, intensity = 3, direction = m.vec3(-1, -2, -1.5)})
    self.eye = graphics3d.newCamera({position = m.vec3(0, 1.6, 2), fieldOfView = 1.2, clearColor = Test.stageColor, layers = kWorldLayer})
    self.held = graphics3d.newCamera({fieldOfView = 0.8, nearPlane = 0.05, farPlane = 5, clear = 'depth', layers = kHeldLayer})
    self:place()
    self:frame({
        hint = 'In its own view the tool keeps its shape and stays in front of the wall when the camera comes close, while with the world it sinks into the wall.',
        code = kCode,
        controls = {
            ui.formField{label = 'Tool', ui.stepper{id = 'mode', items = kModes, selected = 'apart', onChange = function(event) self:show(event.value) end}},
        },
        focus = 'mode',
    })
end

-- Draws the tool with its own camera, or with the world through the camera of the world.
function FirstPerson:show(mode)
    local layer = mode == 'apart' and kHeldLayer or kWorldLayer
    self.blade.layers = layer
    self.grip.layers = layer
end

-- The camera walks toward the wall and back, and the tool follows it.
function FirstPerson:place()
    local reach = 0.5 + 0.5 * math.cos(self.time * 0.6)
    self.eye.position = m.vec3(0, 1.6, -2.55 + reach * 4)
    self.eye:lookAt(m.vec3(0.3, 1.5, -3))
    self.held.position = self.eye.position
    self.held.rotation = self.eye.rotation
    local placement = self.eye.worldMatrix
    self.blade.transform = placement * m.compose({0.22, -0.16, -0.5}, nil, {0.05, 0.05, 0.5})
    self.grip.transform = placement * m.compose({0.22, -0.18, -0.2}, nil, {0.07, 0.09, 0.16})
end

function FirstPerson:update(dt)
    FirstPerson.super.update(self, dt)
    self.time = self.time + dt
    self:place()
    local rendering = debugging.stats().rendering
    self:status(string.format('Views %d, draw calls %d', rendering.views3D or 0, rendering.drawCalls or 0))
end

-- Both views cover the play area, whose place on the screen the cameras take as a share of the visible area, and the view of the tool draws over the view of the world.
function FirstPerson:render()
    graphics2d.beginScreen({order = -1})
    local visible = viewport.visibleRect()
    graphics2d.drawRect(visible, ui.themeColor('background'))
    local stage = self.stage
    if not stage then
        return
    end
    local area = {x = (stage.x - visible.x) / visible.width, y = (stage.y - visible.y) / visible.height, width = stage.width / visible.width, height = stage.height / visible.height}
    self.eye.viewport = area
    self.held.viewport = area
    graphics3d.render(self.world, self.eye)
    graphics3d.render(self.world, self.held, {order = 1})
end

return FirstPerson
