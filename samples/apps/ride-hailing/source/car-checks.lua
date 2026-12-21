-- The checks of the car displays that the automatic run of the headless platform makes, where no car connects: the trips and the guidance that the plugin `rides-car` receives, the camera of the car map, the names of the streets that stay where they are while the car turns, the zoom of the buttons and of a pinch, the images of the buttons and the maps that draw on the outputs of the displays of the car.
local graphics = require('haylen.graphics')
local haylen = require('haylen')
local log = require('haylen.log')
local scene = require('haylen.scene')
local timer = require('haylen.timer')

local CarButtons = require('car-buttons')
local CarDisplay = require('car-display')
local CarDrive = require('car-drive')
local CarGuidance = require('car-guidance')
local CarMap = require('car-map')
local City = require('city')
local Places = require('data.places')
local Rides = require('rides')

local CarChecks = {}

-- The car display of the checks: a target of 1600 by 960 pixels at 2 pixels in a point, whose free part leaves the panel of CarPlay on its left.
CarChecks.width, CarChecks.height, CarChecks.scale = 1600, 960, 2
CarChecks.area = {x = 300, y = 0, width = 500, height = 480}
CarChecks.frame = 1 / 60

-- A plugin `rides-car` that records the calls of the app and keeps the listeners, so a check plays the driver.
function CarChecks.recordingCar()
    local car = {calls = {}, listeners = {}}
    function car.available() return true end
    function car.setTripsAsync(trips) car.calls[#car.calls + 1] = {name = 'setTrips', trips = trips} end
    function car.startGuidanceAsync(guidance) car.calls[#car.calls + 1] = {name = 'startGuidance', guidance = guidance} end
    function car.updateGuidance(progress) car.calls[#car.calls + 1] = {name = 'updateGuidance', progress = progress} end
    function car.endGuidanceAsync(arrived) car.calls[#car.calls + 1] = {name = 'endGuidance', arrived = arrived} end
    function car.setButtonImagesAsync(scale, images) car.calls[#car.calls + 1] = {name = 'setButtonImages', scale = scale, images = images} end
    function car.onTripStarted(listener) car.listeners.tripStarted = listener end
    function car.onGuidanceEnded(listener) car.listeners.guidanceEnded = listener end
    return car
end

-- Returns the last call of a name that the plugin received.
function CarChecks.lastCall(car, name)
    for index = #car.calls, 1, -1 do
        if car.calls[index].name == name then
            return car.calls[index]
        end
    end
end

-- Drives the car until `done` returns true, in frames of the checks, and lays out the map of the car display with each frame when there is one.
function CarChecks.driveUntil(drive, guidance, map, done)
    for _ = 1, 60 * 600 do
        if done() then
            return
        end
        drive:update(CarChecks.frame)
        guidance:update(CarChecks.frame)
        if map then
            map:layout(CarChecks.frame, CarChecks.width, CarChecks.height, CarChecks.scale, CarChecks.area)
        end
    end
    error('The car did not get where the check drives it.')
end

-- The trips go from the corner of the car to the saved places and to a station, a museum and a stadium, the guidance turns a trip into its turns and its arrival, and the trips start again from the destination.
function CarChecks.checkGuidance(owner)
    local here = Places.here.corner
    local drive = CarDrive(here[1], here[2])
    local car = CarChecks.recordingCar()
    local guidance = CarGuidance(owner, drive, car)
    local trips = car.calls[1]
    assert(#car.calls == 1 and trips.name == 'setTrips' and #trips.trips == #CarGuidance.destinations(), 'The car display must receive a trip to every destination and no guidance yet.')
    local home = trips.trips[1]
    assert(home.id == 1 and home.name == 'Home' and home.distance > 0 and home.seconds > 0, 'The first trip must go home.')
    assert(home.summary == 'Via Ash Street and Hill Street' and home.details == '1 turn', 'The trip home must name its streets and its turn.')

    car.listeners.tripStarted({trip = 1})
    guidance:update(CarChecks.frame)
    local started = CarChecks.lastCall(car, 'startGuidance')
    assert(started and started.guidance.trip == 1 and #started.guidance.maneuvers == 2, 'The trip home must start its guidance with its turn and its arrival.')
    local turn, arrival = started.guidance.maneuvers[1], started.guidance.maneuvers[2]
    assert(turn.kind == 'left' and turn.road == 'Hill Street' and turn.instruction == 'Turn left onto Hill Street', 'A car that drives west and turns south turns left.')
    assert(turn.lanes[1].highlighted == -90 and turn.lanes[1].preferred and turn.laneInstruction == 'Use the left lane', 'The lane of the turn must show.')
    assert(arrival.kind == 'arrive' and arrival.instruction == 'Arrive at Home' and not arrival.lanes, 'The last maneuver must arrive at the place.')
    assert(math.abs(turn.distance + arrival.distance - home.distance) < 1e-6, 'The maneuvers must cover the whole trip.')

    local updates = #car.calls
    guidance:update(CarGuidance.interval * 0.5)
    assert(#car.calls == updates, 'The progress must wait for its interval.')
    CarChecks.driveUntil(drive, guidance, nil, function() return drive.segment == 2 end)
    local progress = CarChecks.lastCall(car, 'updateGuidance').progress
    assert(progress.maneuver == 2 and progress.distance <= arrival.distance + 1e-6, 'A new maneuver must reach the car display at once.')

    CarChecks.driveUntil(drive, guidance, nil, function() return guidance.guidedTrip == nil end)
    local ended = CarChecks.lastCall(car, 'endGuidance')
    assert(ended and ended.arrived, 'The arrival must end the guidance.')
    local column, row = drive.column, drive.row
    assert(column == Places.saved[1].corner[1] and row == Places.saved[1].corner[2], 'The car must wait at the destination.')
    local after = CarChecks.lastCall(car, 'setTrips')
    assert(#after.trips == #trips.trips - 1 and after.trips[1].id == 2, 'The trips must start again from home, without the trip there.')

    -- A driver who ends the guidance halfway stops the car at the next corner, from where the trips start.
    car.listeners.tripStarted({trip = 2})
    guidance:update(CarChecks.frame)
    CarChecks.driveUntil(drive, guidance, nil, function() return drive.travelled > 50 end)
    car.listeners.guidanceEnded({})
    CarChecks.driveUntil(drive, guidance, nil, function() return drive.arrived end)
    assert(guidance.guidedTrip == nil and drive.column and drive.row, 'An ended guidance must stop the car at a corner.')
    log.info('The guidance of the car display checks passed.')
end

-- The camera keeps the car at its height in the middle of the free part with the road ahead up, glides when the free part changes, turns smoothly with the car, closes in on a turn, shows a whole previewed trip north up and crosses to night.
function CarChecks.checkMap(owner)
    local here = Places.here.corner
    local drive = CarDrive(here[1], here[2])
    local car = CarChecks.recordingCar()
    local guidance = CarGuidance(owner, drive, car)
    local map = CarMap(drive, {zoom = 1}, guidance)
    local area, width, height, scale = CarChecks.area, CarChecks.width, CarChecks.height, CarChecks.scale
    car.listeners.tripStarted({trip = 1})
    guidance:update(CarChecks.frame)
    CarChecks.driveUntil(drive, guidance, map, function() return drive.travelled > 30 end)
    local carX, carY = (area.x + area.width * 0.5) * scale, area.height * scale * CarMap.carHeight
    local x, y = map:project(drive.x, drive.y)
    assert(math.abs(x - carX) < 1e-3 and math.abs(y - carY) < 1e-3, 'The car must sit in the middle of the free part at its height there.')
    local aheadX, aheadY = map:project(drive.x + drive.headingX * 100, drive.y + drive.headingY * 100)
    assert(math.abs(aheadX - x) < 1 and aheadY < y, 'The road ahead must point up the display.')
    assert(map.labelCount >= 2, 'The map must name the streets around the car.')
    for index = 1, map.labelCount do
        local label = map.labels[index]
        assert(map:inArea(label.x, label.y, 0), 'A street name must stay clear of the panels.')
        local rotation = (label.rotation + math.pi) % (math.pi * 2) - math.pi
        assert(math.abs(rotation) <= math.pi * 0.5 + CarMap.flipMargin + 1e-6, 'A street name must never read upside down.')
    end

    -- The free part of the display grows when CarPlay hides its bar, and the camera glides there instead of jumping.
    map:layout(CarChecks.frame, width, height, scale, {x = 300, y = 0, width = 500, height = 600})
    assert(map.areaHeight > area.height * scale and map.areaHeight < 600 * scale, 'The camera must glide to the new free part of the display.')
    for _ = 1, 120 do
        map:layout(CarChecks.frame, width, height, scale, area)
    end

    -- Near the turn, the camera closes in and keeps the turn in the free part, ahead of the car, and the turn turns the camera over several frames.
    CarChecks.driveUntil(drive, guidance, map, function() return drive:distanceToTurn() < 120 end)
    for _ = 1, 30 do
        map:layout(CarChecks.frame, width, height, scale, area)
    end
    local distance = drive:distanceToTurn()
    local turnX, turnY = map:project(drive.x + drive.headingX * distance, drive.y + drive.headingY * distance)
    assert(map:inArea(turnX, turnY, 0) and turnY < carY and map.units < CarMap.straightUnits, 'The camera must close in on the turn ahead and keep it in view.')
    local before = map.angle
    CarChecks.driveUntil(drive, guidance, map, function() return drive.segment == 2 end)
    drive:update(CarChecks.frame)
    map:layout(CarChecks.frame, width, height, scale, area)
    local turned = (map.angle - before + math.pi) % (math.pi * 2) - math.pi
    assert(math.abs(turned) < math.pi * 0.25, 'The camera must turn smoothly with the car.')

    -- A preview shows its whole trip north up in the free part, and the camera comes back to the car once it closes.
    map:preview(3)
    for _ = 1, 240 do
        map:layout(CarChecks.frame, width, height, scale, area)
    end
    assert(map.overview == 1, 'The camera must reach the preview.')
    local trip = guidance.routes[3]
    for index = 1, #trip, 2 do
        local cornerX, cornerY = map:project(trip[index], trip[index + 1])
        assert(map:inArea(cornerX, cornerY, 0), 'The whole trip must show in the free part of the display.')
    end
    local northX, northY = map:project(0, -100)
    local originX, originY = map:project(0, 0)
    assert(math.abs(northX - originX) < 1e-3 and northY < originY, 'A preview must show north up.')
    map:preview(nil)
    for _ = 1, 240 do
        drive:update(CarChecks.frame)
        map:layout(CarChecks.frame, width, height, scale, area)
    end
    x, y = map:project(drive.x, drive.y)
    assert(map.overview == 0 and math.abs(x - carX) < 1e-3 and math.abs(y - carY) < 1e-3, 'The camera must follow the car again.')

    map:blend(CarChecks.frame, 'light')
    assert(map.night == 0 and tostring(map.colors.ground) == CarMap.palettes.day.ground, 'The first frame must take the appearance of the display at once.')
    map:blend(CarMap.nightSeconds * 0.5, 'dark')
    assert(math.abs(map.night - 0.5) < 1e-6, 'Night must cross in over its time.')
    map:blend(CarMap.nightSeconds, 'dark')
    assert(map.night == 1 and tostring(map.colors.ground) == CarMap.palettes.night.ground, 'The night colors must arrive.')
    log.info('The camera of the car map checks passed.')
end

-- Compares consecutive frames while the car drives a trip with its turn: a name that shows in two frames in a row keeps its place in the city, so it moves only with the map, a name that lost its place stays hidden for a moment before it shows at its new place, and the camera turns a quarter turn in the meantime.
function CarChecks.checkLabels(owner)
    local here = Places.here.corner
    local drive = CarDrive(here[1], here[2])
    local car = CarChecks.recordingCar()
    local guidance = CarGuidance(owner, drive, car)
    local map = CarMap(drive, {zoom = 1}, guidance)
    car.listeners.tripStarted({trip = 1})
    guidance:update(CarChecks.frame)
    CarChecks.driveUntil(drive, guidance, map, function() return drive:distanceToTurn() < 150 end)

    local before, after = {}, {}
    local hidden, moves, frames, shown, turned = {}, 0, 0, 0, 0
    local angle = map.angle
    CarChecks.driveUntil(drive, guidance, map, function()
        frames = frames + 1
        turned = turned + math.abs((map.angle - angle + math.pi) % (math.pi * 2) - math.pi)
        angle = map.angle
        shown = shown + map.labelCount
        for index = 1, map.labelCount do
            local label = map.labels[index]
            local anchor = map.anchors[label.text]
            local previous = before[label.text]
            if previous then
                assert(previous.anchor == anchor, 'The name "' .. label.text .. '" moved between two frames while it still fit.')
            elseif hidden[label.text] then
                assert(frames - hidden[label.text] >= CarMap.relocateDelay / CarChecks.frame - 1, 'The name "' .. label.text .. '" came back before its wait.')
                moves = moves + 1
            end
            after[label.text] = after[label.text] or {}
            after[label.text].anchor = anchor
        end
        for text in pairs(before) do
            if not after[text] then
                hidden[text] = frames
            end
        end
        before, after = after, before
        for text in pairs(after) do
            after[text] = nil
        end
        return drive.segment == 2 and drive:distanceToTurn() < 150
    end)
    assert(turned > math.pi * 0.4, 'The camera must turn with the car while the names stay.')
    assert(shown / frames >= 2, 'The map must name streets while the car turns.')
    assert(moves <= frames * CarChecks.frame * 0.5, 'The names must move only when they no longer fit.')
    log.info(string.format('The names of the car map kept their places over %d frames of the turn, with %d moves.', frames, moves))
end

-- Waits for `check` to return a value, for a few seconds, in a coroutine of the scene.
function CarChecks.waitFor(check, message)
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

-- The engine renders an image of every button of the car display for the day and the night at the scale of the display, and the plugin receives each as a PNG file.
function CarChecks.checkButtons(display)
    local buttons = display.buttons
    local recorder = CarChecks.recordingCar()
    local car = buttons.car
    buttons.car = recorder
    buttons:request(2)
    local call = CarChecks.waitFor(function() return recorder.calls[1] end, 'The car display did not receive the images of its buttons.')
    buttons.car = car
    assert(call.name == 'setButtonImages' and call.scale == 2 and #call.images == #CarButtons.buttons * #CarButtons.styles, 'Every button needs an image for the day and one for the night.')

    local kinds, seen = {}, {}
    for _, button in ipairs(CarButtons.buttons) do
        kinds[button.name] = CarButtons.kinds[button.kind]
    end
    for _, image in ipairs(call.images) do
        local decoded = graphics.decodeImage(image.png)
        local side = kinds[image.name].points * 2
        assert(decoded.width == side and decoded.height == side, 'A button image must take the size of its kind at the scale of the car display.')
        seen[image.name .. '.' .. image.style] = true
    end
    for _, button in ipairs(CarButtons.buttons) do
        for _, style in ipairs(CarButtons.styles) do
            assert(seen[button.name .. '.' .. style], 'The image of the button "' .. button.name .. '" is missing for the style "' .. style .. '".')
        end
    end
    log.info('The images of the buttons of the car display checks passed.')
end

-- The maps of the car display, the Dashboard and the instrument cluster of CarPlay and of the car display of Android Auto draw their city, the car and the names into outputs of their displays, each laid out for its own display, by night and by day, and the car display shows a trip that the driver previews while the Dashboard keeps following the car.
function CarChecks.checkDraws(display)
    local views = display.views
    local outputs = {
        {id = 0, shown = true, scale = 2, appearance = 'dark', target = graphics.newRenderTarget(1600, 960), workArea = {x = 300, y = 0, width = 500, height = 480}},
        {id = 0, shown = true, scale = 2, appearance = 'dark', target = graphics.newRenderTarget(560, 480), workArea = {x = 0, y = 0, width = 280, height = 240}},
        {id = 0, shown = true, scale = 3, appearance = 'dark', target = graphics.newRenderTarget(900, 600), workArea = {x = 0, y = 40, width = 300, height = 160}},
        {id = 0, shown = true, scale = 1, appearance = 'dark', target = graphics.newRenderTarget(1280, 720), workArea = {x = 120, y = 0, width = 1160, height = 720}},
    }
    assert(#views == #outputs, 'The car display, the Dashboard and the instrument cluster of CarPlay and the car display of Android Auto must each have a map.')
    for index, view in ipairs(views) do
        view.output = outputs[index]
    end
    local start = haylen.elapsed()
    CarChecks.waitFor(function()
        for _, view in ipairs(views) do
            if view.map.night ~= 1 then
                return false
            end
        end
        return haylen.elapsed() > start + 0.5
    end, 'The maps of the car did not draw by night.')
    for _, view in ipairs(views) do
        local target = view.output.target
        assert(view.map.width == target.width and view.map.height == target.height, 'The map of "' .. view.display .. '" must lay out for its own display.')
        assert(view.map.labelCount >= 1, 'The map of "' .. view.display .. '" must name the streets around the car.')
    end

    local carMap, dashboardMap = views[1].map, views[2].map
    carMap:preview(2)
    for _, output in ipairs(outputs) do
        output.appearance = 'light'
    end
    CarChecks.waitFor(function() return carMap.overview == 1 and carMap.night == 0 and dashboardMap.night == 0 end, 'The map of the car display did not show the preview by day.')
    assert(dashboardMap.overview == 0, 'The Dashboard must keep following the car while the car display previews a trip.')
    carMap:preview(nil)
    for _, view in ipairs(views) do
        view.output = nil
    end
    log.info('The maps of the car displays drew.')
end

-- The zoom buttons of the car step the zoom in and out, the pinch of a car zooms it by its factor, and the zoom stays within its range.
function CarChecks.checkZoom()
    local zoom = {zoom = 1}
    CarDisplay.changeZoom(zoom, {direction = 'in'})
    assert(math.abs(zoom.zoom - CarDisplay.zoomStep) < 1e-9, 'A zoom button must zoom in by one step.')
    CarDisplay.changeZoom(zoom, {factor = 1.1})
    assert(math.abs(zoom.zoom - CarDisplay.zoomStep * 1.1) < 1e-9, 'A pinch must zoom by its factor.')
    CarDisplay.changeZoom(zoom, {factor = 100})
    assert(zoom.zoom == CarDisplay.maxZoom, 'A pinch must not zoom past the range of the zoom.')
    CarDisplay.changeZoom(zoom, {direction = 'out'})
    assert(math.abs(zoom.zoom - CarDisplay.maxZoom / CarDisplay.zoomStep) < 1e-9, 'A zoom button must zoom out by one step.')
    log.info('The zoom of the car display checks passed.')
end

-- Runs every check, the ones that wait for frames in a coroutine of `owner`.
function CarChecks.run(owner, display)
    CarChecks.checkGuidance(owner)
    CarChecks.checkMap(owner)
    CarChecks.checkLabels(owner)
    CarChecks.checkZoom()
    haylen.spawn(function()
        CarChecks.checkButtons(display)
        CarChecks.checkDraws(display)
    end, {owner = owner})
end

return CarChecks
