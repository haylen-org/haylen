-- The square of hills that the tests of the category set on the plinth of the stage as a diorama: a terrain of 12 meters whose hills fade to the plinth at its border, its grassy material with the lines of the stage every meter, the ring that marks where a brush lands and the point where a ray of the view meets the terrain.
local assets = require('haylen.assets')
local collections = require('haylen.collections')
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local terrain3d = require('haylen.terrain3d')

local diorama = {}

-- The meters of each side of the terrain, its samples along each side and how far it lies above the top of the plinth, so the plinth shows through its holes without meeting it.
diorama.size = 12
diorama.resolution = 65
diorama.lift = 0.01

-- The box of the subject that the camera frames.
diorama.bounds = m.box3d({-6, 0, -6}, {6, 2.5, 6})

-- A chunk splits while the camera is closer than this share of its side, so the whole diorama draws with its finest chunks from where the camera frames it and every stroke of a brush shows.
diorama.lodDistance = 8

-- The grass of the art style of the repository.
diorama.grass = '#FF7BC74D'

-- A terrain of the diorama with its hills. The table `options` takes the `layers` and the `densityMaps` of the terrain.
function diorama.newTerrain(options)
    options = options or {}
    local half = diorama.size / 2
    local terrain = terrain3d.newTerrain({resolution = diorama.resolution, size = diorama.size, height = 8, position = m.vec3(-half, diorama.lift, -half), chunkCells = 16, layers = options.layers or 1, densityMaps = options.densityMaps or 0})
    terrain:setHeights(diorama.heights())
    return terrain
end

-- Gentle hills of fractal noise that fade to nothing over the outer meters, so the terrain meets the plinth along its border.
function diorama.heights()
    local count = diorama.resolution
    local heights = collections.newFloatBuffer(count * count)
    local noise = m.noise2d(11)
    for row = 0, count - 1 do
        for column = 0, count - 1 do
            local x, z = column / (count - 1), row / (count - 1)
            local hills = noise:fractal(x * 2, z * 2, {octaves = 3}) * 0.5 + 0.5
            local border = math.min(1, math.min(x, 1 - x, z, 1 - z) * 8)
            heights[row * count + column + 1] = hills * 1.4 * border
        end
    end
    return heights
end

-- The grass of the diorama, drawn with the surface of the plinth, whose lines every meter drape over the hills and show their shape.
function diorama.material()
    local material = graphics3d.newMaterial({shader = assets.shader('shaders/stage-ground.shader')})
    local light = m.color(diorama.grass):linear()
    material:set('ground_color', {light.r, light.g, light.b, 1})
    return material
end

-- A flat ring of a radius of 1 meter that faces up, which a test scales to the radius of its brush.
function diorama.ring()
    return graphics3d.newMesh(graphics3d.primitives.ring({innerRadius = 0.9, outerRadius = 1, thetaSegments = 64}))
end

-- The point where a ray of the view meets the terrain, or the plinth through a hole of the terrain, or `nil` when it lands off the square of the terrain.
function diorama.hit(terrain, ray)
    local hit = terrain:raycast(ray)
    if hit then
        return hit.point
    end
    local floor = ray:cast(m.plane3dFromPoint(m.vec3(0, 1, 0), m.vec3(0, 0, 0)))
    if not floor then
        return nil
    end
    local half = diorama.size / 2
    local point = floor.point
    if math.abs(point.x) > half or math.abs(point.z) > half then
        return nil
    end
    return point
end

return diorama
