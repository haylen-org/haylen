-- The guidance of the car display: it turns the routes of the drive into the trips, maneuvers and progress that the plugin `dashboard-car` shows on CarPlay, and follows what the driver does there.
local Drive = require('drive')
local Map = require('map')

local Guidance = {}
Guidance.__index = Guidance

Guidance.interval = 1
Guidance.metersPerDegree = 111320

function Guidance.trip(drive, index)
    local route = Drive.routes[index]
    local probe = setmetatable({starts = 0}, Drive)
    probe:startRoute(index)
    local distance = probe:distanceToDestination()
    probe:advance(distance)
    return {
        id = index,
        name = route.name,
        summary = 'Via ' .. route.streets[1] .. ' and ' .. route.streets[2],
        details = string.format('%d turns', #route.blocks - 1),
        distance = distance,
        seconds = drive:secondsFor(distance),
        latitude = -probe.y / Guidance.metersPerDegree,
        longitude = probe.x / Guidance.metersPerDegree,
    }
end

function Guidance.lanes(direction)
    local turn = direction == 'right' and 90 or -90
    local lanes = {{angles = {-90, 0}}, {angles = {0}}, {angles = {0, 90}}}
    local lane = lanes[direction == 'right' and 3 or 1]
    lane.highlighted, lane.preferred = turn, true
    return lanes
end

function Guidance.maneuvers(drive, index)
    local route = Drive.routes[index]
    local maneuvers = {}
    for segment, blocks in ipairs(route.blocks) do
        local distance = blocks * Drive.block
        local maneuver = {distance = distance, seconds = drive:secondsFor(distance)}
        if segment == #route.blocks then
            maneuver.kind, maneuver.road = 'arrive', route.name
            maneuver.instruction, maneuver.shortInstruction = 'Arrive at ' .. route.name, 'Arrive'
        else
            local direction = route.turns[segment] == 1 and 'right' or 'left'
            maneuver.kind, maneuver.road = direction, route.streets[segment + 1]
            maneuver.instruction = 'Turn ' .. direction .. ' onto ' .. maneuver.road
            maneuver.shortInstruction = 'Turn ' .. direction
            maneuver.lanes = Guidance.lanes(direction)
            maneuver.laneInstruction = 'Use the ' .. direction .. ' lane'
        end
        maneuvers[segment] = maneuver
    end
    return maneuvers
end

function Guidance.progress(drive)
    local distance, tripDistance = drive:distanceToTurn(), drive:distanceToDestination()
    return {
        maneuver = drive.segment,
        distance = distance,
        seconds = drive:secondsFor(distance),
        tripDistance = tripDistance,
        tripSeconds = drive:secondsFor(tripDistance),
    }
end

-- Hands the plugin `car` the trips of every route and listens to the car display for the scene `owner`, while the drive keeps its own route until the driver picks one there or on the console.
function Guidance.new(owner, drive, map, car)
    local self = setmetatable({drive = drive, car = car, starts = drive.starts, elapsed = 0}, Guidance)
    self.native = car.available()
    if not self.native then
        return self
    end

    local trips = {}
    for index in ipairs(Drive.routes) do
        trips[index] = Guidance.trip(drive, index)
    end
    car.setTrips(trips)
    car.onTripStarted(function(event) drive:startRoute(event.trip) end, {owner = owner})
    car.onZoom(function(event) map:changeZoom(event.direction == 'in' and Map.zoomStep or 1 / Map.zoomStep) end, {owner = owner})
    car.onGuidanceEnded(function() self.guidedTrip = nil end, {owner = owner})
    return self
end

-- Starts the guidance of every route that the drive starts, sends the progress once every interval and at every maneuver, and ends the guidance on arrival.
function Guidance:update(dt)
    if not self.native then
        return
    end

    local drive = self.drive
    if drive.starts ~= self.starts then
        self.starts, self.guidedTrip, self.segment = drive.starts, drive.routeIndex, nil
        self.car.startGuidance{trip = drive.routeIndex, maneuvers = Guidance.maneuvers(drive, drive.routeIndex)}
    end
    if not self.guidedTrip then
        return
    end

    if drive.arrived then
        self.guidedTrip = nil
        self.car.endGuidance(true)
        return
    end

    self.elapsed = self.elapsed + dt
    if self.segment == drive.segment and self.elapsed < Guidance.interval then
        return
    end
    self.segment, self.elapsed = drive.segment, 0
    self.car.updateGuidance(Guidance.progress(drive))
end

return Guidance
