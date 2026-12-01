-- Stereo view: a row of pillars and a turning box seen with two eyes, laid out side by side, top and bottom, in red and cyan, in alternate columns or in alternate rows, with the eyes swapped or not.
local debugging = require('haylen.debug')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local Stereo = haylen.class('Stereo', Test)

local kLayouts = {
    {id = 'sideBySide', text = 'Side by side'},
    {id = 'topAndBottom', text = 'Top and bottom'},
    {id = 'anaglyph', text = 'Red and cyan'},
    {id = 'parallaxBarrier', text = 'Columns'},
    {id = 'interlacedLines', text = 'Rows'},
}
local kEyes = {{id = 'left', text = 'Left first'}, {id = 'right', text = 'Right first'}}

local kCode = [[
local camera = graphics3d.newCamera({position = m.vec3(0, 1.4, 5)})
camera.stereo = {eyeSeparation = 0.064, convergence = 5, layout = 'anaglyph'}
camera.stereo = {layout = 'interlacedLines', swapEyes = true}
graphics3d.render(world, camera)]]

function Stereo:enter()
    self.time = 0
    self.layout = 'sideBySide'
    self.swapEyes = false
    self.world = graphics3d.newRenderWorld()
    local floor = graphics3d.newMaterial({baseColor = {r = 0.62, g = 0.6, b = 0.56, a = 1}, roughness = 0.9})
    local stone = graphics3d.newMaterial({baseColor = {r = 0.78, g = 0.74, b = 0.66, a = 1}, roughness = 0.7})
    local paint = graphics3d.newMaterial({baseColor = {r = 0.9, g = 0.55, b = 0.2, a = 1}, roughness = 0.4})
    local box = shapes.box(1)
    self.world:add({mesh = shapes.floor(20), materials = {floor}})
    -- Pillars from near to far, so each stands at a depth of its own between the eyes.
    for row = 0, 5 do
        local side = row % 2 == 0 and -1.4 or 1.4
        self.world:add({mesh = box, materials = {stone}, transform = m.compose({side, 1, 2 - row * 2.2}, nil, {0.4, 2, 0.4})})
    end
    self.box = self.world:add({mesh = box, materials = {paint}})
    self.world:addLight({type = 'hemisphere', color = {r = 0.55, g = 0.7, b = 1, a = 1}, groundColor = {r = 0.35, g = 0.28, b = 0.2, a = 1}, intensity = 0.8})
    self.world:addLight({type = 'directional', color = {r = 1, g = 0.96, b = 0.88, a = 1}, intensity = 3, direction = m.vec3(-1, -2, -1.5)})
    self.eye = graphics3d.newCamera({position = m.vec3(0, 1.4, 5), clearColor = Test.stageColor})
    self.eye:lookAt(m.vec3(0, 1, -2))
    self:place()
    self:frame({
        hint = 'Each eye sees the pillars from its own place: side by side and top and bottom squeeze each eye into its half, red and cyan suit glasses of those colors, and columns and rows show both eyes at full size on alternate lines of the display.',
        code = kCode,
        controls = {
            ui.formField{label = 'Layout', ui.stepper{id = 'layout', items = kLayouts, selected = self.layout, onChange = function(event) self:show(event.value, self.swapEyes) end}},
            ui.formField{label = 'Eyes', ui.stepper{id = 'eyes', items = kEyes, selected = 'left', onChange = function(event) self:show(self.layout, event.value == 'right') end}},
        },
        focus = 'layout',
    })
end

-- Lays the eyes out by the layout, with the right eye first when they are swapped.
function Stereo:show(layout, swapEyes)
    self.layout = layout
    self.swapEyes = swapEyes
    self:place()
end

-- The eyes meet at the turning box, which then shows on the display, while the nearer pillars come out of it and the farther ones go into it.
function Stereo:place()
    self.eye.stereo = {eyeSeparation = 0.064, convergence = 5, layout = self.layout, swapEyes = self.swapEyes}
end

function Stereo:update(dt)
    Stereo.super.update(self, dt)
    self.time = self.time + dt
    self.box.transform = m.compose({0, 1, 0}, m.fromAxisAngle(m.up(), self.time * 0.8), {0.8, 0.8, 0.8})
    local rendering = debugging.stats().rendering
    self:status(string.format('Views %d, draw calls %d', rendering.views3D or 0, rendering.drawCalls or 0))
end

-- The view covers the play area, whose place on the screen the camera takes as a share of the visible area.
function Stereo:render()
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

return Stereo
