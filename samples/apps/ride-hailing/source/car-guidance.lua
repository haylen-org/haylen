-- The guidance of the car display: it turns the places that riders ask for most into the trips that the car display previews, starts the drive of the trip that the driver picks there, and turns its route into the maneuvers and the progress that the plugin `rides-car` shows. The routes start where the car is, so the trips follow the car from one destination to the next.
local haylen = require('haylen')

local CarDrive = require('car-drive')
local City = require('city')
local Places = require('data.places')
local Rides = require('rides')

local CarGuidance = haylen.class('CarGuidance')

-- How often the progress of the guidance reaches the car display, in seconds, besides every maneuver.
CarGuidance.interval = 1
CarGuidance.metersPerUnit = 1000 / Rides.unitsPerKilometer
CarGuidance.metersPerDegree = 111320
-- The kinds of the places that the trips go to besides the saved places, the first place of each kind in the list of the city.
CarGuidance.kinds = {'Station', 'Museum', 'Stadium'}

-- The destinations of the trips: the saved places of the rider and the first place of each kind of `kinds`, each with its corner.
function CarGuidance.destinations()
    local list = {}
    for _, saved in ipairs(Places.saved) do
        list[#list + 1] = Places.find(saved.id)
    end
    for _, kind in ipairs(CarGuidance.kinds) do
        for _, place in ipairs(Places.list) do
            if place.kind == kind then
                list[#list + 1] = place
                break
            end
        end
    end

    return list
end

-- Makes the guidance of the drive `drive` through the plugin `car`, whose listeners live as long as `owner`. A platform without the native part of the plugin keeps the trips and their routes for the map alone.
function CarGuidance:init(owner, drive, car)
    self.drive, self.car = drive, car
    self.native = car.supported()
    self.places = CarGuidance.destinations()
    self.routes = {}
    self.starts, self.elapsed = drive.starts, 0
    self.guidedTrip, self.segment = nil, nil
    self:refreshTrips()
    if not self.native then
        return
    end

    car.on('tripStarted', function(event) self:start(event.trip) end, {owner = owner})
    car.on('guidanceEnded', function() self:stop() end, {owner = owner})
end

-- The streets of a route, one for each straight part.
function CarGuidance.streets(route)
    local streets = {}
    for index = 1, #route / 2 - 1 do
        streets[index] = Rides.city:streetAlong(route[index * 2 - 1], route[index * 2], route[index * 2 + 1], route[index * 2 + 2])
    end

    return streets
end

-- Builds the trips from where the car is to every destination but the one where it waits, and hands them to the car display, each `{id, name, summary, details, distance, seconds, latitude, longitude}` in meters and seconds, whose id is the place of its destination in `places`.
function CarGuidance:refreshTrips()
    self.trips = {}
    for id, place in ipairs(self.places) do
        local route = self.drive:routeTo(place.corner[1], place.corner[2])
        local length = City.routeLength(route)
        self.routes[id] = length > 0 and route or nil
        if length > 0 then
            local streets = CarGuidance.streets(route)
            local x, y = route[#route - 1], route[#route]
            self.trips[#self.trips + 1] = {
                id = id,
                name = place.name,
                summary = #streets > 1 and 'Via ' .. streets[1] .. ' and ' .. streets[2] or 'Via ' .. streets[1],
                details = CarGuidance.turnsText(#streets - 1),
                distance = length * CarGuidance.metersPerUnit,
                seconds = CarDrive.secondsFor(length),
                latitude = -y * CarGuidance.metersPerUnit / CarGuidance.metersPerDegree,
                longitude = x * CarGuidance.metersPerUnit / CarGuidance.metersPerDegree,
            }
        end
    end
    if self.native then
        self.car.setTripsAsync(self.trips)
    end
end

-- The count of the turns of a trip as the car display shows it.
function CarGuidance.turnsText(count)
    if count == 0 then
        return 'Straight ahead'
    end

    return count == 1 and '1 turn' or string.format('%d turns', count)
end

-- The place of the trip of an id.
function CarGuidance:place(id)
    return self.places[id]
end

-- Starts the drive of the trip of an id, whose guidance the next update hands the car display.
function CarGuidance:start(id)
    local place = self.places[id]
    self.drive:startTrip({id = id, column = place.corner[1], row = place.corner[2]})
end

-- The driver ended the guidance on the car display, so the car stops at the next corner, from where the trips start.
function CarGuidance:stop()
    self.guidedTrip = nil
    self.drive:stop()
    self:refreshTrips()
end

-- The lanes before a turn, with the lane of the turn highlighted, in degrees from straight on.
function CarGuidance.lanes(direction)
    local turn = direction == 'right' and 90 or -90
    local lanes = {{angles = {-90, 0}}, {angles = {0}}, {angles = {0, 90}}}
    local lane = lanes[direction == 'right' and 3 or 1]
    lane.highlighted, lane.preferred = turn, true
    return lanes
end

-- The maneuver at the end of each straight part of a route: a turn onto the street of the next part, or the arrival at the place.
function CarGuidance.maneuvers(route, place)
    local maneuvers = {}
    local streets = CarGuidance.streets(route)
    local count = #route / 2 - 1
    for index = 1, count do
        local base = index * 2 - 1
        local distance = math.abs(route[base + 2] - route[base]) + math.abs(route[base + 3] - route[base + 1])
        local maneuver = {distance = distance * CarGuidance.metersPerUnit, seconds = CarDrive.secondsFor(distance)}
        if index == count then
            maneuver.kind, maneuver.road = 'arrive', place.name
            maneuver.instruction, maneuver.shortInstruction = 'Arrive at ' .. place.name, 'Arrive'
        else
            local ax, ay = route[base + 2] - route[base], route[base + 3] - route[base + 1]
            local bx, by = route[base + 4] - route[base + 2], route[base + 5] - route[base + 3]
            local direction = ax * by - ay * bx > 0 and 'right' or 'left'
            maneuver.kind, maneuver.road = direction, streets[index + 1]
            maneuver.instruction = 'Turn ' .. direction .. ' onto ' .. maneuver.road
            maneuver.shortInstruction = 'Turn ' .. direction
            maneuver.lanes = CarGuidance.lanes(direction)
            maneuver.laneInstruction = 'Use the ' .. direction .. ' lane'
        end
        maneuvers[index] = maneuver
    end

    return maneuvers
end

function CarGuidance:progress()
    local drive = self.drive
    local distance, tripDistance = drive:distanceToTurn(), drive:distanceToDestination()
    return {
        maneuver = drive.segment,
        distance = distance * CarGuidance.metersPerUnit,
        seconds = CarDrive.secondsFor(distance),
        tripDistance = tripDistance * CarGuidance.metersPerUnit,
        tripSeconds = CarDrive.secondsFor(tripDistance),
    }
end

-- Starts the guidance of every trip that the drive starts, sends the progress once every interval and at every maneuver, and ends the guidance with the arrival, after which the trips start from the destination.
function CarGuidance:update(dt)
    local drive = self.drive
    if drive.starts ~= self.starts then
        self.starts, self.guidedTrip, self.segment, self.elapsed = drive.starts, drive.trip.id, nil, 0
        if self.native then
            self.car.startGuidanceAsync{trip = drive.trip.id, maneuvers = CarGuidance.maneuvers(drive.route, self.places[drive.trip.id])}
        end
    end
    if not self.guidedTrip then
        return
    end

    if drive.arrived then
        self.guidedTrip = nil
        if self.native then
            self.car.endGuidanceAsync(true)
        end
        self:refreshTrips()
        return
    end

    self.elapsed = self.elapsed + dt
    if self.segment == drive.segment and self.elapsed < CarGuidance.interval then
        return
    end
    self.segment, self.elapsed = drive.segment, 0
    if self.native then
        self.car.updateGuidance(self:progress())
    end
end

return CarGuidance
