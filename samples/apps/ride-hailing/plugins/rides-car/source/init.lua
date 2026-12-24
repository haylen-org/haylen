-- Lua API of the plugin `rides-car`, which an app loads with `require('rides-car')`. It hands the car displays of CarPlay, Android Auto and Android Automotive OS the trips of the app and the guidance of the trip that drives, and tells the app what the driver does there.
local bridge = require('haylen.bridge')

local handle = bridge.plugin('rides-car')
local car = {}

-- The ids of the displays of the car that show the map of the app, which the engine lists among its displays while the car shows them, so the app opens an output on each and draws its map there: on CarPlay the car display, under the map template of the app, the Dashboard and the instrument cluster of a car that has one, and on Android Auto and Android Automotive OS the car display, under the navigation template of the app.
car.displays = {carplay = 'rides-car.carplay', dashboard = 'rides-car.dashboard', cluster = 'rides-car.cluster', androidAuto = 'rides-car.androidAuto'}

-- Whether the native part of the plugin runs on this platform, which iOS and Android load.
function car.available()
    return handle.native
end

-- Hands over the trips that the button "Routes" of the car display previews, each `{id, name, summary, details, distance, seconds, latitude, longitude}`, with the distance in meters and the time in seconds. Answers `{connected}`, whether a car display shows now.
function car.setTripsAsync(trips)
    return handle:callAsync('setTrips', {trips = trips})
end

-- Starts the guidance of the trip `guidance.trip` with the list `guidance.maneuvers`, each `{kind, instruction, shortInstruction, road, distance, seconds, lanes, laneInstruction}`, where `kind` is `left`, `right` or `arrive` and each lane is `{angles, highlighted, preferred}` in degrees. Answers `{connected}`.
function car.startGuidanceAsync(guidance)
    return handle:callAsync('startGuidance', guidance)
end

-- Hands over the images of the buttons that the car draws over the map, `images` a list of `{name, style, png}` with the bytes of a PNG file of `scale` pixels in a point for each button and each style, `light` or `dark`. The names are `zoomIn`, `zoomOut`, `pan`, `routes`, `close`, `recenter` and `end`, and a button shows once its images arrived. Answers `{connected}`.
function car.setButtonImagesAsync(scale, images)
    local list = {}
    for index, image in ipairs(images) do
        list[index] = {name = image.name, style = image.style, png = bridge.bytes(image.png)}
    end
    return handle:callAsync('setButtonImages', {scale = scale, images = list})
end

-- Tells the guidance where the car is, `{maneuver, distance, seconds, tripDistance, tripSeconds}`, where `maneuver` is the place in the list of the next maneuver and the rest is what remains to it and to the destination.
function car.updateGuidance(progress)
    handle:send('updateGuidance', progress)
end

-- Ends the guidance, as an arrival when `arrived` is true and as a cancellation otherwise. Android Auto and Android Automotive OS end a navigation the same way for both. Answers `{connected}`.
function car.endGuidanceAsync(arrived)
    return handle:callAsync('endGuidance', {arrived = arrived})
end

-- Calls `listener` with `{trip}` when the driver starts the trip of that id from its preview.
function car.onTripStarted(listener, options)
    return handle:on('tripStarted', listener, options)
end

-- Calls `listener` with `{direction}`, `in` or `out`, when the driver presses a zoom button of the map, and with `{factor}`, the zoom from the step before, when the driver pinches the map of Android Auto or Android Automotive OS or taps it twice.
function car.onZoom(listener, options)
    return handle:on('zoom', listener, options)
end

-- Calls `listener` with `{direction}`, `in` or `out`, when the car zooms the map of its instrument cluster, such as with a control on the wheel.
function car.onClusterZoom(listener, options)
    return handle:on('clusterZoom', listener, options)
end

-- Calls `listener` with `{trip}` when the driver previews the trip of that id, and with `{}` when the previews close, so the map shows the trip that the driver looks at.
function car.onPreview(listener, options)
    return handle:on('preview', listener, options)
end

-- Calls `listener` with `{}` when the driver leaves the panning of the map with `Done`, so the map follows the car again.
function car.onRecenter(listener, options)
    return handle:on('recenter', listener, options)
end

-- Calls `listener` with `{}` when the driver or the system ends the guidance on the car display.
function car.onGuidanceEnded(listener, options)
    return handle:on('guidanceEnded', listener, options)
end

return car
