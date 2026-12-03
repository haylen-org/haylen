-- Reflections of the screen: glowing pillars, turning cubes and spheres standing on a polished dark floor, which mirrors them through the reflections of the screen at three roughnesses, or reflects only the sky without them.
local debugging = require('haylen.debug')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local ScreenReflections = haylen.class('ScreenReflections', Test)

local kModes = {{id = 'on', text = 'Reflections on'}, {id = 'off', text = 'Reflections off'}}
local kRoughness = {{id = '0.05', text = 'Roughness 0.05'}, {id = '0.2', text = 'Roughness 0.2'}, {id = '0.4', text = 'Roughness 0.4'}}

local kCode = [[
local floor = graphics3d.newMaterial({baseColor = {r = 0.08, g = 0.08, b = 0.1, a = 1}, roughness = 0.05})
world:add({mesh = shapes.floor(12), materials = {floor}})
camera.effects = {'ambientOcclusion', 'screenReflections'}
floor.roughness = 0.2]]

function ScreenReflections:enter()
    self.time = 0
    self.world = graphics3d.newRenderWorld()
    self.floor = graphics3d.newMaterial({baseColor = {r = 0.08, g = 0.08, b = 0.1, a = 1}, roughness = 0.05})
    self.world:add({mesh = shapes.floor(12), materials = {self.floor}})
    local colors = {{r = 1, g = 0.35, b = 0.2, a = 1}, {r = 0.3, g = 0.9, b = 0.5, a = 1}, {r = 0.3, g = 0.55, b = 1, a = 1}}
    local pillar = shapes.box(0.3)
    for index, color in ipairs(colors) do
        local glow = graphics3d.newMaterial({model = 'unlit', baseColor = color})
        self.world:add({mesh = pillar, materials = {glow}, transform = m.compose({-1.8 + index * 0.9, 0.9, -1.2}, nil, {1, 6, 1})})
    end
    local cube = shapes.box(0.5)
    local clay = graphics3d.newMaterial({baseColor = {r = 0.85, g = 0.6, b = 0.35, a = 1}, roughness = 0.6})
    self.cubes = {}
    for index = 0, 1 do
        self.cubes[#self.cubes + 1] = self.world:add({mesh = cube, materials = {clay}, transform = m.compose({-1 + index * 2, 0.25, 0.4})})
    end
    local stone = graphics3d.newMaterial({baseColor = {r = 0.9, g = 0.9, b = 0.92, a = 1}, roughness = 0.3})
    self.world:add({mesh = shapes.sphere(0.35), materials = {stone}, transform = m.compose({0, 0.35, 0.9})})
    self.world:addLight({type = 'hemisphere', color = {r = 0.55, g = 0.65, b = 0.9, a = 1}, groundColor = {r = 0.2, g = 0.18, b = 0.16, a = 1}, intensity = 0.5})
    self.world:addLight({type = 'directional', color = {r = 1, g = 0.95, b = 0.85, a = 1}, intensity = 1.5, direction = m.vec3(0.5, -1, -0.8)})
    self.eye = graphics3d.newCamera({position = m.vec3(0.4, 1.6, 4.6), clearColor = Test.stageColor, effects = {'ambientOcclusion', 'screenReflections'}})
    self.eye:lookAt(m.vec3(0, 0.4, -0.4))
    self:frame({
        hint = 'With reflections the polished floor mirrors the glowing pillars, the turning cubes and the ball in their colors, upside down below them, fading toward the edges of the view, while without them it reflects only the dim sky. A rougher floor blurs the reflections, and the reflections follow the cubes as they turn without a trail.',
        code = kCode,
        controls = {
            ui.formField{label = 'Reflections', ui.stepper{id = 'mode', items = kModes, selected = 'on', onChange = function(event) self.eye.effects = event.value == 'on' and {'ambientOcclusion', 'screenReflections'} or {'ambientOcclusion'} end}},
            ui.formField{label = 'Floor', ui.stepper{id = 'roughness', items = kRoughness, selected = '0.05', onChange = function(event) self.floor.roughness = tonumber(event.value) end}},
        },
        focus = 'mode',
    })
end

function ScreenReflections:update(dt)
    ScreenReflections.super.update(self, dt)
    self.time = self.time + dt
    for index, cube in ipairs(self.cubes) do
        cube.transform = m.compose({-1 + (index - 1) * 2, 0.25, 0.4}, m.fromAxisAngle(m.up(), self.time * (index == 1 and 0.6 or -0.4)))
    end
    local rendering = debugging.stats().rendering
    self:status(string.format('Effects %d, passes %d, tier %s', rendering.effects3D or 0, rendering.passes or 0, graphics3d.tier()))
end

-- The view covers the play area, whose place on the screen the camera takes as a share of the visible area.
function ScreenReflections:render()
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

return ScreenReflections
