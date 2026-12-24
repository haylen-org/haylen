local haylen = require('haylen')
local math3d = require('haylen.math')
local navigation3d = require('haylen.navigation3d')

local PluginsApp = {}

-- A wall stands between both ends of the path, so a straight line never joins them.
function PluginsApp.findPathAroundTheWall()
    local geometry = navigation3d.newSourceGeometry()
    geometry:addBox(math3d.obb3d(math3d.vec3(0, -0.5, 0), nil, math3d.vec3(10, 0.5, 10)))
    geometry:addBox(math3d.obb3d(math3d.vec3(0, 1.5, -2), nil, math3d.vec3(0.5, 1.5, 8)))

    local path = navigation3d.buildNavMesh(geometry):findPath({-8, 0, 0}, {8, 0, 0})
    assert(path.status == 'complete' and #path.points > 2, 'The path of the consumer app does not lead around the wall.')
end

-- The program links the plugins that its project names alone.
function PluginsApp.missOtherPlugins()
    assert(not pcall(require, 'haylen.physics3d'), 'The program of the consumer app holds a plugin that its project does not name.')
end

PluginsApp.findPathAroundTheWall()
PluginsApp.missOtherPlugins()
haylen.quit()
