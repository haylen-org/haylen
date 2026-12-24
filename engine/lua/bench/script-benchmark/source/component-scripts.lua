-- A benchmark of component types of Lua: 10,000 3D nodes hold a component that moves its node in every frame, once through the hook `update` that each component runs with a `self` of its own and once through one function `run` for the whole type. It adds, through the module `benchmark`, the rows of the CPU milliseconds that the type took in each frame.
local benchmark = require('benchmark')
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')

local ComponentScripts = {}

ComponentScripts.count = 10000
ComponentScripts.frames = 60
ComponentScripts.warmup = 3
ComponentScripts.modes = {'hooks', 'run'}

local movers = {}

-- Every mode reads the speed of each component and moves the same nodes, so only the way the script reaches them changes.
function movers.hooks()
    return nodes.addComponentType({
        name = 'mover',
        properties = {speed = 1},
        start = function(self)
            self.position = m.vec3(0, 0, 0)
        end,
        update = function(self, seconds)
            self.position.x = self.position.x + self.speed * seconds
            self.node.position = self.position
        end,
    })
end

function movers.run()
    local position = m.vec3(0, 0, 0)
    return nodes.addComponentType({
        name = 'mover',
        properties = {speed = 1},
        run = function(list, seconds)
            for index = 1, #list do
                local node = list[index]
                position.x = position.x + node:component('mover'):get('speed') * seconds
                node.position = position
            end
        end,
    })
end

-- Types run a phase in the order they were added, so a type added before the mover and one added after it time the mover alone.
function ComponentScripts.start(mode)
    local state = {mode = mode, milliseconds = {}, frame = 0, connections = {}, world = nodes.newWorld()}
    local started = 0
    state.connections[1] = nodes.addComponentType({name = 'timeStart', run = function()
        started = os.clock()
    end})
    state.connections[2] = movers[mode]()
    state.connections[3] = nodes.addComponentType({name = 'timeEnd', run = function()
        state.frame = state.frame + 1
        if state.frame > ComponentScripts.warmup then
            state.milliseconds[state.frame - ComponentScripts.warmup] = (os.clock() - started) * 1000
        end
    end})

    local tree = nodes3d.tree(state.world)
    tree:add({components = {timeStart = {}, timeEnd = {}}})
    for _ = 1, ComponentScripts.count do
        tree:add({components = {mover = {}}})
    end
    collectgarbage()
    return state
end

function ComponentScripts.finish(state)
    benchmark.row(string.format('%d components moved through %s', ComponentScripts.count, state.mode), state.milliseconds, {})
    state.world:destroy()
    for _, connection in ipairs(state.connections) do
        connection:disconnect()
    end
end

-- Goes on with the benchmark in the update of a frame, whose components run after it, and returns whether it needs more frames.
function ComponentScripts.update()
    local state = ComponentScripts.state
    if state and #state.milliseconds < ComponentScripts.frames then
        return true
    end

    if state then
        ComponentScripts.finish(state)
    else
        benchmark.titles('Lua components of 3D nodes', {})
    end
    ComponentScripts.index = (ComponentScripts.index or 0) + 1
    local mode = ComponentScripts.modes[ComponentScripts.index]
    ComponentScripts.state = mode and ComponentScripts.start(mode)
    return mode ~= nil
end

return ComponentScripts
