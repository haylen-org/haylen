-- A node benchmark for Lua: a flock of 100,000 3D nodes moves in every frame, once with a property write of Lua for each node and once with one `tree:writeTransforms` of a list of the tree that the engine reads in place. It adds, through the module `benchmark`, the rows of the CPU milliseconds of each frame of moves with the update of the tree.
local benchmark = require('benchmark')
local collections = require('haylen.collections')
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')

local NodeTransforms = {}

NodeTransforms.count = 100000
NodeTransforms.frames = 60

-- Every mode moves the same flock along the same wave, so only the way the moves reach the nodes changes.
function NodeTransforms.newFlock()
    local world = nodes.newWorld()
    local tree = nodes3d.tree(world)
    local flock = tree:newNodeList()
    for index = 1, NodeTransforms.count do
        flock:add(tree:add({}))
    end
    return world, tree, flock
end

function NodeTransforms.measure(mode)
    local world, tree, flock = NodeTransforms.newFlock()
    local places = collections.newFloatBuffer(NodeTransforms.count * 7)
    local values = {}
    for index = 1, NodeTransforms.count do
        local base = index * 7
        values[base - 6], values[base - 5], values[base - 4] = index, 0, 0
        values[base - 3], values[base - 2], values[base - 1], values[base] = 0, 0, 0, 1
    end

    local milliseconds = {}
    local position = m.vec3(0, 0, 0)
    collectgarbage()
    for frame = 1, NodeTransforms.frames do
        local started = os.clock()
        local height = math.sin(frame * 0.1)
        if mode == 'properties' then
            for index = 1, NodeTransforms.count do
                position.x, position.y = index, height
                flock[index].position = position
            end
        else
            for index = 1, NodeTransforms.count do
                values[index * 7 - 5] = height
            end
            places:set(1, values)
            tree:writeTransforms(flock, places)
        end
        tree:update()
        milliseconds[frame] = (os.clock() - started) * 1000
    end
    benchmark.row(string.format('%d nodes moved through %s', NodeTransforms.count, mode), milliseconds, {})
    world:destroy()
end

function NodeTransforms.run()
    benchmark.titles('Lua moves of 3D nodes', {})
    NodeTransforms.measure('properties')
    NodeTransforms.measure('writeTransforms')
end

return NodeTransforms
