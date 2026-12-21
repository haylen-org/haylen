-- A hit benchmark for Lua: 4000 boxes fall onto a floor and into each other with hit events on, and the same pile steps twice, once hearing every hit through the `hit` event of the world and once reading the hits of each step with one `world:readHits(list)`. It logs the average CPU milliseconds of a step with its events and the hits that Lua saw.
local physics2d = require('haylen.physics2d')

local ContactEvents = {}

ContactEvents.boxes = 4000
ContactEvents.columns = 80
ContactEvents.spacing = 29
ContactEvents.steps = 240
ContactEvents.step = 1 / 60

-- Every mode drops the same pile, so only the way Lua hears the hits changes.
function ContactEvents.newPile()
    local world = physics2d.newWorld({gravity = {0, 980}})
    world:addBody({type = 'static', x = 0, y = 1000, shape = physics2d.newBox({2400, 40})})
    local crate = physics2d.newBox({20, 20})
    for index = 0, ContactEvents.boxes - 1 do
        local column, row = index % ContactEvents.columns, index // ContactEvents.columns
        local box = world:addBody({x = (column - ContactEvents.columns / 2) * ContactEvents.spacing, y = 900 - row * ContactEvents.spacing, shape = crate})
        box.data = index
    end
    return world
end

function ContactEvents.measure(mode)
    local world = ContactEvents.newPile()
    local hits, list = 0, {}
    if mode == 'callbacks' then
        world:on('hit', function()
            hits = hits + 1
        end)
    end

    collectgarbage()
    local started = os.clock()
    for _ = 1, ContactEvents.steps do
        world:step(ContactEvents.step)
        if mode == 'batch' then
            hits = hits + world:readHits(list)
        end
    end
    local milliseconds = (os.clock() - started) * 1000 / ContactEvents.steps
    print(string.format('%9d %-10s %10.3f %10d', ContactEvents.boxes, mode, milliseconds, hits))
    world:destroy()
end

function ContactEvents.run()
    print(string.format('%9s %-10s %10s %10s', 'boxes', 'mode', 'step ms', 'hits seen'))
    ContactEvents.measure('callbacks')
    ContactEvents.measure('batch')
end

return ContactEvents
