-- Logarithmic depth: pairs of panels half a meter apart at 50 meters, 500 meters, 5 kilometers and 50 kilometers from a camera whose near plane lies a centimeter in front of it, next to a frame a few centimeters away, where the teal band of each pair stays in front of its red panel with logarithmic depth, while standard depth loses the far pairs on a device whose clip space runs from -1 to 1.
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local LogarithmicDepth = haylen.class('LogarithmicDepth', Test)

local kDistances = {50, 500, 5000, 50000}
local kAngles = {-0.42, -0.14, 0.14, 0.42}
local kGap = 0.5
local kModes = {{id = 'logarithmic', text = 'Logarithmic'}, {id = 'standard', text = 'Standard'}}

local kCode = [[
local eye = graphics3d.newCamera({nearPlane = 0.01, farPlane = 100000,
    logarithmicDepth = true})
graphics3d.render(world, eye)]]

function LogarithmicDepth:enter()
    self.time = 0
    self.world = graphics3d.newRenderWorld()
    local red = graphics3d.newMaterial({model = 'unlit', baseColor = {r = 0.85, g = 0.22, b = 0.2, a = 1}})
    local teal = graphics3d.newMaterial({model = 'unlit', baseColor = {r = 0.16, g = 0.7, b = 0.68, a = 1}})
    local frame = graphics3d.newMaterial({model = 'unlit', baseColor = {r = 0.3, g = 0.3, b = 0.34, a = 1}})
    local box = shapes.box(1)
    -- Each pair faces the camera: a red panel, and a teal band across its middle half a meter in front of it, both as wide as a share of their distance, so every pair shows at one size.
    for index, distance in ipairs(kDistances) do
        local turn = m.fromAxisAngle(m.up(), -kAngles[index])
        local direction = m.vec3(math.sin(kAngles[index]), 0, -math.cos(kAngles[index]))
        local size = distance * 0.18
        self.world:add({mesh = box, materials = {red}, transform = m.compose(direction * distance, turn, {size, size, 0.01})})
        self.world:add({mesh = box, materials = {teal}, transform = m.compose(direction * (distance - kGap), turn, {size, size * 0.4, 0.01})})
    end
    -- A frame a few centimeters in front of the camera, along the bottom of the view.
    self.world:add({mesh = box, materials = {frame}, transform = m.compose({0, -0.035, -0.06}, nil, {0.2, 0.01, 0.01})})
    self.eye = graphics3d.newCamera({fieldOfView = 1.3, nearPlane = 0.01, farPlane = 100000, logarithmicDepth = true, clearColor = Test.stageColor, toneMapping = 'none'})
    self:frame({
        hint = 'With logarithmic depth the teal band of every pair covers its red panel, from 50 meters to 50 kilometers, while standard depth loses the far pairs where clip space runs from -1 to 1.',
        code = kCode,
        controls = {
            ui.formField{label = 'Depth', ui.stepper{id = 'mode', items = kModes, selected = 'logarithmic', onChange = function(event) self.eye.logarithmicDepth = event.value == 'logarithmic' end}},
        },
        focus = 'mode',
    })
end

function LogarithmicDepth:update(dt)
    LogarithmicDepth.super.update(self, dt)
    self.time = self.time + dt
    -- The camera sways a little, so a depth that cannot keep the panels apart shows as a flicker.
    self.eye.rotation = m.fromAxisAngle(m.up(), math.sin(self.time * 0.4) * 0.03)
    self:status(self.eye.logarithmicDepth and 'Depth logarithmic from 1 cm to 100 km' or 'Depth standard from 1 cm')
end

-- The view covers the play area, whose place on the screen the camera takes as a share of the visible area.
function LogarithmicDepth:render()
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

return LogarithmicDepth
