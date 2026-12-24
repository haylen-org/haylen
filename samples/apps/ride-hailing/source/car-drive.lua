-- The car of the driver on the car display: it waits at a corner of the city until the driver starts a trip, drives the shortest route there at a steady city speed, turns smoothly at every corner and waits at the destination for the next trip. Every trip starts again from the corner where the car waits, or from the next corner while it drives.
local haylen = require('haylen')

local City = require('city')
local Rides = require('rides')

local CarDrive = haylen.class('CarDrive')

-- The speed in units of the map a second, 50 kilometers an hour.
CarDrive.speed = 50 / 3.6 * Rides.unitsPerKilometer / 1000
-- How fast the car turns toward the street it drives along, so a corner takes a moment, as on the road.
CarDrive.turnRate = 6

function CarDrive:init(column, row)
    self.column, self.row = column, row
    self.x, self.y = Rides.city:corner(column, row)
    self.heading = -math.pi * 0.5
    self.headingX, self.headingY = 0, -1
    self.route, self.ends = nil, {}
    self.length, self.travelled, self.segment = 0, 0, 1
    self.trip = nil
    self.starts = 0
    self.arrived = true
end

-- Whether the car drives a trip now.
function CarDrive:isDriving()
    return self.route ~= nil and not self.arrived
end

-- The corner that a new route starts from: the corner where the car waits, or the next corner of the route it drives.
function CarDrive:startCorner()
    if not self:isDriving() then
        return self.column, self.row
    end

    local route, next = self.route, self.segment * 2 + 1
    local city = Rides.city
    return city:lineAt(true, route[next]), city:lineAt(false, route[next + 1])
end

-- Returns the corners of the route from the car to the corner at a column and a row, as flat x and y pairs that turn at every corner but the ends: through the next corner while the car drives and never back the way it came, so the car never turns around in the middle of a street.
function CarDrive:routeTo(column, row)
    local fromColumn, fromRow = self:startCorner()
    if not self:isDriving() then
        return CarDrive.straighten((Rides.city:route(fromColumn, fromRow, column, row)))
    end

    local alongX, alongY = self:roadDirection()
    local points = Rides.city:route(fromColumn, fromRow, column, row, fromColumn - math.tointeger(alongX), fromRow - math.tointeger(alongY))
    table.insert(points, 1, self.y)
    table.insert(points, 1, self.x)
    return CarDrive.straighten(points)
end

-- Drops the corners where a route goes straight on and the repeated points, so every corner that stays is a turn.
function CarDrive.straighten(points)
    local result = {}
    for index = 1, #points, 2 do
        local x, y = points[index], points[index + 1]
        local count = #result
        local same = count >= 2 and math.abs(result[count - 1] - x) < 0.5 and math.abs(result[count] - y) < 0.5
        if not same then
            if count >= 4 then
                local ax, ay, bx, by = result[count - 3], result[count - 2], result[count - 1], result[count]
                if math.abs((bx - ax) * (y - by) - (by - ay) * (x - bx)) < 0.5 then
                    result[count - 1], result[count] = nil, nil
                end
            end
            result[#result + 1], result[#result + 2] = x, y
        end
    end

    return result
end

-- Drives to the corner of a trip, `{id, column, row}`, from the car or from its next corner.
function CarDrive:startTrip(trip)
    self.starts = self.starts + 1
    self.trip = trip
    self:follow(self:routeTo(trip.column, trip.row))
end

-- Ends the trip that the car drives, and the car drives on to the next corner, where it waits.
function CarDrive:stop()
    self.trip = nil
    if not self:isDriving() then
        return
    end

    local route, next = self.route, self.segment * 2 + 1
    self:follow({self.x, self.y, route[next], route[next + 1]})
end

function CarDrive:follow(points)
    self.route = points
    self.length = City.routeLength(points)
    self.travelled, self.segment = 0, 1
    self.arrived = #points < 4
    self.ends = {}
    local reached = 0
    for index = 1, #points / 2 - 1 do
        reached = reached + math.abs(points[index * 2 + 1] - points[index * 2 - 1]) + math.abs(points[index * 2 + 2] - points[index * 2])
        self.ends[index] = reached
    end
    self:place()
end

-- How many straight parts the route has, each ending at a turn or at the destination.
function CarDrive:segmentCount()
    return self.route and #self.route / 2 - 1 or 0
end

function CarDrive:distanceToTurn()
    return self.arrived and 0 or self.ends[self.segment] - self.travelled
end

function CarDrive:distanceToDestination()
    return self.arrived and 0 or self.length - self.travelled
end

function CarDrive.secondsFor(distance)
    return distance / CarDrive.speed
end

function CarDrive:update(dt)
    if self:isDriving() then
        self.travelled = math.min(self.length, self.travelled + CarDrive.speed * dt)
        while self.segment < #self.ends and self.travelled >= self.ends[self.segment] do
            self.segment = self.segment + 1
        end
        if self.travelled >= self.length then
            self.arrived = true
        end
        self:place()
    end

    local headingX, headingY = self:roadDirection()
    local target = math.atan(headingY, headingX)
    local turn = (target - self.heading + math.pi) % (math.pi * 2) - math.pi
    self.heading = self.heading + turn * (1 - math.exp(-dt * CarDrive.turnRate))
    self.headingX, self.headingY = math.cos(self.heading), math.sin(self.heading)
end

-- Moves the car to its point along the route, and keeps the corner where it waits once it arrives.
function CarDrive:place()
    if not self.route or #self.route < 2 then
        return
    end

    self.x, self.y = City.pointAlong(self.route, self.travelled)
    if self.arrived then
        local city = Rides.city
        self.column, self.row = city:lineAt(true, self.x), city:lineAt(false, self.y)
    end
end

-- The direction of the street that the car drives along, or the way it faces while it waits.
function CarDrive:roadDirection()
    local route = self.route
    if self.arrived or not route then
        return math.cos(self.heading), math.sin(self.heading)
    end

    local index = self.segment * 2 - 1
    local dx, dy = route[index + 2] - route[index], route[index + 3] - route[index + 1]
    local length = math.abs(dx) + math.abs(dy)
    return dx / length, dy / length
end

return CarDrive
