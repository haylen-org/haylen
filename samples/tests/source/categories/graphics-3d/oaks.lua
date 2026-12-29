-- Oak and forest: an oak in a clearing that goes to its baked impostor of two triangles once the camera is far enough away, as a group of levels of detail, between the hills of a forest whose thousands of oaks are the same impostor in one batch. The person walks toward the oak and away from it, or keeps its model or its impostor at any distance to compare them.
local assets = require('haylen.assets')
local collections = require('haylen.collections')
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Test = require('harness.test')
local outdoors = require('categories.graphics-3d.outdoors')

local Oaks = haylen.class('Oaks', Test)

Oaks.code = [[
local oak = tree:add({name = 'oak'})
local levels = oak:addComponent('lodGroup3d', {screenSizes = {0.3}})
assets.load('graphics-3d/oak.glb'):instantiate(oak)
local impostor = assets.load('graphics-3d/oak-impostor.glb')
impostor:instantiate(oak):addComponent('lodGroup3d', {lodGroupLevel = 1})

local forest = world:add({mesh = impostor.meshes[1], materials = impostor.materials})
world:setBatch(forest, copies)]]

-- The choices for the oak, and what each one asks of its group of levels: how much longer it keeps the model and the finest level that it shows.
Oaks.choices = {{id = 'distance', text = 'By distance'}, {id = 'model', text = 'Always the model'}, {id = 'impostor', text = 'Always the impostor'}}
Oaks.levelsOf = {
    distance = {lodBias = 1, minLodLevel = 0},
    model = {lodBias = 100, minLodLevel = 0},
    impostor = {lodBias = 1, minLodLevel = 1},
}

-- The nearest and the farthest that the camera walks from the oak, in meters, and the seconds of a walk there and back. In a wide view the impostor takes over 34 meters away, where the oak still covers more than a sixth of the height of the view, and the model comes back at 27 meters.
Oaks.near, Oaks.far = 10, 50
Oaks.lap = 24

-- The clearing around the oak and the walk of the camera, with half its width, the place behind the oak from which it widens into a gap between the hills and how much wider each side of the gap gets in every meter, and the ground of the hills around it, in meters. The gap reaches the horizon, so the crown of the oak stands against the sky from every distance.
Oaks.clearing = {half = 20, back = -14, widening = 0.3}
Oaks.land = {left = -150, right = 150, back = -190, front = 70}

-- The mean distance between two oaks of the forest and the height of the hills, in meters.
Oaks.spacing = 5
Oaks.height = 18

-- The triangles that a mesh draws while it is large on the screen, without those of its levels of detail, which its indices hold too.
function Oaks.countTriangles(mesh)
    local corners = 0
    for _, submesh in ipairs(mesh.submeshes) do
        corners = corners + submesh.indexCount
    end
    return corners // 3
end

function Oaks:enter()
    self.time = 0
    self.walks = true
    self.distance = Oaks.near
    self.noise = m.noise2d(4)

    local tree = nodes3d.tree(scene.world(self))
    self.world = graphics3d.renderWorld(scene.world(self))
    self.world:add({mesh = self:ground(), materials = {graphics3d.newMaterial({roughness = 0.95})}})

    local model = assets.load('graphics-3d/oak.glb')
    local impostor = assets.load('graphics-3d/oak-impostor.glb')
    self.triangles = Oaks.countTriangles(model.meshes[1])
    self.oak = tree:add({name = 'oak'})
    self.levels = self.oak:addComponent('lodGroup3d', {screenSizes = {0.3}})
    model:instantiate(self.oak)
    impostor:instantiate(self.oak):addComponent('lodGroup3d', {lodGroupLevel = 1})
    self.forest = self.world:add({mesh = impostor.meshes[1], materials = impostor.materials})
    self.world:setBatch(self.forest, self:scatter())

    self.world:addLight({type = 'hemisphere', color = {r = 0.8, g = 0.83, b = 0.88, a = 1}, groundColor = {r = 0.52, g = 0.55, b = 0.4, a = 1}, intensity = 3.2})
    self.world:addLight({type = 'directional', color = {r = 1, g = 0.96, b = 0.9, a = 1}, intensity = 4.7, direction = m.vec3(-0.55, -0.8, -0.45), castsShadows = true, shadowDistance = 100})
    self.eye = graphics3d.newCamera({fieldOfView = math.rad(45), clearColor = {r = 0.56, g = 0.72, b = 0.9, a = 1}, exposure = 0.35, antialiasing = 'temporal', lodFadeDuration = 0.5, post = {toneMapping = 'neutral'}})
    self:look()

    self.tag = ui.mount(ui.panel{padding = 8, ui.label{id = 'shows', text = 'Model'}}, {owner = self})
    -- The pivot lies under the label by a share of its height, so it keeps the same gap above the crown at every distance.
    self.tag:anchorTo(graphics3d.newAnchor(self.eye, m.vec3(0, 5, 0), {pivot = m.vec2(0.5, 1.4)}))
    self:frame({
        hint = 'The oak in the clearing is a model up close and two triangles from far away. Walk away and its impostor takes over, with the same light, the same shape and its own shadow, while the forest on the hills is that impostor from the start.',
        controls = {
            ui.formField{label = 'Oak in the clearing', ui.stepper{id = 'choice', items = Oaks.choices, selected = 'distance', wrap = true, onChange = function(event) self:choose(event.selected) end}},
            ui.formField{label = 'Meters from the oak', ui.slider{id = 'distance', min = Oaks.near, max = Oaks.far, step = 1, value = Oaks.near, showValue = true, decimals = 0, onChange = function(event) self:stand(event.value) end}},
            ui.toggle{id = 'walk', text = 'Walk to and fro', checked = true, onChange = function(event) self:walk(event.checked) end},
        },
        focus = 'choice',
    })
end

function Oaks:choose(id)
    local choice = Oaks.levelsOf[id]
    self.levels:set('lodBias', choice.lodBias)
    self.levels:set('minLodLevel', choice.minLodLevel)
end

-- Stands at a distance from the oak, which ends the walk.
function Oaks:stand(distance)
    self.distance = distance
    self.walks = false
    self:set('walk', {checked = false})
end

-- The walk goes on from where the camera stands, away from the oak first.
function Oaks:walk(walks)
    self.walks = walks
    local share = (self.distance - Oaks.near) / (Oaks.far - Oaks.near)
    self.time = math.acos(1 - 2 * share) / (2 * math.pi) * Oaks.lap
end

-- How far a point lies to the side of the clearing and its gap, in meters.
function Oaks.outside(x, z)
    local clearing = Oaks.clearing
    local half = clearing.half + clearing.widening * math.max(clearing.back - z, 0)
    return math.max(math.abs(x) - half, 0)
end

-- The height of the ground, flat in the clearing and rising into hills around it.
function Oaks:heightAt(x, z)
    local rise = math.min(Oaks.outside(x, z) / 120, 1)
    rise = rise * rise * (3 - 2 * rise)
    return rise * Oaks.height * (1 + 0.45 * self.noise:fractal(x / 60, z / 60, {octaves = 3}))
end

-- The ground as a grid of 5 meters, light grass in the clearing and dark soil under the forest.
function Oaks:ground()
    local land = Oaks.land
    local columns, rows = (land.right - land.left) // 5, (land.front - land.back) // 5
    local positions, colors, indices = {}, {}, {}
    for row = 0, rows do
        for column = 0, columns do
            local x, z = land.left + column * 5, land.back + row * 5
            local shade = math.min(Oaks.outside(x, z) / 8, 1)
            positions[#positions + 1] = m.vec3(x, self:heightAt(x, z), z)
            colors[#colors + 1] = {r = 0.2 - 0.12 * shade, g = 0.36 - 0.22 * shade, b = 0.08 - 0.03 * shade, a = 1}
        end
    end
    for row = 0, rows - 1 do
        for column = 0, columns - 1 do
            local corner = row * (columns + 1) + column + 1
            local below = corner + columns + 1
            for _, index in ipairs({corner, below, corner + 1, corner + 1, below, below + 1}) do
                indices[#indices + 1] = index
            end
        end
    end
    return graphics3d.newMesh({positions = positions, colors = colors, indices = indices, generateNormals = math.pi})
end

-- The matrices of the oaks of the forest, one near each point of a grid outside the clearing, each turned and sized at random and standing on the ground.
function Oaks:scatter()
    local land, spacing = Oaks.land, Oaks.spacing
    local random = m.random(12)
    local oaks = {}
    for z = land.back + spacing, land.front - spacing, spacing do
        for x = land.left + spacing, land.right - spacing, spacing do
            local oak = {x = x + random:range(-1.6, 1.6), z = z + random:range(-1.6, 1.6), turn = random:range(0, 2 * math.pi), size = random:range(0.8, 1.3)}
            if Oaks.outside(oak.x, oak.z) > 4 then
                oaks[#oaks + 1] = oak
            end
        end
    end

    local copies = collections.newFloatBuffer(#oaks * 16)
    for index, oak in ipairs(oaks) do
        local first = (index - 1) * 16
        copies[first + 1], copies[first + 3] = math.cos(oak.turn) * oak.size, -math.sin(oak.turn) * oak.size
        copies[first + 6] = oak.size
        copies[first + 9], copies[first + 11] = math.sin(oak.turn) * oak.size, math.cos(oak.turn) * oak.size
        copies[first + 13], copies[first + 14], copies[first + 15], copies[first + 16] = oak.x, self:heightAt(oak.x, oak.z), oak.z, 1
    end
    return copies
end

-- The eye of a person, under the lowest leaves, so the horizon passes below the crown.
function Oaks:look()
    self.eye.position = m.vec3(0, 1.7, self.distance)
    self.eye:lookAt(m.vec3(0, 2.8, 0))
end

function Oaks:update(dt)
    Oaks.super.update(self, dt)
    if self.walks then
        self.time = self.time + dt
        local before = math.floor(self.distance)
        self.distance = Oaks.near + (Oaks.far - Oaks.near) * (0.5 - 0.5 * math.cos(self.time / Oaks.lap * 2 * math.pi))
        if math.floor(self.distance) ~= before then
            self.gui:set('distance', {value = math.floor(self.distance)})
        end
    end
    self:look()

    local shows = self.levels:get('lodLevel') == 0 and string.format('Model, %d triangles', self.triangles) or 'Impostor, 2 triangles'
    if shows ~= self.shows then
        self.shows = shows
        self.tag:set('shows', {text = shows})
    end
    self:status(string.format('%.0f meters away, %d oaks in the forest, draw calls %d', self.distance, self.forest.batchSize, debugging.stats().rendering.drawCalls or 0))
end

function Oaks:render()
    outdoors.render(self, self.world, self.eye)
end

return Oaks
