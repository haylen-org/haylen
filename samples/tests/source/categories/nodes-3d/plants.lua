-- The plants of `plants.glb` with the material of each of their parts, which the tests that plant a garden share: the mesh and the materials of each kind, how tall it grows and how wide it spreads.
local m = require('haylen.math')

local Models = require('harness.models')
local parts = require('categories.animation-3d.parts')

local Plants = {}

-- The height of each kind of plant and the half width of the box around it, in meters.
Plants.heights = {tulip = 0.46, daisy = 0.36, sunflower = 1.35, shrub = 0.5, tree = 1.75}
Plants.widths = {tulip = 0.12, daisy = 0.14, sunflower = 0.22, shrub = 0.28, tree = 0.42}

-- The mesh and the list of materials of each kind of plant, standing on the origin.
function Plants.looks()
    local stem, leaf, dark, wood = parts.material('leaf'), parts.material('grass'), parts.material('leaf', {roughness = 0.8}), parts.material('wood')
    local plants = {
        tulip = {model = 'Tulip', materials = {stem = stem, leaf = leaf, petal = parts.material('coral')}},
        sunflower = {model = 'Sunflower', materials = {stem = stem, leaf = leaf, petal = parts.material('sun'), heart = wood}},
        daisy = {model = 'Daisy', materials = {stem = stem, leaf = leaf, petal = parts.material('cream'), heart = parts.material('sun')}},
        shrub = {model = 'Shrub', materials = {foliage = leaf, darkFoliage = dark}},
        tree = {model = 'Tree', materials = {trunk = wood, foliage = leaf, darkFoliage = dark}},
    }
    local looks = {}
    for kind, plant in pairs(plants) do
        local model = Models.get('nodes-3d/plants', plant.model)
        looks[kind] = {mesh = model.mesh, materials = Models.materials(model, plant.materials)}
    end
    return looks
end

-- The box around a plant of the kind in the space of its node.
function Plants.box(kind)
    local height, width = Plants.heights[kind], Plants.widths[kind]
    return m.box3d({-width, 0, -width}, {width, height, width})
end

return Plants
