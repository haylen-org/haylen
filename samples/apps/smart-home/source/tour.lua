local accessibility = require('haylen.accessibility')
local haylen = require('haylen')
local log = require('haylen.log')
local timer = require('haylen.timer')
local ui = require('haylen.ui')

local Home = require('home')

local Tour = {}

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

-- Waits for the element of a label that shows, or for one that takes `action`, which may lie out of the sight of its scroll area.
function Tour.element(label, action)
    return Tour.waitFor(function()
        for _, item in ipairs(accessibility.elements()) do
            if item.label == label and not item.disabled and (action or (item.bounds.width > 0 and item.bounds.height > 0)) then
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

function Tour.activate(label, action)
    action = action or 'activate'
    accessibility.perform(Tour.element(label, action).id, action)
end

-- Picks a segment of the control that `group` labels. The segments are radio buttons under it, so a button with the same text elsewhere is left alone.
function Tour.pick(group, label)
    local segment = Tour.waitFor(function()
        local control
        for _, item in ipairs(accessibility.elements()) do
            if item.role == 'radioGroup' and item.label == group then
                control = item.id
            elseif control and item.parent == control and item.label == label then
                return item
            end
        end
    end, 'The control "' .. group .. '" did not show "' .. label .. '".')
    accessibility.perform(segment.id, 'activate')
end

function Tour.open(panel, id, label)
    Tour.activate(label)
    Tour.waitFor(function()
        local stack = panel.tabs.current
        return stack and stack.top and panel.tabs.selected == id and ui.screenState(stack.top) == 'shown'
    end, 'The panel did not open "' .. label .. '".')
end

function Tour.checkScenes(panel, home)
    local overview = panel.tabs.current.top
    Tour.activate('Fri energy')
    Tour.waitFor(function() return overview.day == Home.daysShown - 2 end, 'The chart did not select the requested day.')
    Tour.activate('Today energy')
    Tour.waitFor(function() return overview.day == Home.daysShown end, 'The chart did not return to today.')
    Tour.open(panel, 'scenes', 'Open scenes')
    Tour.activate('Away scene')
    Tour.waitFor(function() return home.scene == 'away' end, 'The Away scene did not apply.')
    assert(home:lightsOn() == 0 and home:unlockedDoors() == 0 and home.alarm == 'away')
    Tour.activate('Night scene')
    Tour.waitFor(function() return home.scene == 'night' end, 'The Night scene did not apply.')
    assert(home:lightsOn() == 2 and home.alarm == 'home')
    Tour.activate('Movie scene')
    Tour.waitFor(function() return home.scene == 'movie' end, 'The Movie scene did not apply.')
    assert(home.blinds == 0 and home:room('living').level == 15)
    Tour.activate('Arrive home scene')
    Tour.waitFor(function() return home.scene == 'home' end, 'The Arrive home scene did not apply.')
    assert(home:lightsOn() == 9 and home:unlockedDoors() == 1)
    Tour.open(panel, 'overview', 'Home')
    Tour.activate('Toggle living room lights')
    Tour.waitFor(function() return not home:room('living').on end, 'The lighting shortcut did not switch off the living room.')
    Tour.activate('Toggle climate')
    Tour.waitFor(function() return home.climate.mode == 'off' end, 'The climate shortcut did not switch off climate control.')
    Tour.activate('Toggle climate')
    Tour.waitFor(function() return home.climate.mode == 'heat' end, 'The climate shortcut did not restore heat mode.')
    Tour.activate('Toggle climate')
    Tour.waitFor(function() return home.climate.mode == 'off' end, 'The climate shortcut did not switch off again.')
    Tour.activate('Toggle blinds')
    Tour.waitFor(function() return home.blinds == 0 end, 'The blinds shortcut did not close the blinds.')
end

function Tour.checkRoomsAndClimate(panel, home)
    Tour.open(panel, 'rooms', 'Rooms')
    local kitchen = home:room('kitchen')
    Tour.activate('Kitchen warm light')
    Tour.waitFor(function() return kitchen.color == 'warm' and kitchen.on end, 'The kitchen did not change light color.')
    local level = kitchen.level
    Tour.activate('Kitchen brightness', 'increment')
    Tour.waitFor(function() return kitchen.level == level + 1 end, 'The kitchen did not change brightness.')
    Tour.activate('Kitchen lights')
    Tour.waitFor(function() return not kitchen.on end, 'The kitchen lights stayed on.')

    Tour.activate('Turn every light on')
    Tour.waitFor(function() return home:lightsOn() == 11 end, 'The button did not turn every light on.')
    Tour.activate('Turn every light off')
    Tour.waitFor(function() return home:lightsOn() == 0 end, 'The button did not turn every light off.')

    Tour.open(panel, 'climate', 'Climate')
    local target = home.climate.target
    Tour.activate('Raise target temperature')
    Tour.waitFor(function() return home.climate.target == target + 0.5 end, 'The thermostat did not raise the target.')
    Tour.activate('Lower target temperature')
    Tour.waitFor(function() return home.climate.target == target end, 'The thermostat did not lower the target.')
    Tour.pick('Climate mode', 'Auto')
    Tour.waitFor(function() return home.climate.mode == 'auto' end, 'The thermostat did not switch to automatic.')
    Tour.pick('Climate mode', 'Cool')
    Tour.waitFor(function() return home.climate.mode == 'cool' end, 'The thermostat did not switch to cooling.')
end

function Tour.checkSecurityAndEnergy(panel, home)
    Tour.open(panel, 'security', 'Security')
    Tour.activate('Front door locked')
    Tour.waitFor(function() return not home.locks[1].locked end, 'The front door did not unlock.')
    Tour.pick('Alarm mode', 'Home')
    Tour.waitFor(function() return home.alarm == 'home' end, 'The alarm did not arm in home mode.')
    Tour.pick('Alarm mode', 'Away')
    Tour.waitFor(function() return home.alarm == 'away' end, 'The alarm did not arm.')
    home:recordEntry(Home.events[1])
    Tour.element('Doorbell rang')

    Tour.open(panel, 'energy', 'Energy')
    Tour.element('Solar output')
    Tour.element('Household use')
    Tour.element('Grid exchange')
    local energy = panel.tabs.current.top
    Tour.activate('Mon energy')
    Tour.waitFor(function() return energy.day == 1 end, 'The week did not select its first day.')
    assert(#home.solarCurve == Home.slots and #home.usage == Home.slots and home:consumption() > 0)
end

function Tour.checkDevices(wall)
    local panel, home = wall.panel, wall.home
    Tour.open(panel, 'devices', 'Devices')
    Tour.activate('Open blinds')
    Tour.waitFor(function() return home.blinds == 100 end, 'The blinds did not open.')
    Tour.activate('Blinds position', 'decrement')
    Tour.waitFor(function() return home.blinds == 95 end, 'The blinds did not move to an intermediate position.')
    Tour.activate('Close blinds')
    Tour.waitFor(function() return home.blinds == 0 end, 'The blinds did not close.')
    Tour.activate('Play')
    Tour.waitFor(function() return wall.speaker.voice and wall.speaker.playing end, 'The speaker did not play the local track.')
    local volume = home.speaker.volume
    Tour.activate('Speaker volume', 'increment')
    Tour.waitFor(function() return wall.speaker.volume == volume + 1 end, 'The speaker volume did not change.')
    Tour.activate('Pause')
    Tour.waitFor(function() return not wall.speaker.playing end, 'The speaker did not pause.')
    Tour.activate('Pause cycle')
    Tour.waitFor(function() return not home.washer.running end, 'The washer did not pause.')
    Tour.activate('Resume cycle')
    Tour.waitFor(function() return home.washer.running end, 'The washer did not resume.')

    Tour.open(panel, 'overview', 'Home')
    Tour.activate('Play Courtyard')
    Tour.waitFor(function() return wall.speaker.playing end, 'The player card did not resume the track.')
    Tour.activate('Pause Courtyard')
    Tour.waitFor(function() return not wall.speaker.playing end, 'The player card did not pause the track.')
    local cursor = home.speaker.cursor
    Tour.activate('Track position', 'increment')
    Tour.waitFor(function() return home.speaker.cursor > cursor end, 'The speaker did not seek in the paused track.')
    Tour.activate('Toggle speaker')
    Tour.waitFor(function() return wall.speaker.playing end, 'The sound switch did not resume the track.')
end

-- Sends the home what the watch asks for while the page of the rooms shows, which follows it at once.
function Tour.checkWatch(panel, home)
    local house = haylen.autoloads.house
    Tour.open(panel, 'rooms', 'Rooms')
    local kitchen = home:room('kitchen')
    assert(not kitchen.on and not Tour.element('Kitchen lights').checked)
    local state = house:answer({id = 'tour', device = 'kitchen.lights', on = true})
    assert(kitchen.on and state.home.rooms[2].devices[1].on and state.glance.lightsOn == home:lightsOn())
    Tour.waitFor(function() return Tour.element('Kitchen lights').checked end, 'The page of the rooms did not follow the watch.')
    local revision = home.revision
    house:answer({id = 'tour', device = 'kitchen.lights', on = true})
    assert(home.revision == revision, 'A request that arrived twice changed the home twice.')
    house:answer({id = 'tour', device = 'kitchen.washer', on = false})
    assert(not home.washer.running, 'The watch did not pause the washer.')

    local restored = Home.new()
    restored:restore(home:choices())
    assert(restored:lightsOn() == home:lightsOn() and restored:unlockedDoors() == home:unlockedDoors() and restored.alarm == home.alarm)
    assert(restored.blinds == home.blinds and restored.climate.mode == home.climate.mode and not restored.washer.running)
end

function Tour.start(wall)
    haylen.spawn(function()
        local enabled = accessibility.treeEnabled()
        accessibility.setTreeEnabled(true)
        local panel, home = wall.panel, wall.home
        Tour.checkScenes(panel, home)
        Tour.checkRoomsAndClimate(panel, home)
        Tour.checkSecurityAndEnergy(panel, home)
        Tour.checkDevices(wall)
        Tour.checkWatch(panel, home)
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
        log.info('The Haylen Home tour verified the scenes, lighting, climate, security, energy, devices and requests of the watch.')
        haylen.quit()
    end, {owner = wall})
end

return Tour
