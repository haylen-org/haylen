-- Transparency: three tinted panes of glass that overlap at the same distance, two panes that cross, a lens of glass that bends what lies behind it, a glass ball seen from both sides, a ghost made of crossing boxes that fades as one solid shape or shows its inner parts, and a row of balls that fade in and out through hashed alpha, a cut mask or blending, sorted from back to front or with weighted transparency, with temporal antialiasing or none.
local debugging = require('haylen.debug')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local Transparency = haylen.class('Transparency', Test)

local kFades = {{id = 'hashed', text = 'Hashed'}, {id = 'mask', text = 'Mask'}, {id = 'blend', text = 'Blend'}}
local kGhosts = {{id = 'prepass', text = 'Depth first'}, {id = 'auto', text = 'Plain blend'}}
local kSides = {{id = 'both', text = 'Both sides'}, {id = 'front', text = 'Front only'}}
local kLenses = {{id = 'thick', text = 'Solid glass'}, {id = 'thin', text = 'Thin glass'}, {id = 'frosted', text = 'Frosted ice'}}
local kOrders = {{id = 'sorted', text = 'Sorted'}, {id = 'weighted', text = 'Weighted'}}
local kSmoothing = {{id = 'temporal', text = 'Temporal'}, {id = 'none', text = 'None'}}

local kCode = [[
local lens = graphics3d.newMaterial({transmission = 1, ior = 1.5, thickness = 1.1, roughness = 0.02})
local fern = graphics3d.newMaterial({baseColor = green, alphaMode = 'hashed'})
local ghost = graphics3d.newMaterial({baseColor = white, alphaMode = 'blend', depthWrite = 'prepass'})
local ball = graphics3d.newMaterial({baseColor = glass, alphaMode = 'blend', doubleSided = true})
camera.transparency = 'weighted'
camera.antialiasing = 'temporal']]

-- A mesh of boxes, each of a size and a place, whose faces keep their own normals.
local function boxes(parts)
    local positions, normals, indices = {}, {}, {}
    for _, part in ipairs(parts) do
        for _, face in ipairs(shapes.faces) do
            local n, u, v = face.normal, face.u, face.v
            local base = #positions
            for corner, sign in ipairs({{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}) do
                local point = {}
                for axis = 1, 3 do
                    local half = part.size[axis] * 0.5
                    point[axis] = part.place[axis] + (n[axis] + u[axis] * sign[1] + v[axis] * sign[2]) * half
                end
                positions[base + corner] = m.vec3(point[1], point[2], point[3])
                normals[base + corner] = m.vec3(n[1], n[2], n[3])
            end
            for _, corner in ipairs({1, 2, 3, 1, 3, 4}) do
                indices[#indices + 1] = base + corner
            end
        end
    end
    return graphics3d.newMesh({positions = positions, normals = normals, indices = indices})
end

function Transparency:enter()
    self.time = 0
    self.world = graphics3d.newRenderWorld()
    local stone = graphics3d.newMaterial({baseColor = {r = 0.55, g = 0.52, b = 0.48, a = 1}, roughness = 0.9})
    local pane = graphics3d.newMaterial({baseColor = {r = 1, g = 1, b = 1, a = 0.45}, roughness = 0.1, alphaMode = 'blend', doubleSided = true})
    self.ball = graphics3d.newMaterial({baseColor = {r = 0.75, g = 0.9, b = 1, a = 0.3}, roughness = 0.05, alphaMode = 'blend', doubleSided = true})
    self.ghost = graphics3d.newMaterial({baseColor = {r = 0.9, g = 0.95, b = 1, a = 0.45}, roughness = 0.4, alphaMode = 'blend', depthWrite = 'prepass'})
    self.fern = graphics3d.newMaterial({baseColor = {r = 0.35, g = 0.75, b = 0.3, a = 1}, roughness = 0.6, alphaMode = 'hashed', alphaCutoff = 0.5})
    self.world:add({mesh = shapes.floor(12), materials = {stone}, transform = m.compose({0, -0.6, 0})})
    local plate = boxes({{size = {1.1, 1.1, 0.02}, place = {0, 0, 0}}})
    local tints = {{r = 1, g = 0.3, b = 0.3, a = 1}, {r = 0.3, g = 1, b = 0.4, a = 1}, {r = 0.35, g = 0.5, b = 1, a = 1}}
    for index, tint in ipairs(tints) do
        self.world:add({mesh = plate, materials = {pane}, tint = tint, transform = m.compose({-2.2 + (index - 2) * 0.45, 0.2, 0})})
    end
    local amber = graphics3d.newMaterial({baseColor = {r = 1, g = 0.7, b = 0.2, a = 0.5}, roughness = 0.2, alphaMode = 'blend', doubleSided = true})
    local violet = graphics3d.newMaterial({baseColor = {r = 0.6, g = 0.3, b = 1, a = 0.5}, roughness = 0.2, alphaMode = 'blend', doubleSided = true})
    self.world:add({mesh = plate, materials = {amber}, transform = m.compose({-2.2, 0.2, 1.6}, m.fromAxisAngle(m.up(), 0.6))})
    self.world:add({mesh = plate, materials = {violet}, transform = m.compose({-2.2, 0.2, 1.6}, m.fromAxisAngle(m.up(), -0.6))})
    self.world:add({mesh = shapes.sphere(0.55), materials = {self.ball}, transform = m.compose({-0.6, 0, 0.6})})
    self.lens = graphics3d.newMaterial({transmission = 1, ior = 1.5, thickness = 1.1, roughness = 0.02})
    self.world:add({mesh = shapes.sphere(0.55), materials = {self.lens}, transform = m.compose({0.15, -0.05, 1.7})})
    local body = boxes({{size = {0.5, 1.1, 0.5}, place = {0, 0, 0}}, {size = {1.2, 0.3, 0.3}, place = {0, 0.15, 0}}, {size = {0.35, 0.35, 0.35}, place = {0, 0.75, 0}}})
    self.spirit = self.world:add({mesh = body, materials = {self.ghost}, transform = m.compose({0.9, 0, 0.2})})
    self.balls = {}
    for index = 1, 3 do
        self.balls[index] = self.world:add({mesh = shapes.sphere(0.32), materials = {self.fern}, transform = m.compose({2.0, -0.25 + (index - 1) * 0.62, -0.3 + (index - 2) * 0.35})})
    end
    self.world:addLight({type = 'hemisphere', color = {r = 0.75, g = 0.85, b = 1, a = 1}, groundColor = {r = 0.35, g = 0.3, b = 0.25, a = 1}, intensity = 0.7})
    self.world:addLight({type = 'directional', color = {r = 1, g = 0.9, b = 0.75, a = 1}, intensity = 2.5, direction = m.vec3(-0.4, -0.7, -0.6), castsShadows = true})
    self.eye = graphics3d.newCamera({position = m.vec3(0, 1.15, 4.1), clearColor = {r = 0.2, g = 0.24, b = 0.3, a = 1}, antialiasing = 'temporal'})
    self.eye:lookAt(m.vec3(0, 0.15, 0.3))
    self:frame({
        hint = 'The three panes overlap at the same distance and keep one order, blue over green over red, in every frame. The glass ball shows its far side through its near side. The ghost fades as one solid shape when its depth draws first, and shows its arms and head through its body as a plain blend. The green balls fade in and out: hashed alpha grains and smooths under temporal antialiasing, the mask cuts them at once, and blending sorts them. Sorted, the violet pane that crosses the amber one lies over it on both sides, and weighted, each pane shows in front on its own side. The glass lens in front bends the ghost and the floor behind it toward its middle as solid glass, shows them as they are as thin glass, and blurs them in blue as frosted ice.',
        code = kCode,
        controls = {
            ui.formField{label = 'Fading balls', ui.stepper{id = 'fade', items = kFades, selected = 'hashed', onChange = function(event) self.fern.alphaMode = event.value end}},
            ui.formField{label = 'Ghost', ui.stepper{id = 'ghost', items = kGhosts, selected = 'prepass', onChange = function(event) self.ghost.depthWrite = event.value end}},
            ui.formField{label = 'Glass ball', ui.stepper{id = 'sides', items = kSides, selected = 'both', onChange = function(event) self.ball.doubleSided = event.value == 'both' end}},
            ui.formField{label = 'Lens', ui.stepper{id = 'lens', items = kLenses, selected = 'thick', onChange = function(event) self:shapeLens(event.value) end}},
            ui.formField{label = 'Order', ui.stepper{id = 'order', items = kOrders, selected = 'sorted', onChange = function(event) self.eye.transparency = event.value end}},
            ui.formField{label = 'Antialiasing', ui.stepper{id = 'smoothing', items = kSmoothing, selected = 'temporal', onChange = function(event) self.eye.antialiasing = event.value ~= 'none' and event.value or nil end}},
        },
        focus = 'fade',
    })
end

function Transparency:shapeLens(kind)
    if kind == 'thin' then
        self.lens.baseColor = {r = 1, g = 1, b = 1, a = 1}
        self.lens.thickness = 0
        self.lens.roughness = 0.02
        self.lens.attenuationDistance = math.huge
        return
    end
    if kind == 'frosted' then
        self.lens.baseColor = {r = 0.85, g = 0.95, b = 1, a = 1}
        self.lens.thickness = 1.1
        self.lens.roughness = 0.35
        self.lens.attenuationColor = {r = 0.55, g = 0.8, b = 1, a = 1}
        self.lens.attenuationDistance = 0.8
        return
    end
    self.lens.baseColor = {r = 1, g = 1, b = 1, a = 1}
    self.lens.thickness = 1.1
    self.lens.roughness = 0.02
    self.lens.attenuationDistance = math.huge
end

function Transparency:update(dt)
    Transparency.super.update(self, dt)
    self.time = self.time + dt
    local fade = 0.5 + 0.5 * math.sin(self.time * 0.8)
    self.fern.baseColor = {r = 0.35, g = 0.75, b = 0.3, a = fade}
    self.spirit.transform = m.compose({0.9, 0.05 * math.sin(self.time * 1.3), 0.2}, m.fromAxisAngle(m.up(), self.time * 0.4))
    local rendering = debugging.stats().rendering
    self:status(string.format('Alpha of the balls %.2f, %s transparency, passes %d, draw calls %d', fade, self.eye.transparency, rendering.passes or 0, rendering.drawCalls or 0))
end

-- The view covers the play area, whose place on the screen the camera takes as a share of the visible area.
function Transparency:render()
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

return Transparency
