local accessibility = require('haylen.accessibility')
local haylen = require('haylen')
local log = require('haylen.log')
local scene = require('haylen.scene')
local timer = require('haylen.timer')
local ui = require('haylen.ui')

local Drive = require('drive')

local Tour = {}

function Tour.checkRoutes()
    local drive = Drive.new()
    assert(drive:distanceToTurn() == 800 and drive:distanceToDestination() == 12000)
    for index in ipairs(Drive.routes) do
        drive:startRoute(index)
        local distance = drive:distanceToDestination()
        local first = drive:distanceToTurn()
        assert(drive:advance(first + 10) == first + 10 and drive.segment == 2 and drive.segmentDistance == 10)
        assert(drive:distanceToDestination() == distance - first - 10)
        assert(drive:advance(distance) == distance - first - 10)
        assert(drive.arrived and drive:distanceToDestination() == 0)
    end

    drive:startRoute(1)
    drive:advance(790)
    local before = drive.energy
    for _ = 1, 20 do
        drive:update(1 / 60)
    end
    assert(drive.power < 0 and drive.energy > before, 'Braking should charge the battery.')

    drive:startRoute(1)
    drive:advance(drive:distanceToDestination() - 8)
    drive.speed, drive.acceleration = 3, 0
    for _ = 1, 480 do
        drive:update(1 / 60)
    end
    assert(drive.arrived and drive.speed == 0, 'The car should stop at the destination.')
    assert(math.abs(drive.consumption) < math.huge, 'The energy chart must stay finite on arrival.')
end

function Tour.waitFor(check, message)
    local deadline = haylen.elapsed() + 8
    repeat
        local result = check()
        if result then
            return result
        end
        timer.waitAsync(0.016):await()
    until haylen.elapsed() >= deadline
    error(message)
end

function Tour.activate(label)
    local control = Tour.waitFor(function()
        for _, element in ipairs(accessibility.elements()) do
            if element.label == label and not element.disabled and element.bounds.width > 0 and element.bounds.height > 0 and element.actions and #element.actions > 0 then
                return element
            end
        end
    end, 'The dashboard did not show the control "' .. label .. '".')
    accessibility.perform(control.id, 'activate')
end

function Tour.open(cockpit, label)
    local previous = cockpit.controls.tabs.selected
    Tour.activate(label)
    Tour.waitFor(function()
        local stack = cockpit.controls.tabs.current
        return stack and stack.top and cockpit.controls.tabs.selected ~= previous and ui.screenState(stack.top) == 'shown'
    end, 'The cockpit tab did not open for "' .. label .. '".')
end

function Tour.close(cockpit)
    Tour.activate('Close')
    Tour.waitFor(function() return cockpit.controls:home() end, 'The cockpit tab did not close.')
end

function Tour.checkControls(cockpit)
    local drive, controls, map = cockpit.drive, cockpit.controls, cockpit.panels.map
    local driver, passenger = controls.zones[1], controls.zones[2]
    Tour.waitFor(function() return drive.travelled > 0 and drive:charge() < 0.72 end, 'The driving simulation did not advance.')
    Tour.activate('Increase driver temperature')
    Tour.waitFor(function() return driver.setpoint == 22.5 end, 'The driver temperature did not change.')
    Tour.activate('Passenger seat heating')
    Tour.waitFor(function() return passenger.seat == 0 end, 'The passenger seat did not cycle from level three to off.')
    Tour.activate('Driver automatic climate')
    Tour.waitFor(function() return not driver.automatic end, 'The driver climate did not switch off.')

    Tour.activate('Zoom in')
    Tour.waitFor(function() return map.zoom > 1 end, 'The map did not zoom in.')
    Tour.activate('Zoom out')
    Tour.waitFor(function() return math.abs(map.zoom - 1) < 1e-9 end, 'The map did not zoom out.')
    Tour.activate('Change map orientation')
    Tour.waitFor(function() return map.northUp end, 'The map did not switch to north up.')
    Tour.open(cockpit, 'Choose destination')
    Tour.activate('Lakeside Park')
    Tour.waitFor(function() return drive.routeIndex == 2 and controls:home() end, 'The destination did not change.')
end

function Tour.checkMedia(cockpit)
    local media = cockpit.media
    Tour.open(cockpit, 'Music')
    Tour.activate('Play')
    Tour.waitFor(function() return media:playing() end, 'The music did not play.')
    Tour.activate('Next')
    Tour.waitFor(function() return media.index == 2 and media:playing() end, 'The next track did not play.')
    Tour.open(cockpit, 'Settings')
    Tour.waitFor(function() return cockpit.controls.tabs.selected == 'settings' end, 'The dock did not switch directly to settings.')
    assert(media:playing(), 'Changing the cockpit tab must keep the music playing.')
    Tour.open(cockpit, 'Music')
    Tour.activate('Pause')
    Tour.waitFor(function() return not media:playing() end, 'The music did not pause.')
    Tour.close(cockpit)

    Tour.open(cockpit, 'Phone')
    Tour.activate('Call Roadside Assistance')
    Tour.waitFor(function() return media.callState == 'connected' end, 'The simulated call did not connect.')
    Tour.activate('Hang up')
    Tour.waitFor(function() return media.callState == 'idle' end, 'The simulated call did not end.')
    Tour.close(cockpit)
end

function Tour.checkSettings(cockpit)
    local drive = cockpit.drive
    Tour.open(cockpit, 'Settings')
    Tour.activate('Increase cruise speed')
    Tour.waitFor(function() return drive.cruise == 105 end, 'The cruise target did not change.')
    Tour.activate('Eco mode')
    Tour.waitFor(function() return not drive.eco end, 'Eco mode did not switch off.')
    Tour.activate('Lane assist')
    Tour.waitFor(function() return not drive.laneAssist end, 'Lane assistance did not switch off.')
    Tour.activate('Wet road')
    Tour.waitFor(function() return drive.wet end, 'The road did not switch to wet.')
    Tour.activate('Pause driving')
    Tour.waitFor(function() return drive.paused end, 'The drive did not pause.')
    Tour.close(cockpit)

    local range = drive:range()
    Tour.open(cockpit, 'Apps')
    Tour.activate('Reset Trip A')
    Tour.waitFor(function() return drive.trip.distance == 0 end, 'The trip was not reset.')
    assert(drive:averageEfficiency() == nil and drive:range() == range, 'A trip reset must preserve the range estimate.')
    Tour.close(cockpit)
end

function Tour.start(cockpit)
    scene.spawn(cockpit, function()
        local enabled = accessibility.treeEnabled()
        accessibility.setTreeEnabled(true)
        Tour.checkRoutes()
        Tour.checkControls(cockpit)
        log.info('Dashboard tour verified driving, map and climate.')
        Tour.checkMedia(cockpit)
        log.info('Dashboard tour verified music and phone.')
        Tour.checkSettings(cockpit)
        accessibility.setTreeEnabled(enabled)
        log.info('Dashboard tour passed.')
        haylen.quit()
    end)
end

return Tour
