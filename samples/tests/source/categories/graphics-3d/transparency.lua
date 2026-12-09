-- Transparency: three tinted panes of glass that overlap at the same distance, two panes that cross, a glass ball seen from both sides, a ghost made of crossing boxes and a row of green balls, which the person fades through hashed alpha, a cut mask or blending with a slider, drawn sorted from back to front or with weighted transparency, with temporal antialiasing or none. The person drags the ghost and the glass ball through the scene, turns the depth of the ghost and the far side of the ball on and off, and the code card shows the calls with the values on screen.
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local Transparency = haylen.class('Transparency', Stage3D)

Transparency.fades = {{id = 'hashed', text = 'Hashed'}, {id = 'mask', text = 'Mask'}, {id = 'blend', text = 'Blend'}}
Transparency.orders = {{id = 'sorted', text = 'Sorted'}, {id = 'weighted', text = 'Weighted'}}

Transparency.yaw = math.rad(-12)
Transparency.pitch = math.rad(20)

-- The heights the ghost and the glass ball move at, and the part of the floor they stay over.
Transparency.ghostHeight = 0.6
Transparency.ballHeight = 0.55
Transparency.room = m.box({-3, 0, -1.5}, {3, 2, 2.5})

-- The turn of the ghost about the vertical, which shows its crossing arms from the camera while it holds still, so the hashed surfaces of a still view gather into their alpha.
Transparency.ghostTurn = 0.5

-- The green of the balls that fade, whose alpha the slider sets.
Transparency.ballColor = {r = 0.35, g = 0.75, b = 0.3}

Transparency.code = [[
balls.alphaMode = 'hashed'
balls.baseColor = {r = 0.35, g = 0.75, b = 0.3, a = 0.50}
ghost.depthWrite = 'prepass'
glassBall.doubleSided = true
camera.transparency = 'sorted'
camera.antialiasing = 'temporal']]

-- A mesh of boxes, each of a size and a place, whose faces keep their own normals.
function Transparency.boxes(parts)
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
    self.alpha = 0.5
    local world = self:renderWorld()
    local stone = graphics3d.newMaterial({baseColor = {r = 0.55, g = 0.52, b = 0.48, a = 1}, roughness = 0.9})
    local pane = graphics3d.newMaterial({baseColor = {r = 1, g = 1, b = 1, a = 0.45}, roughness = 0.1, alphaMode = 'blend', doubleSided = true})
    local amber = graphics3d.newMaterial({baseColor = {r = 1, g = 0.7, b = 0.2, a = 0.5}, roughness = 0.2, alphaMode = 'blend', doubleSided = true})
    local violet = graphics3d.newMaterial({baseColor = {r = 0.6, g = 0.3, b = 1, a = 0.5}, roughness = 0.2, alphaMode = 'blend', doubleSided = true})
    self.glass = graphics3d.newMaterial({baseColor = {r = 0.75, g = 0.9, b = 1, a = 0.3}, roughness = 0.05, alphaMode = 'blend', doubleSided = true})
    self.ghost = graphics3d.newMaterial({baseColor = {r = 0.9, g = 0.95, b = 1, a = self.alpha}, roughness = 0.4, alphaMode = 'blend', depthWrite = 'prepass'})
    self.balls = graphics3d.newMaterial({baseColor = {r = Transparency.ballColor.r, g = Transparency.ballColor.g, b = Transparency.ballColor.b, a = self.alpha}, roughness = 0.6, alphaMode = 'hashed'})
    world:add({mesh = shapes.floor(12), materials = {stone}})

    local plate = Transparency.boxes({{size = {1.1, 1.1, 0.02}, place = {0, 0, 0}}})
    local tints = {{r = 1, g = 0.3, b = 0.3, a = 1}, {r = 0.3, g = 1, b = 0.4, a = 1}, {r = 0.35, g = 0.5, b = 1, a = 1}}
    for index, tint in ipairs(tints) do
        world:add({mesh = plate, materials = {pane}, tint = tint, transform = m.compose({-2.2 + (index - 2) * 0.45, 0.75, -0.4})})
    end
    world:add({mesh = plate, materials = {amber}, transform = m.compose({-2.2, 0.75, 1.4}, m.fromAxisAngle(m.up(), 0.6))})
    world:add({mesh = plate, materials = {violet}, transform = m.compose({-2.2, 0.75, 1.4}, m.fromAxisAngle(m.up(), -0.6))})

    self.ballPoint = m.vec3(-0.6, Transparency.ballHeight, 0.9)
    self.glassBall = world:add({mesh = shapes.sphere(0.55), materials = {self.glass}})
    local body = Transparency.boxes({{size = {0.5, 1.1, 0.5}, place = {0, 0, 0}}, {size = {1.2, 0.3, 0.3}, place = {0, 0.15, 0}}, {size = {0.35, 0.35, 0.35}, place = {0, 0.75, 0}}})
    self.ghostPoint = m.vec3(0.9, Transparency.ghostHeight, 0.2)
    self.spirit = world:add({mesh = body, materials = {self.ghost}})
    for index = 1, 3 do
        world:add({mesh = shapes.sphere(0.32), materials = {self.balls}, transform = m.compose({2.2, 0.32 + (index - 1) * 0.62, -0.3 + (index - 2) * 0.35})})
    end

    local eye = self:eye()
    eye.clear = 'color'
    eye.clearColor = {r = 0.2, g = 0.24, b = 0.3, a = 1}
    eye.antialiasing = 'temporal'
    self.orbit:frame(m.box({-2.9, 0, -1}, {2.7, 1.8, 2}))

    self:addHandle({id = 'ghost', text = 'Ghost', box = Transparency.room, color = Test.violet, get = function() return self.ghostPoint end, set = function(point) self.ghostPoint = point end})
    self:addHandle({id = 'ball', text = 'Glass ball', box = Transparency.room, color = Test.accent, get = function() return self.ballPoint end, set = function(point) self.ballPoint = point end})
    self:frame({
        hint = 'The three panes overlap at the same distance and keep one order, blue over green over red, in every frame. Sorted, the violet pane that crosses the amber one lies over it on both sides, and weighted, each pane shows in front on its own side. The glass ball shows its far side through its near side. With its depth first the ghost fades as one solid shape, and without it its arms and head show through its body. Hashed alpha grains the balls and smooths under temporal antialiasing, the mask cuts them at once, and blending mixes them.',
        act = 'Put the ghost where you point',
        controls = {
            ui.formField{label = 'Fading balls', ui.stepper{id = 'fade', items = Transparency.fades, selected = 'hashed', wrap = true, onChange = function(event) self.balls.alphaMode = event.value end}},
            ui.formField{label = 'Alpha of the balls and the ghost', ui.slider{id = 'alpha', min = 0, max = 1, value = self.alpha, showValue = true, onChange = function(event) self:fade(event.value) end}},
            ui.formField{label = 'Order', ui.stepper{id = 'order', items = Transparency.orders, selected = 'sorted', wrap = true, onChange = function(event) self:eye().transparency = event.value end}},
            ui.toggle{id = 'prepass', text = 'Depth of the ghost first', checked = true, onChange = function(event) self.ghost.depthWrite = event.checked and 'prepass' or 'auto' end},
            ui.toggle{id = 'sides', text = 'Both sides of the glass ball', checked = true, onChange = function(event) self.glass.doubleSided = event.checked end},
            ui.toggle{id = 'temporal', text = 'Temporal antialiasing', checked = true, onChange = function(event) self:eye().antialiasing = event.checked and 'temporal' or nil end},
        },
    })
end

function Transparency:fade(alpha)
    self.alpha = alpha
    local green = Transparency.ballColor
    self.balls.baseColor = {r = green.r, g = green.g, b = green.b, a = alpha}
    self.ghost.baseColor = {r = 0.9, g = 0.95, b = 1, a = alpha}
end

-- A tap or the action button puts the ghost over the point of the floor that the ray meets.
function Transparency:act(ray)
    local hit = ray:cast(m.planeFromPoint(m.vec3(0, 1, 0), m.vec3(0, 0, 0)))
    if hit then
        local room = Transparency.room
        self.ghostPoint = m.vec3(m.clamp(hit.point.x, room.min.x, room.max.x), Transparency.ghostHeight, m.clamp(hit.point.z, room.min.z, room.max.z))
    end
end

-- The card follows the materials and the camera on screen, written again only when a value it shows changes.
function Transparency:showCode()
    local eye = self:eye()
    local green = Transparency.ballColor
    local lines = {
        string.format("balls.alphaMode = '%s'", self.balls.alphaMode),
        string.format('balls.baseColor = {r = %.2f, g = %.2f, b = %.2f, a = %.2f}', green.r, green.g, green.b, self.alpha),
        string.format("ghost.depthWrite = '%s'", self.ghost.depthWrite),
        string.format('glassBall.doubleSided = %s', tostring(self.glass.doubleSided)),
        string.format("camera.transparency = '%s'", eye.transparency),
        eye.antialiasing and string.format("camera.antialiasing = '%s'", eye.antialiasing) or 'camera.antialiasing = nil',
    }
    local source = table.concat(lines, '\n')
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function Transparency:update(dt)
    Transparency.super.update(self, dt)
    self.spirit.transform = m.compose(self.ghostPoint, m.fromAxisAngle(m.up(), Transparency.ghostTurn))
    self.glassBall.transform = m.compose(self.ballPoint)
    self:showCode()
    local rendering = debugging.stats().rendering
    self:status(string.format('Alpha %.2f, %s transparency, passes %d, draw calls %d', self.alpha, self:eye().transparency, rendering.passes or 0, rendering.drawCalls or 0))
end

return Transparency
