local accessibility = require('haylen.accessibility')
local haylen = require('haylen')
local log = require('haylen.log')
local scene = require('haylen.scene')
local timer = require('haylen.timer')
local ui = require('haylen.ui')

local Home = require('home')

local Tour = {}

local function waitFor(check, message)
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

local function element(label, action)
    return waitFor(function()
        for _, item in ipairs(accessibility.elements()) do
            if item.label == label and not item.disabled and item.bounds.width > 0 and item.bounds.height > 0 then
                if not action then
                    return item
                end
                for _, available in ipairs(item.actions or {}) do
                    if available == action then
                        return item
                    end
                end
            end
        end
    end, 'The panel did not show "' .. label .. '".')
end

local function activate(label, action)
    action = action or 'activate'
    accessibility.perform(element(label, action).id, action)
end

local function open(panel, id, label)
    activate(label)
    waitFor(function()
        local stack = panel.tabs.current
        return stack and stack.top and panel.tabs.selected == id and ui.screenState(stack.top) == 'shown'
    end, 'The panel did not open "' .. label .. '".')
end

local function checkScenes(panel, home)
    local overview = panel.tabs.current.top
    activate('Fri energy')
    waitFor(function() return overview.day == 3 end, 'The chart did not select the requested day.')
    activate('Today energy')
    waitFor(function() return overview.day == Home.daysShown end, 'The chart did not return to today.')
    open(panel, 'scenes', 'Open scenes')
    activate('Away scene')
    waitFor(function() return home.scene == 'away' end, 'The Away scene did not apply.')
    assert(home:lightsOn() == 0 and home:unlockedDoors() == 0 and home.alarm == 'away')
    activate('Night scene')
    waitFor(function() return home.scene == 'night' end, 'The Night scene did not apply.')
    assert(home:lightsOn() == 2 and home.alarm == 'home')
    activate('Movie scene')
    waitFor(function() return home.scene == 'movie' end, 'The Movie scene did not apply.')
    assert(home.blinds == 0 and home:room('living').level == 15)
    activate('Arrive home scene')
    waitFor(function() return home.scene == 'home' end, 'The Arrive home scene did not apply.')
    assert(home:lightsOn() == 9 and home:unlockedDoors() == 1)
    open(panel, 'overview', 'Home')
    activate('Toggle living room lights')
    waitFor(function() return not home:room('living').on end, 'The lighting shortcut did not switch off the living room.')
    activate('Toggle climate')
    waitFor(function() return home.climate.mode == 'off' end, 'The climate shortcut did not switch off climate control.')
    activate('Toggle climate')
    waitFor(function() return home.climate.mode == 'heat' end, 'The climate shortcut did not restore heat mode.')
    activate('Toggle climate')
    waitFor(function() return home.climate.mode == 'off' end, 'The climate shortcut did not switch off again.')
    activate('Toggle blinds')
    waitFor(function() return home.blinds == 0 end, 'The blinds shortcut did not close the blinds.')
end

local function checkRoomsAndClimate(panel, home)
    open(panel, 'rooms', 'Rooms')
    local kitchen = home:room('kitchen')
    activate('Kitchen warm light')
    waitFor(function() return kitchen.color == 'warm' and kitchen.on end, 'The kitchen did not change light color.')
    local level = kitchen.level
    activate('Kitchen brightness', 'increment')
    waitFor(function() return kitchen.level == level + 1 end, 'The kitchen did not change brightness.')
    activate('Kitchen lights')
    waitFor(function() return not kitchen.on end, 'The kitchen lights stayed on.')

    open(panel, 'climate', 'Climate')
    local target = home.climate.target
    activate('Raise target temperature')
    waitFor(function() return home.climate.target == target + 0.5 end, 'The thermostat did not raise the target.')
    activate('Lower target temperature')
    waitFor(function() return home.climate.target == target end, 'The thermostat did not lower the target.')
    activate('Climate mode', 'decrement')
    waitFor(function() return home.climate.mode == 'auto' end, 'The thermostat did not switch to automatic.')
    activate('Climate mode', 'decrement')
    waitFor(function() return home.climate.mode == 'cool' end, 'The thermostat did not switch to cooling.')
end

local function checkSecurityAndEnergy(panel, home)
    open(panel, 'security', 'Security')
    activate('Front door locked')
    waitFor(function() return not home.locks[1].locked end, 'The front door did not unlock.')
    activate('Alarm mode', 'increment')
    waitFor(function() return home.alarm == 'home' end, 'The alarm did not arm in home mode.')
    activate('Alarm mode', 'increment')
    waitFor(function() return home.alarm == 'away' end, 'The alarm did not arm.')
    home:recordEntry(Home.events[1])
    element('Doorbell rang')

    open(panel, 'energy', 'Energy')
    element('Solar output')
    element('Household use')
    element('Grid exchange')
    assert(#home.solarCurve == 96 and #home.usage == 96 and home:consumption() > 0)
end

local function checkDevices(wall)
    local panel, home = wall.panel, wall.home
    open(panel, 'devices', 'Devices')
    activate('Open blinds')
    waitFor(function() return home.blinds == 100 end, 'The blinds did not open.')
    activate('Blinds position', 'decrement')
    waitFor(function() return home.blinds == 95 end, 'The blinds did not move to an intermediate position.')
    activate('Close blinds')
    waitFor(function() return home.blinds == 0 end, 'The blinds did not close.')
    activate('Play')
    waitFor(function() return wall.speaker.voice and wall.speaker.playing end, 'The speaker did not play the local track.')
    local volume = home.speaker.volume
    activate('Speaker volume', 'increment')
    waitFor(function() return wall.speaker.volume == volume + 1 end, 'The speaker volume did not change.')
    activate('Pause')
    waitFor(function() return not wall.speaker.playing end, 'The speaker did not pause.')
    activate('Pause cycle')
    waitFor(function() return not home.washer.running end, 'The washer did not pause.')
    activate('Resume cycle')
    waitFor(function() return home.washer.running end, 'The washer did not resume.')

    open(panel, 'overview', 'Home')
    activate('Play Courtyard')
    waitFor(function() return wall.speaker.playing end, 'The player card did not resume the track.')
    activate('Pause Courtyard')
    waitFor(function() return not wall.speaker.playing end, 'The player card did not pause the track.')
    local cursor = home.speaker.cursor
    activate('Track position', 'increment')
    waitFor(function() return home.speaker.cursor > cursor end, 'The speaker did not seek in the paused track.')
    activate('Toggle speaker')
    waitFor(function() return wall.speaker.playing end, 'The sound switch did not resume the track.')
end

function Tour.start(wall)
    scene.spawn(wall, function()
        local enabled = accessibility.treeEnabled()
        accessibility.setTreeEnabled(true)
        local panel, home = wall.panel, wall.home
        checkScenes(panel, home)
        checkRoomsAndClimate(panel, home)
        checkSecurityAndEnergy(panel, home)
        checkDevices(wall)
        local house = Home.new()
        local first = house.dailyEnergy[1]
        house.minute = Home.minutesPerDay - 1
        house:update(2)
        assert(house.dailyEnergy[1] ~= first and house.dailyEnergy[Home.daysShown] < 1)
        house:update(house.washer.left / Home.minutesPerSecond)
        assert(not house.washer.running and house.washer.left == 0)
        house:toggleWasher()
        assert(house.washer.running and house.washer.left == house.washer.total)
        accessibility.setTreeEnabled(enabled)
        log.info('The Haylen Home tour verified the scenes, lighting, climate, security, energy and devices.')
        haylen.quit()
    end)
end

return Tour
