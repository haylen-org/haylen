-- Fur by shells: a plush creature with a long coat and a carpet whose pattern is woven by its texture and trimmed by the alpha of that texture, each drawn in one call as many shells of its mesh, both in the wind of the scene, whose bender combs the coat where the person strokes it, with the count of the shells, the length of the coat and the wind to pick.
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local Test = require('harness.test')

local Fur = haylen.class('Fur', Stage3D)

Fur.shells = {{id = '1', text = '1, the skin'}, {id = '8', text = '8'}, {id = '16', text = '16'}, {id = '32', text = '32'}, {id = '64', text = '64'}}
Fur.lengths = {{id = '0.03', text = '3 cm'}, {id = '0.07', text = '7 cm'}, {id = '0.12', text = '12 cm'}}
Fur.winds = {{id = '0', text = 'Still'}, {id = '0.35', text = 'Breeze'}, {id = '1.1', text = 'Gusty'}}

-- Where the creature and the carpet stand on the plinth, their sizes in meters, the radius of the ears, and the hand that strokes the coat with the box that it moves inside.
Fur.creatureAt = m.vec3(-0.65, 0.42, 0)
Fur.creatureSize = m.vec3(0.7, 0.62, 0.6)
Fur.earRadius = 0.11
Fur.carpetAt = m.vec3(0.75, 0.03, 0)
Fur.carpetSize = m.vec3(1.1, 0.06, 0.9)
Fur.handAt = m.vec3(-0.65, 0.62, 0.36)
Fur.handBox = m.box3d({-1.05, 0.2, 0.1}, {-0.25, 0.85, 0.5})
Fur.handRadius = 0.2

-- The side of the texture of the carpet in pixels, one for each tuft of its pattern.
Fur.patternSide = 32

Fur.bounds = m.box3d({-1.1, 0, -0.45}, {1.3, 0.92, 0.45})
Fur.yaw = math.rad(-14)
Fur.pitch = math.rad(26)

Fur.code = [[
local coat = graphics3d.newMaterial({shader = graphics3d.surfaceShader('fur'), alphaMode = 'mask', shells = 32})
graphics3d.setFur(coat, {length = 0.07, density = m.vec2(90, 90), color = '#FFF2A45C'})
world:add({mesh = body, materials = {coat}})
graphics3d.setSceneWind({direction = m.vec3(1, 0, 0.3), strength = 0.35, gustLength = 2,
    benders = {{center = hand, radius = 0.2}}})]]

function Fur:enter()
    self.hand = Fur.handAt
    self.length = 0.07
    self.strength = 0.35
    self:look({bounds = Fur.bounds, yaw = Fur.yaw, pitch = Fur.pitch})
    self:ground()
    self:addCreature(self:renderWorld())
    self:addCarpet(self:renderWorld())
    self:writeCoat()
    self:addHandle({id = 'hand', text = 'Hand', plane = 'wall', box = Fur.handBox, size = 0.1, color = Test.warm, get = function() return self.hand end, set = function(point) self.hand = point end})
    self:label({text = 'Long coat', at = Fur.creatureAt + m.vec3(-0.3, 0.2, 0), around = Fur.bounds, side = 'left'})
    self:label({text = 'Carpet, trimmed by the alpha of its texture', at = Fur.carpetAt + m.vec3(0.3, 0.05, 0), around = Fur.bounds})
    self:frame({
        hint = 'Every strand of the coat and of the carpet is cut out of the shells of one mesh in one draw. Gusts run through the coat, and the hand parts and combs it where it strokes it.',
        controls = {
            ui.formField{label = 'Shells', ui.stepper{id = 'shells', items = Fur.shells, selected = '32', loop = true, onChange = function(event) self:setShells(tonumber(event.selected)) end}},
            ui.formField{label = 'Length', ui.stepper{id = 'length', items = Fur.lengths, selected = '0.07', loop = true, onChange = function(event) self:setLength(tonumber(event.selected)) end}},
            ui.formField{label = 'Wind', ui.stepper{id = 'wind', items = Fur.winds, selected = '0.35', loop = true, onChange = function(event) self.strength = tonumber(event.selected) end}},
        },
    })
end

-- A rounded body with two ears in one coat and two eyes that stand out of it. The bounds of the furry meshes hold their longest strands.
function Fur:addCreature(world)
    self.coat = graphics3d.newMaterial({shader = graphics3d.surfaceShader('fur'), alphaMode = 'mask', shells = 32})
    local body = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = Fur.creatureSize, radius = 0.28, segments = 14}))
    local half = Fur.creatureSize * 0.5 + m.vec3(0.13, 0.13, 0.13)
    body:setBounds(m.box3d(-half, half))
    world:add({mesh = body, materials = {self.coat}, transform = m.compose(Fur.creatureAt)})

    local ear = graphics3d.newMesh(graphics3d.primitives.sphere({radius = Fur.earRadius, widthSegments = 32, heightSegments = 16}))
    local reach = Fur.earRadius + 0.13
    ear:setBounds(m.box3d({-reach, -reach, -reach}, {reach, reach, reach}))
    local eye = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 0.055, widthSegments = 32, heightSegments = 16}))
    local pupil = graphics3d.newMaterial({baseColor = '#FF1C1A22', roughness = 0.12})
    for _, side in ipairs({-1, 1}) do
        world:add({mesh = ear, materials = {self.coat}, transform = m.compose(Fur.creatureAt + m.vec3(side * 0.24, 0.29, 0))})
        world:add({mesh = eye, materials = {pupil}, transform = m.compose(Fur.creatureAt + m.vec3(side * 0.14, 0.06, 0.35))})
    end
end

-- A carpet with a diamond pattern in two colors, whose lines the alpha of the texture trims to a third of the pile.
function Fur:addCarpet(world)
    local side = Fur.patternSide
    local pixels = {}
    for y = 0, side - 1 do
        for x = 0, side - 1 do
            local ring = (math.abs(x - (side - 1) / 2) + math.abs(y - (side - 1) / 2)) % 8
            local line = ring < 1.5
            pixels[#pixels + 1] = line and string.char(255, 236, 200, 90) or ring < 5 and string.char(122, 84, 190, 255) or string.char(62, 128, 190, 255)
        end
    end
    local pattern = graphics.newTexture(side, side, {pixels = table.concat(pixels), filter = 'linear'})
    local pile = graphics3d.newMaterial({shader = graphics3d.surfaceShader('fur'), alphaMode = 'mask', shells = 24})
    graphics3d.setFur(pile, {length = 0.05, lengthVariation = 0.15, density = m.vec2(150, 150), thickness = 0.95, droop = 0.05, windInfluence = 0.1, texture = pattern, rootShade = 0.6})
    local carpet = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = Fur.carpetSize, radius = 0.025, segments = 4}))
    local half = Fur.carpetSize * 0.5 + m.vec3(0.05, 0.05, 0.05)
    carpet:setBounds(m.box3d(-half, half))
    world:add({mesh = carpet, materials = {pile}, transform = m.compose(Fur.carpetAt)})
    self.pile = pile
end

function Fur:setShells(count)
    self.coat.shells = count
    self.pile.shells = count
end

function Fur:setLength(length)
    self.length = length
    self:writeCoat()
end

function Fur:writeCoat()
    graphics3d.setFur(self.coat, {length = self.length, density = m.vec2(90, 90), thickness = 0.8, droop = 0.5, color = '#FFF2A45C'})
end

function Fur:update(dt)
    Fur.super.update(self, dt)
    graphics3d.setSceneWind({direction = m.vec3(1, 0, 0.3), strength = self.strength, frequency = 0.5, gustLength = 2, benders = {{center = self.hand, radius = Fur.handRadius}}})
    self:status(string.format('%d shells, strands of %.0f cm', self.coat.shells, self.length * 100))
end

-- The wind of the scene belongs to the renderer, which the other tests share, so it leaves with the test.
function Fur:exit()
    graphics3d.removeParameters('haylen_wind')
    Fur.super.exit(self)
end

return Fur
