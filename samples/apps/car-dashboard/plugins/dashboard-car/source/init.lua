-- Lua API of the plugin `dashboard-car`, which an app loads with `require('dashboard-car')`. It hands the car display of CarPlay the trips of the app and the guidance of the trip that drives, and tells the app what the driver does there.
local platform = require('haylen.platform')

local handle = platform.plugin('dashboard-car')
local car = {}

-- Whether the native part of the plugin runs on this platform, which only iOS loads.
function car.available()
    return handle.native
end

-- Hands over the trips that the button "Routes" of the car display previews, each `{id, name, summary, details, distance, seconds, latitude, longitude}`, with the distance in meters and the time in seconds. Answers `{connected}`, whether a car display shows now.
function car.setTrips(trips)
    return handle:call('setTrips', {trips = trips})
end

-- Starts the guidance of the trip `guidance.trip` with the list `guidance.maneuvers`, each `{kind, instruction, shortInstruction, road, distance, seconds, lanes, laneInstruction}`, where `kind` is `left`, `right` or `arrive` and each lane is `{angles, highlighted, preferred}` in degrees. Answers `{connected}`.
function car.startGuidance(guidance)
    return handle:call('startGuidance', guidance)
end

-- Tells the guidance where the car is, `{maneuver, distance, seconds, tripDistance, tripSeconds}`, where `maneuver` is the place in the list of the next maneuver and the rest is what remains to it and to the destination.
function car.updateGuidance(progress)
    handle:send('updateGuidance', progress)
end

-- Ends the guidance, as an arrival when `arrived` is true and as a cancellation otherwise. Answers `{connected}`.
function car.endGuidance(arrived)
    return handle:call('endGuidance', {arrived = arrived})
end

-- Calls `listener` with `{trip}` when the driver starts the trip of that id from its preview.
function car.onTripStarted(listener, options)
    return handle:on('tripStarted', listener, options)
end

-- Calls `listener` with `{direction}`, `in` or `out`, when the driver presses a zoom button of the map.
function car.onZoom(listener, options)
    return handle:on('zoom', listener, options)
end

-- Calls `listener` with `{}` when the driver or the system ends the guidance on the car display.
function car.onGuidanceEnded(listener, options)
    return handle:on('guidanceEnded', listener, options)
end

return car
