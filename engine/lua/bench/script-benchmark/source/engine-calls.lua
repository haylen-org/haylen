-- The cost of the calls of Lua into the engine: a method, the read and the write of a property, vectors made and added, the property of a node and a function that the engine calls back. Each row holds the CPU milliseconds of a round of 100,000 calls, so a millisecond of a row is 10 nanoseconds of a call, and the row of the empty loop says what the loop alone costs.
local benchmark = require('benchmark')
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')
local signal = require('haylen.signal')

local EngineCalls = {}

EngineCalls.count = 100000
EngineCalls.rounds = 60

function EngineCalls.measure(name, run)
    local milliseconds = {}
    collectgarbage()
    for round = 1, EngineCalls.rounds do
        local started = os.clock()
        run(EngineCalls.count)
        milliseconds[round] = (os.clock() - started) * 1000
    end
    benchmark.row(name, milliseconds, {})
end

function EngineCalls.runs()
    local a, b = m.vec2(1, 2), m.vec2(3, 4)
    local world = nodes.newWorld()
    local node = nodes2d.tree(world):add({})
    local changed = signal.newSignal('benchmark.changed')
    changed:connect(function() end)
    return world, {
        {'empty loop', function(count) for _ = 1, count do end end},
        {'method of a vector', function(count) for _ = 1, count do a:dot(b) end end},
        {'property read', function(count) local x for _ = 1, count do x = a.x end return x end},
        {'property write', function(count) for index = 1, count do a.x = index end end},
        {'vector made and added', function(count) local sum = a for _ = 1, count do sum = sum + b end return sum end},
        {'property of a node', function(count) for index = 1, count do node.x = index end end},
        {'function called back', function(count) for index = 1, count do changed:emit(index) end end},
    }
end

function EngineCalls.run()
    benchmark.titles(string.format('Lua calls, %d in a round', EngineCalls.count), {})
    local world, runs = EngineCalls.runs()
    for _, run in ipairs(runs) do
        EngineCalls.measure(run[1], run[2])
    end
    world:destroy()
end

return EngineCalls
