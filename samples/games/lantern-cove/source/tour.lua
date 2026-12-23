-- The automatic run of the headless platform: it plays a short voyage through the actions of the player, lights the beacon on the hill and one of an islet, meets the crabs of a night and quits, so an unattended run checks the whole game. A step that takes too long fails the run.
local haylen = require('haylen')
local input = require('haylen.input')
local log = require('haylen.log')
local m = require('haylen.math')
local timer = require('haylen.timer')

local config = require('config')

local Tour = {}

-- The seconds between two looks at where the player is.
Tour.beat = 0.05

function Tour.fail(what)
    local player = Tour.voyage.cove.player.position
    error(string.format('The tour could not %s. The player stands at %.1f, %.1f, %.1f.', what, player.x, player.y, player.z), 0)
end

-- Waits until the check answers true, and calls `act` with the seconds that went by before every look.
function Tour.waitFor(what, seconds, check, act)
    local passed = 0
    while not check() do
        if passed > seconds then
            Tour.fail(what)
        end
        if act then
            act(passed)
        end
        timer.waitAsync(Tour.beat, {owner = Tour}):await()
        passed = passed + Tour.beat
    end
end

function Tour.press(action)
    input.setVirtualButton(action, true)
    timer.waitAsync(Tour.beat, {owner = Tour}):await()
    input.setVirtualButton(action, false)
    timer.waitAsync(Tour.beat, {owner = Tour}):await()
end

-- Does what the prompt offers once it is the expected one.
function Tour.act(prompt)
    log.info(string.format('The tour waits to do "%s".', prompt))
    Tour.waitFor('do "' .. prompt .. '"', 5, function() return Tour.voyage.cove.prompt == prompt end)
    Tour.press('act')
end

function Tour.distance(x, z)
    local player = Tour.voyage.cove.player.position
    return math.sqrt((player.x - x) ^ 2 + (player.z - z) ^ 2)
end

-- Holds the stick toward a point as the camera looks, and jumps when something stops the player.
function Tour.walk(x, z, near)
    local cove = Tour.voyage.cove
    local last, since = cove.player.position, 0
    Tour.waitFor(string.format('walk to %.1f, %.1f', x, z), 40, function() return Tour.distance(x, z) < near end, function(passed)
        local position = cove.player.position
        local toward = m.vec3(x - position.x, 0, z - position.z):normalized()
        local right, ahead = cove.view:ground()
        input.setVirtualStick('move', toward:dot(right), -toward:dot(ahead))
        if passed - since > 1 then
            if position:distance(last) < 0.5 then
                input.setVirtualButton('jump', true)
            end
            last, since = position, passed
        else
            input.setVirtualButton('jump', false)
        end
    end)
    input.clearVirtual()
end

function Tour.walkPath(path, from, to)
    for index = from, to, from < to and 1 or -1 do
        Tour.walk(path[index][1], path[index][2], 1.4)
    end
end

-- Steers the boat over its bow until the prompt offers to go ashore.
function Tour.sail(x, z)
    local cove = Tour.voyage.cove
    local function arrived() return Tour.distance(x, z) < 22 and cove.prompt == 'land' end
    Tour.waitFor(string.format('sail to %.1f, %.1f', x, z), 90, arrived, function()
        local position, bow = cove.boat.position, cove.boat:forward()
        local turn = m.wrapAngle(math.atan(x - position.x, position.z - z) - math.atan(bow.x, -bow.z))
        input.setVirtualStick('move', m.clamp(turn * 1.5, -1, 1), math.abs(turn) < 0.7 and -1 or -0.3)
    end)
    input.clearVirtual()
end

function Tour.takeBarrel()
    local cove = Tour.voyage.cove
    for _, barrel in ipairs(cove.barrels) do
        if barrel:isFree() then
            Tour.walk(barrel.position.x, barrel.position.z, 1.2)
            Tour.act('take')
            return
        end
    end
    Tour.fail('find a barrel')
end

function Tour.expectLit(count)
    timer.waitAsync(1, {owner = Tour}):await()
    if Tour.voyage.cove:litCount() ~= count then
        Tour.fail('light beacon ' .. count)
    end
    log.info(string.format('The tour lit beacon %d.', count))
end

function Tour.lightHill()
    local path, hill = config.paths[1], config.beacons[1]
    Tour.takeBarrel()
    Tour.walkPath(path, 3, #path)
    Tour.walk(hill.x, hill.z, config.beacon.reach - 0.3)
    Tour.act('light')
    Tour.expectLit(1)
    Tour.walkPath(path, #path, 3)
end

function Tour.lightIslet()
    local dock, islet = config.dock, config.beacons[4]
    Tour.takeBarrel()
    Tour.walkPath(config.paths[1], 3, 1)
    Tour.walk(dock.x, dock.z, 0.8)
    Tour.act('stow')
    Tour.act('board')
    Tour.sail(islet.x, islet.z)
    Tour.act('land')
    Tour.walk(islet.x, islet.z, config.beacon.reach - 0.3)
    Tour.act('light')
    Tour.expectLit(2)
end

-- Goes back to the camp at night and strikes the first crab that comes near.
function Tour.meetCrabs()
    local cove = Tour.voyage.cove
    cove.cycle:begin('night')
    cove.player:wakeAt(config.start.x, config.start.z)
    Tour.waitFor('strike a crab', 60, function() return cove.raid.beaten > 0 end, function()
        if cove.raid:nearestTo(cove.player.position, config.player.strikeReach) then
            Tour.press('strike')
        end
    end)
    log.info('The tour beat a crab.')
    cove.cycle:skipToDawn()
    Tour.waitFor('see the crabs dig themselves in', 5, function() return cove.raid:count() == 0 end)
end

function Tour.start(voyage)
    Tour.voyage = voyage
    haylen.spawn(function()
        while not voyage.mode do
            timer.waitAsync(Tour.beat, {owner = Tour}):await()
        end
        voyage:change(voyage.play)
        timer.waitAsync(2, {owner = Tour}):await()
        Tour.lightHill()
        Tour.lightIslet()
        Tour.meetCrabs()
        log.info('The tour finished.')
        haylen.quit()
    end, {owner = Tour})
end

return Tour
