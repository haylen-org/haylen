-- The stencil of materials: a wrapped present and a magnifying glass that shows the duck inside it. The glass of the lens is a disc that writes neither color nor depth and marks the pixels it covers in the stencil, and the paper, the ribbon and the bow keep out of the marked pixels, so the lens opens a round hole in the present that follows it from any side. The back faces of the paper keep the default test, so the inside of the box shows behind the duck. The person drags the lens and turns the test around, so the paper shows only under the lens. The code card shows both materials with their values.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')

local StencilLens = haylen.class('StencilLens', Stage3D)

StencilLens.yaw = math.rad(-16)
StencilLens.pitch = math.rad(14)
StencilLens.bounds = m.box3d({-0.62, 0, -0.5}, {0.62, 1.2, 0.95})

-- The present, the radius of the lens and the height of its middle over the end of its grip, where the handle sits, all in meters.
StencilLens.present = m.vec3(1.1, 0.9, 0.9)
StencilLens.radius = 0.3
StencilLens.reach = 0.52
StencilLens.gripAt = m.vec3(-0.06, 0.16, 0.85)
StencilLens.gripBox = m.box3d({-0.45, 0.12, 0.85}, {0.45, 0.6, 0.85})

-- What the lens does to the paper, by the comparison that lets the paper draw.
StencilLens.looks = {{id = 'notEqual', text = 'Opens the paper'}, {id = 'equal', text = 'Shows the paper'}}
StencilLens.rules = {notEqual = 'The paper skips the marked pixels', equal = 'The paper draws only the marked pixels'}

function StencilLens:enter()
    self.grip = StencilLens.gripAt
    self.wrapping = {}
    self:look({bounds = StencilLens.bounds, yaw = StencilLens.yaw, pitch = StencilLens.pitch})
    self:ground()
    local world = self:renderWorld()
    self:addDuck(world)
    self:addPresent(world)
    self:addLens(world)
    self:addHandle({id = 'lens', text = 'Lens', plane = 'wall', box = StencilLens.gripBox, size = 0.05, get = function() return self.grip end, set = function(point) self.grip = point end})
    self.rule = self:label({text = StencilLens.rules.notEqual, at = m.vec3(0.55, 0.8, 0.3), around = StencilLens.bounds})
    self:show('notEqual')
    self:frame({
        hint = 'The glass draws first and writes 1 to the stencil of the pixels it covers, and nothing else. The paper then draws only where its comparison with the stencil passes, so the duck and the inside of the box show through the hole.',
        controls = {
            ui.formField{label = 'The lens', ui.stepper{id = 'look', items = StencilLens.looks, selected = 'notEqual', wrap = true, onChange = function(event) self:show(event.selected) end}},
        },
    })
end

-- The stencil of what wraps the present, whose front faces compare the pixel with the mark of the lens.
function StencilLens.stencil(compare)
    return {compare = compare, reference = 1, backFaces = {compare = 'always'}}
end

-- A material of the wrapping in a color of the palette, which the stepper changes with the others.
function StencilLens:paper(name, doubleSided)
    local color = Stage3D.palette[name]
    local material = graphics3d.newMaterial({baseColor = color.color, roughness = color.roughness, doubleSided = doubleSided, stencil = StencilLens.stencil('notEqual')})
    self.wrapping[#self.wrapping + 1] = material
    return material
end

-- The box draws both sides, so its inside shows once its front is gone, while the ribbon and the bow draw only their front.
function StencilLens:addPresent(world)
    local primitives = graphics3d.primitives
    local size = StencilLens.present
    local middle = m.compose({0, size.y / 2, 0})
    world:add({mesh = graphics3d.newMesh(primitives.roundedBox({size = size, radius = 0.03, segments = 4})), materials = {self:paper('soft', true)}, transform = middle})
    local ribbon = self:paper('bad', false)
    world:add({mesh = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(0.16, size.y + 0.02, size.z + 0.02), radius = 0.03, segments = 4})), materials = {ribbon}, transform = middle})
    world:add({mesh = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(size.x + 0.02, size.y + 0.02, 0.16), radius = 0.03, segments = 4})), materials = {ribbon}, transform = middle})
    local loop = graphics3d.newMesh(primitives.torus({radius = 0.11, tube = 0.035, radialSegments = 24, tubularSegments = 48}))
    for _, side in ipairs({-1, 1}) do
        local turn = m.fromAxisAngle({0, 0, 1}, side * 0.5) * m.fromAxisAngle({1, 0, 0}, math.pi / 2)
        world:add({mesh = loop, materials = {ribbon}, transform = m.compose({side * 0.13, size.y + 0.1, 0}, turn, {1.2, 1, 0.8})})
    end
    world:add({mesh = graphics3d.newMesh(primitives.sphere({radius = 0.06, widthSegments = 32, heightSegments = 16})), materials = {ribbon}, transform = m.compose({0, size.y + 0.05, 0})})
end

-- The duck draws with plain materials, since the depth of the paper hides it, and a small lamp in the box lights it.
function StencilLens:addDuck(world)
    local primitives = graphics3d.primitives
    local yellow, orange, dark = self:material('accent'), graphics3d.newMaterial({baseColor = '#FFF08A2C', roughness = 0.5}), self:material('rubber')
    local ball = graphics3d.newMesh(primitives.sphere({radius = 1, widthSegments = 48, heightSegments = 24}))
    local level = m.quat()
    world:add({mesh = ball, materials = {yellow}, transform = m.compose({0, 0.2, -0.04}, level, {0.21, 0.17, 0.27})})
    world:add({mesh = ball, materials = {yellow}, transform = m.compose({0, 0.47, 0.07}, level, {0.15, 0.15, 0.15})})
    world:add({mesh = ball, materials = {yellow}, transform = m.compose({0, 0.29, -0.28}, m.fromAxisAngle({1, 0, 0}, 0.7), {0.08, 0.05, 0.1})})
    world:add({mesh = ball, materials = {orange}, transform = m.compose({0, 0.44, 0.23}, level, {0.075, 0.025, 0.07})})
    for _, side in ipairs({-1, 1}) do
        world:add({mesh = ball, materials = {yellow}, transform = m.compose({side * 0.19, 0.23, -0.06}, m.fromAxisAngle({0, 0, 1}, side * -0.25), {0.05, 0.1, 0.17})})
        world:add({mesh = ball, materials = {dark}, transform = m.compose({side * 0.06, 0.51, 0.195}, level, {0.02, 0.026, 0.02})})
    end
    world:addLight({type = 'point', color = {r = 1, g = 0.93, b = 0.8, a = 1}, intensity = 0.8, range = 0.9, position = m.vec3(0, 0.78, 0.3)})
end

-- The mark of the lens draws before the paper with its render order, and a faint glass over it shows where the lens is.
function StencilLens:addLens(world)
    local primitives = graphics3d.primitives
    local mark = graphics3d.newMaterial({model = 'unlit', doubleSided = true, renderOrder = -1, depthWrite = 'never', colorWrite = {red = false, green = false, blue = false, alpha = false}, stencil = {pass = 'replace', reference = 1}})
    local disc = graphics3d.newMesh(primitives.ring({innerRadius = 0, outerRadius = StencilLens.radius, thetaSegments = 96}))
    local rim = graphics3d.newMesh(primitives.torus({radius = StencilLens.radius, tube = 0.02, radialSegments = 24, tubularSegments = 96}))
    local length = StencilLens.reach - StencilLens.radius
    self.discs = {
        world:add({mesh = disc, materials = {mark}, castsShadows = false}),
        world:add({mesh = disc, materials = {self:material('glass', {opacity = 0.14, doubleSided = true})}, castsShadows = false}),
        world:add({mesh = rim, materials = {self:material('metal')}, castsShadows = false}),
    }
    self.stem = world:add({mesh = graphics3d.newMesh(primitives.capsule({radius = 0.028, height = length, radialSegments = 32, capSegments = 12})), materials = {self:material('wood')}, castsShadows = false})
    self:placeLens()
end

function StencilLens:placeLens()
    local middle = self.grip + m.vec3(0, StencilLens.reach, 0)
    local upright = m.compose(middle, m.fromAxisAngle({1, 0, 0}, math.pi / 2))
    for _, part in ipairs(self.discs) do
        part.transform = upright
    end
    self.stem.transform = m.compose(self.grip + m.vec3(0, (StencilLens.reach - StencilLens.radius) / 2, 0))
end

-- Changes the comparison of the wrapping and shows both materials on the card.
function StencilLens:show(compare)
    for _, material in ipairs(self.wrapping) do
        material.stencil = StencilLens.stencil(compare)
    end
    self.compare = compare
    StencilLens.setLabel(self.rule, StencilLens.rules[compare])
    self:setCode(string.format([[
local mark = graphics3d.newMaterial({renderOrder = -1, depthWrite = 'never', stencil = {pass = 'replace', reference = 1},
    colorWrite = {red = false, green = false, blue = false, alpha = false}})
local paper = graphics3d.newMaterial({doubleSided = true, stencil = {compare = '%s', reference = 1, backFaces = {compare = 'always'}}})]], compare))
end

function StencilLens:update(dt)
    StencilLens.super.update(self, dt)
    self:placeLens()
    self:status(self.compare == 'notEqual' and 'The paper draws where the stencil is not 1' or 'The paper draws where the stencil is 1')
end

return StencilLens
