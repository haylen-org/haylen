-- Foliage and impostors: a meadow of thousands of blades of grass drawn as one batch that sways in gusts of wind and parts around a rolling ball, in front of a ring of far trees that each cost two triangles, impostors that turn toward the camera and show the view of the tree that faces it.
local collections = require('haylen.collections')
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Test = require('harness.test')
local outdoors = require('categories.graphics-3d.outdoors')
local shapes = require('categories.graphics-3d.shapes')

local Foliage = haylen.class('Foliage', Test)

local kWinds = {{id = '0.3', text = 'Breeze'}, {id = '0.75', text = 'Gusty'}, {id = '0', text = 'Still'}}
local kBlades = 4000
local kTrees = 24
local kFrames = 8

local kCode = [[
local grass = graphics3d.newMaterial({shader = graphics3d.surfaceShader('foliage'), doubleSided = true})
grass:set('foliage_bend', {0.4, 1, 1, 1})
world:setBatch(meadow, copies)
graphics3d.setSceneWind({direction = m.vec3(1, 0, 0.3), strength = 0.3,
    benders = {{center = ball.position, radius = 0.6}}})
local trees = world:add({mesh = graphics3d.newImpostorMesh(), materials = {impostors}})]]

function Foliage:enter()
    self.time = 0
    self.strength = 0.3
    self.world = graphics3d.renderWorld(scene.world(self))
    local soil = graphics3d.newMaterial({baseColor = {r = 0.28, g = 0.36, b = 0.16, a = 1}, roughness = 0.95})
    self.world:add({mesh = shapes.floor(60), materials = {soil}})
    self.grass = graphics3d.newMaterial({shader = graphics3d.surfaceShader('foliage'), doubleSided = true})
    self.grass:set('foliage_color', {1, 1, 1, 1})
    self.grass:set('foliage_settings', {0.8, 0, 0, 0})
    self.grass:set('foliage_bend', {0.4, 1, 1, 1})
    -- The wind and the ball together move a tip by the 0.4 meters of the bend height at most.
    local blade = outdoors.blade()
    blade:setBounds(m.box3d({-0.5, -0.05, -0.5}, {0.5, 0.5, 0.5}))
    self.meadow = self.world:add({mesh = blade, materials = {self.grass}})
    self.world:setBatch(self.meadow, Foliage.scatter())
    local trees = graphics3d.newMaterial({shader = graphics3d.surfaceShader('impostor'), alphaMode = 'mask', doubleSided = true})
    trees:set('impostor_atlas', outdoors.treeAtlas(kFrames, 96, 192))
    trees:set('impostor_color', {1, 1, 1, 1})
    trees:set('impostor_settings', {0.9, 0, 0, 0})
    trees:set('impostor_frames', {kFrames, 0, 0, 0})
    self.forest = self.world:add({mesh = graphics3d.newImpostorMesh(), materials = {trees}})
    self.world:setBatch(self.forest, Foliage.ring())
    local chalk = graphics3d.newMaterial({baseColor = {r = 0.9, g = 0.88, b = 0.84, a = 1}, roughness = 0.6})
    self.ball = self.world:add({mesh = shapes.sphere(0.3), materials = {chalk}})
    self.world:addLight({type = 'hemisphere', color = {r = 0.6, g = 0.75, b = 1, a = 1}, groundColor = {r = 0.3, g = 0.32, b = 0.2, a = 1}, intensity = 0.9})
    self.world:addLight({type = 'directional', color = {r = 1, g = 0.93, b = 0.8, a = 1}, intensity = 3, direction = m.vec3(-0.6, -1, -0.4), castsShadows = true})
    self.eye = graphics3d.newCamera({position = m.vec3(0, 1.6, 5.5), clearColor = {r = 0.62, g = 0.78, b = 0.95, a = 1}, antialiasing = 'temporal'})
    self.eye:lookAt(m.vec3(0, 0.4, 0))
    self:frame({
        hint = 'Gusts roll across the meadow as waves of lighter and darker grass, the blades part around the ball and stand again behind it, and each far tree shows the side that faces the camera as it orbits.',
        code = kCode,
        controls = {
            ui.formField{label = 'Wind', ui.stepper{id = 'wind', items = kWinds, selected = '0.3', onChange = function(event) self.strength = tonumber(event.selected) end}},
        },
        focus = 'wind',
    })
end

-- The blades of the meadow at random places within a square of 8 meters, each turned and sized at random.
function Foliage.scatter()
    local copies = collections.newFloatBuffer(kBlades * 16)
    local random = m.random(7)
    for blade = 0, kBlades - 1 do
        local turn = random:range(0, 2 * math.pi)
        local size = random:range(0.7, 1.3)
        local first = blade * 16
        copies[first + 1], copies[first + 3] = math.cos(turn) * size, -math.sin(turn) * size
        copies[first + 6] = size
        copies[first + 9], copies[first + 11] = math.sin(turn) * size, math.cos(turn) * size
        copies[first + 13], copies[first + 15], copies[first + 16] = random:range(-4, 4), random:range(-4, 4), 1
    end
    return copies
end

-- The far trees on a ring of 18 meters around the meadow, each 6 meters tall and 4 wide.
function Foliage.ring()
    local copies = collections.newFloatBuffer(kTrees * 16)
    for tree = 0, kTrees - 1 do
        local angle = tree / kTrees * 2 * math.pi
        local first = tree * 16
        copies[first + 1], copies[first + 6], copies[first + 11], copies[first + 16] = 4, 6, 1, 1
        copies[first + 13], copies[first + 15] = math.cos(angle) * 18, math.sin(angle) * 18
    end
    return copies
end

function Foliage:update(dt)
    Foliage.super.update(self, dt)
    self.time = self.time + dt
    local center = m.vec3(math.cos(self.time * 0.5) * 2.5, 0.3, math.sin(self.time * 0.5) * 1.5)
    self.ball.transform = m.compose(center)
    graphics3d.setSceneWind({direction = m.vec3(1, 0, 0.3), strength = self.strength, gustLength = 6, benders = {{center = center, radius = 0.6}}})
    local orbit = self.time * 0.1
    self.eye.position = m.vec3(math.sin(orbit) * 5.5, 1.6, math.cos(orbit) * 5.5)
    self.eye:lookAt(m.vec3(0, 0.4, 0))
    local rendering = debugging.stats().rendering
    self:status(string.format('Blades %d, trees %d, draw calls %d', self.meadow.batchSize, self.forest.batchSize, rendering.drawCalls or 0))
end

function Foliage:render()
    outdoors.render(self, self.world, self.eye)
end

-- The wind of the scene belongs to the renderer, which the other tests share, so it leaves with the test.
function Foliage:exit()
    graphics3d.removeParameters('haylen_wind')
    Foliage.super.exit(self)
end

return Foliage
