-- The automatic run of the headless platform: it uses every tool the way a person does, waits for what the island makes of it and quits, so an unattended run checks the flat screen from end to end. A step that takes too long fails the run.
local haylen = require('haylen')
local input = require('haylen.input')
local log = require('haylen.log')
local m = require('haylen.math')
local timer = require('haylen.timer')
local viewport = require('haylen.viewport')

local Tour = {}

-- The seconds between two looks at the island.
Tour.beat = 0.1

function Tour.wait(seconds)
    timer.waitAsync(seconds, {owner = Tour}):await()
end

-- Waits until the check answers true.
function Tour.waitFor(what, seconds, check)
    log.info(string.format('The tour waits until %s.', what))
    local passed = 0
    while not check() do
        if passed > seconds then
            error(string.format('The tour waited %d seconds and never saw that %s.', seconds, what), 0)
        end
        Tour.wait(Tour.beat)
        passed = passed + Tour.beat
    end
end

-- Presses the mouse over a point of the world for some seconds.
function Tour.press(point, seconds)
    local x, y = Tour.atoll.camera:project(point)
    input.emit({{type = 'mouseMove', x = x, y = y}, {type = 'mouseDown', button = 'left', x = x, y = y}})
    Tour.wait(seconds)
    input.emit({{type = 'mouseUp', button = 'left', x = x, y = y}})
    Tour.wait(Tour.beat)
end

-- Drags the mouse sideways from a place beside the island, which turns the table.
function Tour.drag(x, y, way)
    input.emit({{type = 'mouseMove', x = x, y = y}, {type = 'mouseDown', button = 'left', x = x, y = y}})
    Tour.wait(Tour.beat)
    input.emit({{type = 'mouseMove', x = x + way, y = y}})
    Tour.wait(Tour.beat)
    input.emit({{type = 'mouseUp', button = 'left', x = x + way, y = y}})
end

-- Turns the table with the mouse and turns it back.
function Tour.turn()
    local camera, visible = Tour.atoll.camera, viewport.visibleRect()
    local x, y, way = visible.x + visible.width * 0.12, visible.y + visible.height * 0.4, visible.width * 0.1
    local before = m.vec3(camera.position)
    Tour.drag(x, y, way)
    Tour.waitFor('the table turned under the mouse', 2, function() return (camera.position - before):length() > 0.05 end)
    Tour.drag(x + way, y, -way)
    Tour.wait(1)
end

function Tour.landAt(x, z)
    return m.vec3(x, math.max(0, Tour.atoll.island.land:heightAt(x, z)), z)
end

function Tour.run()
    local atoll = Tour.atoll
    Tour.waitFor('the island shows', 5, function() return atoll.visit ~= nil end)
    local island, hud = atoll.island, atoll.hud
    Tour.turn()

    local place = Tour.landAt(0.22, 0.1)
    Tour.press(place, 1)
    Tour.waitFor('the land rose under the mouse', 2, function() return island.land:heightAt(0.22, 0.1) > place.y + 0.015 end)

    hud:pick('rain')
    Tour.press(Tour.landAt(0.2, -0.05), 3)
    Tour.waitFor('the rain turned the soil green', 8, function() return island.soil.green[Tour.cellAt(0.2, -0.05)] > 0.3 end)

    hud:pick('plant')
    local count = #island.plants.list
    Tour.press(Tour.landAt(-0.16, 0.06), 0.3)
    Tour.waitFor('a seed grew', 2, function() return #island.plants.list > count end)

    hud:pick('time')
    island.clock:set(22)
    Tour.waitFor('the night came', 2, function() return island.clock:darkness() == 1 end)
    Tour.waitFor('animals live on the island', 20, function() return #island.residents.list > 1 end)
    Tour.carry()
    log.info('The tour finished.')
    haylen.quit()
end

-- Takes an animal with a gamepad, carries it with the left stick and lets it go.
function Tour.carry()
    local screen, pad = Tour.atoll.screen, input.addGamepad({name = 'Tour', owner = Tour})
    local animal
    Tour.waitFor('an animal stands on the land', 10, function()
        local thing = screen.things:residentNear(m.vec3(0, 0, 0), 1)
        animal = thing and thing.resident
        return animal ~= nil
    end)

    screen.ring = m.vec3(animal.x, 0, animal.z)
    pad:write({buttons = {north = true}})
    Tour.waitFor('the gamepad took the animal', 1, function() return animal.held end)
    local x, z = animal.x, animal.z
    pad:write({buttons = {north = true}, axes = {leftX = x > 0 and -1 or 1}})
    Tour.waitFor('the stick carried the animal', 2, function() return (animal.x - x) ^ 2 + (animal.z - z) ^ 2 > 0.05 ^ 2 end)
    pad:write({})
    Tour.waitFor('the animal stands again', 1, function() return not animal.held end)
    pad:remove()
end

function Tour.cellAt(x, z)
    return require('life.grid').cellAt(x, z)
end

function Tour.start(atoll)
    Tour.atoll = atoll
    haylen.spawn(Tour.run, {owner = Tour})
end

return Tour
