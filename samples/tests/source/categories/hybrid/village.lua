-- A small village of the glTF models of the test project on a meadow, which the tests of the category share: four cottages that face the square in the middle and a windmill behind them whose sails turn through the animation of its file. Each building keeps its name, where it stands and the box it fills, which tests use to label it and to find what stands in front of it.
local animation3d = require('haylen.animation3d')
local graphics3d = require('haylen.graphics3d')
local gltf = require('haylen.gltf')
local haylen = require('haylen')
local m = require('haylen.math')

local Model = require('categories.models-3d.model')
local shapes = require('categories.graphics-3d.shapes')

local Village = haylen.class('Village')

-- The buildings, each with the quarter turns that face it to the square and the half sizes of the box around it before it turns.
Village.buildings = {
    {name = 'Bakery', file = 'models-3d/cottage.glb', position = m.vec3(-3, 0, -1.5), turns = 1, half = m.vec3(0.95, 1.95, 0.8)},
    {name = 'Inn', file = 'models-3d/cottage.glb', position = m.vec3(3, 0, -1.5), turns = -1, half = m.vec3(0.95, 1.95, 0.8)},
    {name = 'Smithy', file = 'models-3d/cottage.glb', position = m.vec3(-2.6, 0, 2.6), turns = 1, half = m.vec3(0.95, 1.95, 0.8)},
    {name = 'Library', file = 'models-3d/cottage.glb', position = m.vec3(2.6, 0, 2.6), turns = 2, half = m.vec3(0.95, 1.95, 0.8)},
    {name = 'Mill', file = 'models-3d/windmill.glb', position = m.vec3(0, 0, -4.5), turns = 0, half = m.vec3(0.8, 3.4, 0.9)},
}

-- The side of the meadow in meters, and its height, a little under the ground of the files, so the two never draw at one depth.
Village.size = 14
Village.meadowHeight = -0.1

-- The table `options` takes the `world` that shows the village.
function Village:init(options)
    local world = options.world
    self.world = world
    self.meadow = world:add({mesh = shapes.floor(Village.size), materials = {graphics3d.newMaterial({baseColor = {r = 0.42, g = 0.66, b = 0.3, a = 1}, roughness = 1})}, transform = m.compose({0, Village.meadowHeight, 0})})
    self.documents = {}
    self.buildings = {}
    for _, building in ipairs(Village.buildings) do
        local document = self:document(building.file)
        local rotation = m.fromAxisAngle(m.vec3(0, 1, 0), building.turns * math.pi / 2)
        local model = Model(document, {world = world, position = building.position, rotation = rotation})
        local half = building.half
        if building.turns % 2 ~= 0 then
            half = m.vec3(half.z, half.y, half.x)
        end
        local box = m.box(building.position - m.vec3(half.x, 0, half.z), building.position + m.vec3(half.x, half.y, half.z))
        self.buildings[#self.buildings + 1] = {name = building.name, model = model, box = box, position = building.position, top = building.position + m.vec3(0, half.y + 0.35, 0)}
        self:animate(model, document)
    end
end

-- Each file reads once, however many buildings show it.
function Village:document(path)
    if not self.documents[path] then
        self.documents[path] = gltf.read(path)
    end
    return self.documents[path]
end

-- The sails of the windmill turn through the animation of their file, and the other animations of the file stay still.
function Village:animate(model, document)
    for index, clip in ipairs(animation3d.clipsFromGltf(document)) do
        if clip.name == 'Spin' then
            local node = model:node(document.animations[index].channels[1].node)
            local animator = animation3d.animator(node:addComponent('animator', {clip = clip.name}))
            animator:addClip(clip)
        end
    end
end

-- The building with the name.
function Village:find(name)
    for _, building in ipairs(self.buildings) do
        if building.name == name then
            return building
        end
    end
    return nil
end

-- Places the instances of every building where their nodes stand, which tests call as they draw.
function Village:sync()
    for _, building in ipairs(self.buildings) do
        building.model:sync()
    end
end

-- The box of the whole village.
function Village.bounds()
    local half = Village.size / 2
    return m.box({-half, 0, -half}, {half, 3.4, half})
end

return Village
