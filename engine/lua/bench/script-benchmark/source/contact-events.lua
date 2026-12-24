-- A hit benchmark for Lua: 4000 boxes fall onto a floor and into each other with hit events on, and the same pile steps twice, once hearing every hit through the `hit` event of the world and once reading the hits of each step with one `world:readHits(list)`. It adds, through the module `benchmark`, the rows of the CPU milliseconds of each step with its events, with the hits that Lua saw.
local benchmark = require('benchmark')
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local ContactEvents = {}

ContactEvents.boxes = 4000
ContactEvents.columns = 80
ContactEvents.spacing = 29
ContactEvents.steps = 240
ContactEvents.step = 1 / 60

-- Every mode drops the same pile in a world of its own, so only the way Lua hears the hits changes.
function ContactEvents.newPile(place)
    local world = physics2d.world(place, {gravity = {0, 980}})
    world:addBody({type = 'static', position = {0, 1000}, shape = physics2d.newBox({2400, 40})})
    local crate = physics2d.newBox({20, 20})
    for index = 0, ContactEvents.boxes - 1 do
        local column, row = index % ContactEvents.columns, index // ContactEvents.columns
        local box = world:addBody({position = {(column - ContactEvents.columns / 2) * ContactEvents.spacing, 900 - row * ContactEvents.spacing}, shape = crate})
        box.data = index
    end
    return world
end

function ContactEvents.measure(mode)
    local place = nodes.newWorld()
    local world = ContactEvents.newPile(place)
    local hits, list = 0, {}
    if mode == 'callbacks' then
        world:on('hit', function()
            hits = hits + 1
        end)
    end

    local milliseconds = {}
    collectgarbage()
    for step = 1, ContactEvents.steps do
        local started = os.clock()
        world:step(ContactEvents.step)
        if mode == 'batch' then
            hits = hits + world:readHits(list)
        end
        milliseconds[step] = (os.clock() - started) * 1000
    end
    benchmark.row(string.format('%d boxes with hits through %s', ContactEvents.boxes, mode), milliseconds, {hits})
    place:destroy()
end

function ContactEvents.run()
    benchmark.titles('Lua hits of 2D physics', {'Hits seen'})
    ContactEvents.measure('callbacks')
    ContactEvents.measure('batch')
end

return ContactEvents
