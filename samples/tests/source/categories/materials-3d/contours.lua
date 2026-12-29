-- Toons and their contours: a bear drawn in flat bands of light with a line of ink around every part, which its material draws with the back faces of each mesh moved out along its normals, so the line follows the arm over the belly and the nose before the face, not the silhouette alone. A hard-edged gift and a party hat stand beside it, whose lines close around their corners. The person moves the paw, picks the width of the line, in meters, which thins as the camera moves away, or in points of the screen, which keeps its width, and the bands of the light. The code card shows the material with its values.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local Test = require('harness.test')

local Contours = haylen.class('Contours', Stage3D)

Contours.yaw = math.rad(-18)
Contours.pitch = math.rad(14)
Contours.bounds = m.box3d({-0.62, 0, -0.45}, {1.4, 1.9, 0.6})

-- The boxes of the bear and of the gift with its hat, which the label of each one stays off.
Contours.bear = m.box3d({-0.55, 0, -0.32}, {0.45, 1.65, 0.5})
Contours.gift = m.box3d({0.58, 0, -0.35}, {1.38, 1.05, 0.45})

Contours.lines = {{id = 'none', text = 'None'}, {id = 'thin', text = 'Thin'}, {id = 'medium', text = 'Medium'}, {id = 'thick', text = 'Thick'}}
Contours.units = {{id = 'meters', text = 'Meters'}, {id = 'points', text = 'Points'}}
Contours.bands = {{id = '1', text = '1'}, {id = '2', text = '2'}, {id = '3', text = '3'}, {id = '4', text = '4'}}

-- The widths of each line in each unit, and the ink.
Contours.widths = {meters = {none = 0, thin = 0.008, medium = 0.016, thick = 0.032}, points = {none = 0, thin = 1.5, medium = 3, thick = 6}}
Contours.ink = '#FF231B33'

-- The shoulder of the arm that the person moves, the length of the arm, and where its paw starts and moves, all in meters.
Contours.shoulder = m.vec3(0.28, 0.86, 0.12)
Contours.arm = 0.46
Contours.pawAt = m.vec3(-0.08, 0.66, 0.5)
Contours.pawBox = m.box3d({-0.3, 0.4, 0.3}, {0.75, 1.2, 0.58})

function Contours:enter()
    self.line = 'medium'
    self.unit = 'meters'
    self.bandCount = 3
    self.paw = Contours.pawAt
    self.toons = {}
    self:look({bounds = Contours.bounds, yaw = Contours.yaw, pitch = Contours.pitch})
    self:ground()
    self:addBear(self:renderWorld())
    self:addGift(self:renderWorld())
    self:addHandle({id = 'paw', text = 'Paw', plane = 'wall', box = Contours.pawBox, size = 0.12, color = Test.warm, get = function() return self.paw end, set = function(point) self.paw = point end})
    self:label({text = 'The line runs over the belly', at = m.vec3(-0.18, 0.38, 0.22), around = Contours.bear, side = 'left'})
    self:label({text = 'Hard edges, closed corners', at = m.vec3(1.25, 0.35, 0.2), around = Contours.gift})
    self:showMaterial()
    self:frame({
        hint = 'Each part draws once more in ink, its back faces moved out along its normals, so the depth of the scene hides and shows the line like any surface. A width in meters thins as the camera moves away, and one in points stays the same.',
        controls = {
            ui.formField{label = 'Line', ui.stepper{id = 'line', items = Contours.lines, selected = 'medium', wrap = true, onChange = function(event) self:change('line', event.selected) end}},
            ui.formField{label = 'Width in', ui.stepper{id = 'unit', items = Contours.units, selected = 'meters', wrap = true, onChange = function(event) self:change('unit', event.selected) end}},
            ui.formField{label = 'Bands', ui.stepper{id = 'bands', items = Contours.bands, selected = '3', wrap = true, onChange = function(event) self:change('bandCount', tonumber(event.selected)) end}},
        },
    })
end

-- A toon of the color with the line of the test, which every control changes on all of them.
function Contours:toon(color)
    local material = graphics3d.newMaterial({model = 'toon', baseColor = color, roughness = 0.6, toonBands = self.bandCount, contourWidth = self:width(), contourUnit = self.unit, contourColor = Contours.ink})
    self.toons[#self.toons + 1] = material
    return material
end

function Contours:width()
    return Contours.widths[self.unit][self.line]
end

function Contours:addBear(world)
    local primitives = graphics3d.primitives
    local fur = self:toon('#FFE8944A')
    local cream = self:toon('#FFFFE2B8')
    local nose = self:toon('#FF5A3A3A')
    local eyes = graphics3d.newMaterial({model = 'unlit', baseColor = Contours.ink})
    local function sphere(radius)
        return graphics3d.newMesh(primitives.sphere({radius = radius, widthSegments = 48, heightSegments = 24}))
    end

    local body = graphics3d.newMesh(primitives.capsule({radius = 0.32, height = 0.86, radialSegments = 48, capSegments = 16}))
    world:add({mesh = body, materials = {fur}, transform = m.compose({0, 0.58, 0})})
    world:add({mesh = sphere(0.24), materials = {cream}, transform = m.compose({0, 0.52, 0.14})})
    world:add({mesh = sphere(0.36), materials = {fur}, transform = m.compose({0, 1.26, 0.02})})
    world:add({mesh = sphere(0.14), materials = {cream}, transform = m.compose({0, 1.17, 0.31})})
    world:add({mesh = sphere(0.05), materials = {nose}, transform = m.compose({0, 1.23, 0.45})})
    local ear, eye, foot = sphere(0.12), sphere(0.035), sphere(0.15)
    for _, side in ipairs({-1, 1}) do
        world:add({mesh = ear, materials = {fur}, transform = m.compose({side * 0.27, 1.53, 0})})
        world:add({mesh = eye, materials = {eyes}, transform = m.compose({side * 0.14, 1.34, 0.345})})
        world:add({mesh = foot, materials = {fur}, transform = m.compose({side * 0.18, 0.14, 0.12})})
    end

    local limb = graphics3d.newMesh(primitives.capsule({radius = 0.09, height = Contours.arm + 0.18, radialSegments = 32, capSegments = 12}))
    world:add({mesh = limb, materials = {fur}, transform = m.compose({-0.38, 0.66, 0.04}, m.fromAxisAngle({0, 0, 1}, -0.35))})
    self.limb = world:add({mesh = limb, materials = {fur}})
    self.pawBall = world:add({mesh = sphere(0.12), materials = {cream}})
    self:placeArm()
end

-- The arm points from the shoulder toward the handle and holds the paw at its end.
function Contours:placeArm()
    local direction = (self.paw - Contours.shoulder):normalized()
    local hand = Contours.shoulder + direction * Contours.arm
    self.limb.transform = m.compose((Contours.shoulder + hand) * 0.5, m.rotationBetween(m.up(), direction))
    self.pawBall.transform = m.compose(hand)
end

-- A box, its ribbon and a cone, whose faces meet at hard edges.
function Contours:addGift(world)
    local primitives = graphics3d.primitives
    local turn = m.fromAxisAngle(m.up(), 0.5)
    local at = m.vec3(0.98, 0, 0.05)
    local box = graphics3d.newMesh(primitives.box({size = m.vec3(0.56, 0.5, 0.56)}))
    world:add({mesh = box, materials = {self:toon('#FF58B8C9')}, transform = m.compose(at + m.vec3(0, 0.25, 0), turn)})
    local ribbon = self:toon('#FFF0605A')
    world:add({mesh = graphics3d.newMesh(primitives.box({size = m.vec3(0.14, 0.54, 0.6)})), materials = {ribbon}, transform = m.compose(at + m.vec3(0, 0.27, 0), turn)})
    world:add({mesh = graphics3d.newMesh(primitives.box({size = m.vec3(0.6, 0.53, 0.14)})), materials = {ribbon}, transform = m.compose(at + m.vec3(0, 0.265, 0), turn)})
    local cone = graphics3d.newMesh(primitives.cylinder({topRadius = 0, bottomRadius = 0.2, height = 0.42, radialSegments = 48}))
    world:add({mesh = cone, materials = {self:toon('#FF9B6FE0')}, transform = m.compose(at + m.vec3(0, 0.75, 0))})
    world:add({mesh = graphics3d.newMesh(primitives.sphere({radius = 0.06, widthSegments = 32, heightSegments = 16})), materials = {self:toon('#FFFFD35C')}, transform = m.compose(at + m.vec3(0, 0.98, 0))})
end

function Contours:change(key, value)
    self[key] = value
    for _, material in ipairs(self.toons) do
        material.contourWidth = self:width()
        material.contourUnit = self.unit
        material.toonBands = self.bandCount
    end
    self:showMaterial()
end

-- The card shows the material with its values.
function Contours:showMaterial()
    self:setCode(string.format([[
local fur = graphics3d.newMaterial({model = 'toon', baseColor = '#FFE8944A', toonBands = %d,
    contourWidth = %g, contourUnit = '%s', contourColor = '%s'})]], self.bandCount, self:width(), self.unit, Contours.ink))
end

function Contours:update(dt)
    Contours.super.update(self, dt)
    self:placeArm()
    local width = self.unit == 'meters' and string.format('%.1f cm', self:width() * 100) or string.format('%.1f points', self:width())
    self:status(string.format('Lines of %s, %d bands of light', width, self.bandCount))
end

return Contours
