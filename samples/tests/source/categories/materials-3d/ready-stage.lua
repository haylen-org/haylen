-- The stage that the tests of the ready materials share: a shelf behind a front row, with room for three objects on each, a figure and a teapot that several of them show, and the name of each preset beside its object.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')

local Stage3D = require('harness.stage3d')

local ReadyStage = haylen.class('ReadyStage', Stage3D)

ReadyStage.yaw = math.rad(-12)
ReadyStage.pitch = math.rad(18)

-- The shelf, its middle and its size, and the depth of the middle of the front row, all in meters.
ReadyStage.shelfAt = m.vec3(0, 0.2, -0.65)
ReadyStage.shelfSize = m.vec3(3.9, 0.4, 0.9)
ReadyStage.shelfTop = 0.4
ReadyStage.frontDepth = 0.5

-- The room of the subject, with space for the names over the shelf and in front of the front row.
ReadyStage.bounds = m.box3d({-1.95, 0, -1.1}, {1.95, 1.2, 1})

-- The side of a figure of a board game from its foot to the top of its head, 0.56 meters tall.
ReadyStage.figureOutline = {
    {0, 0}, {0.17, 0}, {0.185, 0.02}, {0.185, 0.05}, {0.165, 0.075}, {0.12, 0.1}, {0.085, 0.15}, {0.068, 0.22}, {0.064, 0.29}, {0.075, 0.325},
    {0.115, 0.34}, {0.115, 0.36}, {0.075, 0.375}, {0.1, 0.41}, {0.11, 0.455}, {0.1, 0.5}, {0.075, 0.535}, {0.04, 0.555}, {0, 0.56},
}

function ReadyStage:stand()
    self:look({bounds = ReadyStage.bounds, yaw = ReadyStage.yaw, pitch = ReadyStage.pitch})
    self:ground({size = m.vec2(5, 3.2), center = m.vec2(0, 0)})
    local shelf = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = ReadyStage.shelfSize, radius = 0.04, segments = 4}))
    self:renderWorld():add({mesh = shelf, materials = {self:material('scenery')}, transform = m.compose(ReadyStage.shelfAt)})
end

-- Adds an object with a material to the world of the test and returns its instance. The table `options` takes `castsShadows` and the `rotation`.
function ReadyStage:show(data, material, at, options)
    options = options or {}
    return self:renderWorld():add({mesh = graphics3d.newMesh(data), materials = {material}, transform = m.compose(at, options.rotation or m.quat()), castsShadows = options.castsShadows ~= false})
end

-- Names an object with its preset, over the objects of the shelf and under those of the front row.
function ReadyStage:name(preset, at, half)
    return self:label({text = preset, at = at, around = m.box3d(at - half, at + half), side = at.z < 0 and 'above' or 'below'})
end

function ReadyStage.ball(radius)
    return graphics3d.primitives.sphere({radius = radius, widthSegments = 96, heightSegments = 48})
end

function ReadyStage.block(size, radius)
    return graphics3d.primitives.roundedBox({size = size, radius = radius, segments = 6})
end

function ReadyStage.figure()
    local points = {}
    for index, point in ipairs(ReadyStage.figureOutline) do
        points[index] = m.vec2(point[1], point[2])
    end
    return graphics3d.primitives.lathe(points, {segments = 64, smoothingAngle = math.rad(60)})
end

return ReadyStage
