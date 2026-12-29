-- The map of a car display: the city of the app around the car, drawn as the map of the phone draws it, with the traffic, the route of the guidance or of the previewed trip, the car and the names of the streets, kept clear of the panels that the car system draws over it. While the driver follows the car, the camera turns with the car and keeps more of the road ahead in view, closer near a turn. While the driver previews a trip, it shows the whole trip, north up. The colors follow the day and night of the car. A name stays where it is while it still fits there and moves only once it no longer fits, so the names never jump while the camera turns.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local text = require('haylen.text')

local City = require('city')
local Rides = require('rides')
local Style = require('style')

local CarMap = haylen.class('CarMap')

-- Where the car sits in the free part of the display, as a share of its height from the top.
CarMap.carHeight = 0.75
-- The size of a street name in points, which a driver reads at a glance on the small screens of cars.
CarMap.labelPoints = 16
CarMap.maxLabels = 7
-- How many streets on each side of the car the map tries to name.
CarMap.streetReach = 2
-- The room in points between a new name and the edges of the free part of the display, the car and the other names, and the smaller room that a name that already shows keeps, so a name that just found its place does not lose it to the next small move of the camera.
CarMap.labelMargin = 12
CarMap.keptMargin = 3
-- The most places along a street that a new name tries, one every few points of the street on the display.
CarMap.labelSamples = 160
CarMap.labelStep = 4
-- A name along a street turns over to stay upright only once its street leans this far past the vertical, in radians, so a name on a street that the camera turns through the vertical does not flip back and forth.
CarMap.flipMargin = 0.2
-- How long a name that lost its place waits before it looks for a new one, how long a name that found no place waits before it looks again, which spares the search of every frame, and how long a name takes to fade in, in seconds.
CarMap.relocateDelay = 0.6
CarMap.searchDelay = 0.25
CarMap.fadeSeconds = 0.25
-- How far up the display a street runs, as the share of its direction, for a name that looks for a place on it to go near the top of its stretch, and how far in points below the top of the stretch that name goes, so the turns of the camera do not push it out at once.
CarMap.uprightStreet = 0.5
CarMap.topInset = 60
-- How many units of the city the longer side of the free part spans on a straight road and at most near a turn, how near a turn the camera starts to close in, where in the free part the turn stays, as a share of its height from the top, and how much road past the turn stays in view.
CarMap.straightUnits = 630
CarMap.turnUnits = 290
CarMap.turnReach = 360
CarMap.turnHeight = 0.25
CarMap.turnLead = 36
-- The room in points around a trip that the preview shows, and the room above its pin for the name of its destination.
CarMap.previewMargin = 32
CarMap.destinationRoom = 34
-- How fast the camera turns, zooms, follows the free part of the display, moves between the car and a preview and comes back to the car, and how long day and night take to cross.
CarMap.turnRate = 4
CarMap.zoomRate = 2.5
CarMap.areaRate = 6
CarMap.previewRate = 3
CarMap.recenterRate = 6
CarMap.nightSeconds = 0.5
-- The route, its chevrons, the pins, the traffic and the car keep their size in points at every zoom, so the way stays as easy to read near a turn as on a straight road.
CarMap.routeWidth = 7
CarMap.routeCasing = 12
CarMap.chevronSpacing = 54
CarMap.chevronSize = 3.4
CarMap.pinPoints = 12
CarMap.carPoints = 13
CarMap.trafficLength = 15
CarMap.trafficWidth = 8
-- The points of one step of a scroll, as the engine counts the points of a precise scroll, so a pan moves the map as far as the finger moved.
CarMap.pointsPerStep = 40

-- The colors of the day, those of the map of the phone, and of the night, a calm dark version of it, with the ink and the yellow of the app for the route, the pins and the car.
CarMap.palettes = {
    day = {
        ground = Style.map.ground, road = Style.map.road, roadEdge = Style.map.roadEdge, avenue = Style.map.avenue, roof = Style.map.roof,
        building1 = Style.map.buildings[1], building2 = Style.map.buildings[2], building3 = Style.map.buildings[3], building4 = Style.map.buildings[4],
        park = Style.map.park, tree = Style.map.tree, treeDark = Style.map.treeDark, water = Style.map.water, waterEdge = Style.map.waterEdge, bridge = Style.map.bridge,
        route = Style.color.ink, routeCasing = '#FFFFFFFF', driven = '#FFB4B1A8', chevron = '#D9FFFFFF',
        label = Style.color.ink, halo = '#F2FFFFFF', waterLabel = '#FF2A6E96',
        car = Style.color.yellow, carEdge = Style.color.ink, carArrow = Style.color.ink, shadow = '#5515161A',
        pin = Style.color.ink, pinEdge = '#FFFFFFFF', traffic = '#FFFFFFFF', trafficEdge = '#FF8E8B82',
    },
    night = {
        ground = '#FF1A1C21', road = '#FF3B3F49', roadEdge = '#FF101216', avenue = '#FF5E5741', roof = '#FF1C1E23',
        building1 = '#FF2A2D34', building2 = '#FF272A30', building3 = '#FF2D3038', building4 = '#FF24272D',
        park = '#FF213B2C', tree = '#FF2F5A3E', treeDark = '#FF244A32', water = '#FF16364A', waterEdge = '#FF205068', bridge = '#FF4A4F5A',
        route = Style.color.yellow, routeCasing = '#FF0E1014', driven = '#FF4A4C52', chevron = '#CC15161A',
        label = '#FFF2F2EF', halo = '#E615171C', waterLabel = '#FF8FCBEA',
        car = Style.color.yellow, carEdge = '#FF0E1014', carArrow = Style.color.ink, shadow = '#80000000',
        pin = Style.color.yellow, pinEdge = '#FF0E1014', traffic = '#FF6B7180', trafficEdge = '#FF101216',
    },
}

CarMap.carShape = {{0, -0.62}, {0.46, 0.48}, {0, 0.24}, {-0.46, 0.48}}

-- Makes the map of the car `drive`, whose zoom follows the field `zoom` of the table `zoom`, and which shows the route while `guidance` guides a trip and the trips that it previews.
function CarMap:init(drive, zoom, guidance)
    self.drive, self.zoomLevel, self.guidance = drive, zoom, guidance
    self.angle, self.units, self.night, self.panX, self.panY = nil, CarMap.straightUnits, nil, 0, 0
    self.recentering = false
    self.previewTrip, self.overview, self.overviewRoute = nil, 0, nil
    self.area = nil
    self.view = m.transform2d()
    self.camera = graphics2d.newCamera()
    self.font = assets.font('fonts/barlow-semibold.ttf')
    self.visible = {x = 0, y = 0, width = 0, height = 0}
    self.route, self.driven, self.chevron, self.car = {}, {}, {{0, 0}, {0, 0}, {0, 0}}, {}
    for index = 1, #CarMap.carShape do
        self.car[index] = {0, 0}
    end

    self.candidates, self.candidateCount = {}, 0
    for index = 1, CarMap.maxLabels * 4 do
        self.candidates[index] = {text = '', kind = 'street', ax = 0, ay = 0, bx = 0, by = 0, from = 0, to = 0, beside = false, point = false, raise = 0, placed = false}
    end
    self.anchors, self.waits = {}, {}
    self.labels, self.labelCount = {}, 0
    for index = 1, CarMap.maxLabels do
        self.labels[index] = {text = '', kind = 'street', x = 0, y = 0, rotation = 0, ux = 1, uy = 0, half = 0, thick = 0}
    end

    self.labelStyle = {size = 0, outlineWidth = 0, anchor = {0.5, 0.5}, rotation = 0}
    self.labelColor, self.haloColor = m.color('#FFFFFFFF'), m.color('#FFFFFFFF')
    self.measureStyle = {size = 0}
    self.drivenStroke = {width = 0, join = 'round', cap = 'round'}
    self.casingStroke = {width = 0, join = 'round', cap = 'round'}
    self.routeStroke = {width = 0, join = 'round', cap = 'round'}
    self.shape = {radius = 0, borderWidth = 0, rotation = 0}
    self.shadowShape = {kind = 'ellipse', softness = 0}
    self.markerShape = {kind = 'ellipse', borderWidth = 0}
    self.rect = {0, 0, 0, 0}
    self.colors, self.day, self.dark = {}, {}, {}
    for name, value in pairs(CarMap.palettes.day) do
        self.day[name] = m.color(value)
        self.dark[name] = m.color(CarMap.palettes.night[name])
        self.colors[name] = m.color(value)
    end

    -- The city draws its buildings with a list of colors, which shares the colors that cross between day and night.
    local colors = self.colors
    colors.buildings = {colors.building1, colors.building2, colors.building3, colors.building4}
end

-- Moves the map back onto the car after the driver panned it.
function CarMap:recenter()
    self.recentering = true
end

-- Shows the whole route of the trip of an id while the driver previews it, and follows the car again for `nil`.
function CarMap:preview(trip)
    self.previewTrip = trip and self.guidance.routes[trip] and trip or nil
end

-- Returns the route of the trip that the driver previews, or `nil` without a preview and once the car reached the destination of that trip.
function CarMap:previewRoute()
    return self.previewTrip and self.guidance.routes[self.previewTrip]
end

-- Whether the route of the car shows, which it does while the guidance guides it.
function CarMap:isGuiding()
    return self.guidance.guidedTrip ~= nil and self.drive:isDriving()
end

-- Follows the free part of the display smoothly, so the camera glides when the car system shows or hides its panels and its bar.
function CarMap:followArea(dt, area, scale)
    local x, y, width, height = area.x * scale, area.y * scale, area.width * scale, area.height * scale
    local current = self.area
    if current == nil then
        self.area = {x, y, width, height}
        return
    end

    local keep = math.exp(-dt * CarMap.areaRate)
    current[1], current[2] = x + (current[1] - x) * keep, y + (current[2] - y) * keep
    current[3], current[4] = width + (current[3] - width) * keep, height + (current[4] - height) * keep
end

-- Places the camera for a target of `width` by `height` pixels at `scale` pixels in a point, whose free part is `area` in points, and lays out the names. The pan of the display `display`, when given, moves the map.
function CarMap:layout(dt, width, height, scale, area, display)
    local target = -math.pi * 0.5 - self.drive.heading
    if self.angle == nil then
        self.angle = target
    else
        local turn = (target - self.angle + math.pi) % (math.pi * 2) - math.pi
        self.angle = self.angle + turn * (1 - math.exp(-dt * CarMap.turnRate))
    end

    -- The camera leaves the route of a preview that closed from where it showed it, so the map glides back to the car.
    local previewed = self:previewRoute()
    self.overviewRoute = previewed or self.overviewRoute
    local overview = previewed and 1 or 0
    self.overview = overview + (self.overview - overview) * math.exp(-dt * CarMap.previewRate)
    if math.abs(self.overview - overview) < 1e-3 then
        self.overview = overview
    end

    -- A pan of the car display moves the map with the finger, until the driver recenters it.
    if display then
        local panX, panY = input.mouseScroll(display)
        if panX ~= 0 or panY ~= 0 then
            self.recentering = false
            self.panX, self.panY = self.panX + panX * CarMap.pointsPerStep * scale, self.panY + panY * CarMap.pointsPerStep * scale
        end
    end
    if self.recentering then
        local keep = math.exp(-dt * CarMap.recenterRate)
        self.panX, self.panY = self.panX * keep, self.panY * keep
    end

    self.width, self.height, self.scale = width, height, scale
    self:followArea(dt, area, scale)
    self.areaX, self.areaY, self.areaWidth, self.areaHeight = table.unpack(self.area)
    local units = self:targetUnits() / self.zoomLevel.zoom
    self.units = self.units + (units - self.units) * (1 - math.exp(-dt * CarMap.zoomRate))
    self:placeCamera()
    self:placeLabels(dt)
end

-- Returns how many units the longer side of the free part spans: the span of a straight road, and near a turn of the guidance the span that keeps the turn in the upper part of the free part, which closes in on the turn as the car comes near it.
function CarMap:targetUnits()
    local drive = self.drive
    local distance = drive:distanceToTurn()
    if not self:isGuiding() or drive.segment >= drive:segmentCount() or distance >= CarMap.turnReach then
        return CarMap.straightUnits
    end

    local room = self.areaHeight * (CarMap.carHeight - CarMap.turnHeight)
    local needed = math.max(self.areaWidth, self.areaHeight) * (distance + CarMap.turnLead) / room
    return math.max(CarMap.turnUnits, math.min(CarMap.straightUnits, needed))
end

-- Blends the camera that follows the car with the camera that shows the previewed trip, each a point of the city at a point of the display with a zoom and a turn.
function CarMap:placeCamera()
    local drive = self.drive
    local zoom = math.max(self.areaWidth, self.areaHeight) / self.units
    local angle = self.angle
    local focusX, focusY = drive.x, drive.y
    local anchorX = self.areaX + self.areaWidth * 0.5 + self.panX
    local anchorY = self.areaY + self.areaHeight * CarMap.carHeight + self.panY

    local blend = self.overview * self.overview * (3 - 2 * self.overview)
    if blend > 0 then
        local left, top, right, bottom = CarMap.bounds(self.overviewRoute)
        -- The trip keeps a margin on every side, and above it the room of the name of the destination over its pin.
        local margin = CarMap.previewMargin * self.scale
        local above = margin + CarMap.destinationRoom * self.scale
        local height = self.areaHeight - margin - above
        local fit = math.min((self.areaWidth - margin * 2) / math.max(1, right - left), height / math.max(1, bottom - top))
        local turn = (0 - angle + math.pi) % (math.pi * 2) - math.pi
        angle = angle + turn * blend
        zoom = math.exp(math.log(zoom) + (math.log(fit) - math.log(zoom)) * blend)
        focusX, focusY = focusX + ((left + right) * 0.5 - focusX) * blend, focusY + ((top + bottom) * 0.5 - focusY) * blend
        anchorX = anchorX + (self.areaX + self.areaWidth * 0.5 - anchorX) * blend
        anchorY = anchorY + (self.areaY + above + height * 0.5 - anchorY) * blend
    end

    self.zoom = zoom
    local view = self.view
    local cosine, sine = math.cos(angle), math.sin(angle)
    view.a, view.b, view.c, view.d = zoom * cosine, zoom * sine, -zoom * sine, zoom * cosine
    view.tx = anchorX - view.a * focusX - view.c * focusY
    view.ty = anchorY - view.b * focusX - view.d * focusY
    self.carX, self.carY = self:project(drive.x, drive.y)
    self.centerX, self.centerY = self:unproject(self.width * 0.5, self.height * 0.5)
    self.reach = math.sqrt(self.width * self.width + self.height * self.height) * 0.5 / zoom

    local left, top, right, bottom = math.huge, math.huge, -math.huge, -math.huge
    for corner = 0, 3 do
        local x, y = self:unproject(corner % 2 * self.width, corner // 2 * self.height)
        left, right, top, bottom = math.min(left, x), math.max(right, x), math.min(top, y), math.max(bottom, y)
    end
    local visible = self.visible
    visible.x, visible.y, visible.width, visible.height = left, top, right - left, bottom - top
end

-- Returns the bounds of a flat list of x and y pairs.
function CarMap.bounds(points)
    local left, top, right, bottom = math.huge, math.huge, -math.huge, -math.huge
    for index = 1, #points, 2 do
        local x, y = points[index], points[index + 1]
        left, right, top, bottom = math.min(left, x), math.max(right, x), math.min(top, y), math.max(bottom, y)
    end
    return left, top, right, bottom
end

-- Returns the point of the city under a point of the display in pixels.
function CarMap:unproject(x, y)
    local view = self.view
    local determinant = view.a * view.d - view.b * view.c
    local dx, dy = x - view.tx, y - view.ty
    return (view.d * dx - view.c * dy) / determinant, (view.a * dy - view.b * dx) / determinant
end

-- Returns the point of the display in pixels over a point of the city.
function CarMap:project(x, y)
    local view = self.view
    return view.a * x + view.c * y + view.tx, view.b * x + view.d * y + view.ty
end

function CarMap:inArea(x, y, margin)
    return x >= self.areaX + margin and x <= self.areaX + self.areaWidth - margin and y >= self.areaY + margin and y <= self.areaY + self.areaHeight - margin
end

-- Lays out the names in two passes. Every name that showed in the frame before keeps its place while it still fits there, and only then the other names look for a place, so a name never moves because the camera turned or because another name wanted its place. A name that no longer fits where it was hides, waits a moment and then fades in at its new place, so a name that the camera pushes out while it turns never hops from place to place.
function CarMap:placeLabels(dt)
    self.candidateCount = 0
    self:collectCandidates()
    self.labelCount = 0
    local anchors, waits = self.anchors, self.waits
    for text, wait in pairs(waits) do
        waits[text] = wait > dt and wait - dt or nil
    end
    for index = 1, self.candidateCount do
        local candidate = self.candidates[index]
        local anchor = anchors[candidate.text]
        candidate.placed = anchor ~= nil and self:keep(candidate, anchor)
    end
    for index = 1, self.candidateCount do
        local candidate = self.candidates[index]
        local text = candidate.text
        if not candidate.placed and anchors[text] == nil and waits[text] == nil then
            candidate.placed = self:search(candidate)
            waits[text] = not candidate.placed and CarMap.searchDelay or nil
        end
    end

    -- A name that lost its place forgets it and waits before it looks for a new one, and the names that show fade in.
    for _, anchor in pairs(anchors) do
        anchor.used = false
    end
    for index = 1, self.candidateCount do
        local candidate = self.candidates[index]
        if candidate.placed then
            local anchor = anchors[candidate.text]
            anchor.used = true
            anchor.alpha = math.min(1, anchor.alpha + dt / CarMap.fadeSeconds)
        end
    end
    for text, anchor in pairs(anchors) do
        if not anchor.used then
            anchors[text] = nil
            waits[text] = CarMap.relocateDelay
        end
    end
end

-- Collects the names that the map tries, in their order: for a previewed trip, its destination, its streets and the river, and otherwise the streets that the route turns onto and its destination while the car drives a trip, then the river and the streets around the car, the street of the car first.
-- The street of the car goes on its line, where it lasts while the car drives, never beside the route ahead, which ends at the next turn.
function CarMap:collectCandidates()
    local guidance = self.guidance
    local trip = self:previewRoute()
    if trip then
        self:addPointCandidate(guidance:place(self.previewTrip).name, trip[#trip - 1], trip[#trip])
        self:addRouteCandidates(trip, 1)
        self:addRiverCandidate()
        return
    end

    if self:isGuiding() then
        local route = self:routeAhead()
        self:addRouteCandidates(route, 2)
        self:addPointCandidate(guidance:place(guidance.guidedTrip).name, route[#route - 1], route[#route])
    end
    self:addRiverCandidate()
    self:addStreetCandidates()
end

-- Fills the route of the map with the route that the car still drives, from the car to the destination, and returns it.
function CarMap:routeAhead()
    local drive, route = self.drive, self.route
    route[1], route[2] = drive.x, drive.y
    local count = 2
    for index = drive.segment * 2 + 1, #drive.route do
        count = count + 1
        route[count] = drive.route[index]
    end
    CarMap.trim(route, count)
    return route
end

-- Returns the next free candidate for a name, or `nil` when the pool is full or the name is already a candidate.
function CarMap:nextCandidate(text)
    if self.candidateCount >= #self.candidates then
        return nil
    end

    for index = 1, self.candidateCount do
        if self.candidates[index].text == text then
            return nil
        end
    end

    self.candidateCount = self.candidateCount + 1
    local candidate = self.candidates[self.candidateCount]
    candidate.text, candidate.placed = text, false
    return candidate
end

-- Adds a name along a straight line of the city from a to b, on the line, or beside it for a street of a route, so the name never covers the route. A new place of the name lies between `from` and `to` units along the line, the part of it in view, while a name that shows keeps its place anywhere on the line.
function CarMap:addSegmentCandidate(text, kind, ax, ay, bx, by, beside, from, to)
    local candidate = text and self:nextCandidate(text)
    if candidate then
        candidate.kind, candidate.point, candidate.beside = kind, false, beside
        candidate.ax, candidate.ay, candidate.bx, candidate.by = ax, ay, bx, by
        candidate.from, candidate.to = from or 0, to or math.abs(bx - ax) + math.abs(by - ay)
    end
end

-- Adds a name over a point of the city, such as the pin of a destination.
function CarMap:addPointCandidate(text, x, y)
    local candidate = self:nextCandidate(text)
    if candidate then
        candidate.kind, candidate.point, candidate.beside = 'place', true, false
        candidate.ax, candidate.ay, candidate.raise = x, y, CarMap.destinationRoom
    end
end

-- Adds the streets of the straight parts of a route from the part of the index `first`.
function CarMap:addRouteCandidates(route, first)
    local city = Rides.city
    for index = first, #route / 2 - 1 do
        local base = index * 2 - 1
        local ax, ay, bx, by = route[base], route[base + 1], route[base + 2], route[base + 3]
        self:addSegmentCandidate(city:streetAlong(ax, ay, bx, by), 'street', ax, ay, bx, by, true)
    end
end

-- Adds the name of the river along its middle, which takes a new place around the middle of the view.
function CarMap:addRiverCandidate()
    local city = Rides.city
    local top, bottom = city:riverBand()
    local middle = (top + bottom) * 0.5
    if math.abs(middle - self.centerY) < self.reach then
        self:addSegmentCandidate(City.riverName, 'water', 0, middle, city.width, middle, false, self.centerX - self.reach, self.centerX + self.reach)
    end
end

-- Adds the street of the car and then the streets around it, nearest first, each along the part of it in view.
function CarMap:addStreetCandidates()
    local city, drive = Rides.city, self.drive
    local vertical = math.abs(drive.headingY) >= math.abs(drive.headingX)
    local column, row = CarMap.nearestLine(city.columns, drive.x), CarMap.nearestLine(city.rows, drive.y)
    local along, across = vertical and column or row, vertical and row or column
    self:addStreetCandidate(vertical, along)
    for step = 0, CarMap.streetReach do
        for side = -1, 1, 2 do
            self:addStreetCandidate(not vertical, across + step * side)
            if step > 0 then
                self:addStreetCandidate(vertical, along + step * side)
            end
        end
    end
end

-- Adds one street of the grid, whose name takes a new place in the part of it in view. A street that is no avenue ends at the river, so its name stays on the bank of the middle of the view.
function CarMap:addStreetCandidate(vertical, index)
    local city = Rides.city
    if index < 0 or index > City.blocks or (not vertical and index == City.riverRow) then
        return
    end

    local reach = self.reach
    if not vertical then
        local y = city.rows[index]
        self:addSegmentCandidate(City.streetName(false, index), 'street', 0, y, city.width, y, false, self.centerX - reach, self.centerX + reach)
        return
    end

    local x = city.columns[index]
    local first, last = 0, city.height
    if not city:isAvenue(index) then
        local top, bottom = city:riverBand()
        if self.centerY < top then
            last = top
        else
            first = bottom
        end
    end
    self:addSegmentCandidate(City.streetName(true, index), 'street', x, first, x, last, false, self.centerY - reach - first, self.centerY + reach - first)
end

-- Returns the index of the line of the grid nearest to a coordinate.
function CarMap.nearestLine(lines, coordinate)
    local best, distance = 0, math.huge
    for index = 0, City.blocks do
        local gap = math.abs(lines[index] - coordinate)
        if gap < distance then
            best, distance = index, gap
        end
    end
    return best
end

function CarMap:measure(content)
    self.measureStyle.size = CarMap.labelPoints * self.scale
    return text.measure(self.font, content, self.measureStyle)
end

-- Places a name where it showed in the frame before, at `anchor`, its point of the city with the side of its street, and returns whether it still fits there.
function CarMap:keep(candidate, anchor)
    local margin = CarMap.keptMargin * self.scale
    local width, height = self:measure(candidate.text)
    local half, thick = width * 0.5, height * 0.5
    local x, y = self:project(anchor.x, anchor.y)
    if candidate.point then
        return self:tryPoint(candidate, x, y - candidate.raise * self.scale, half, thick, margin)
    end

    local ax, ay = self:project(candidate.ax, candidate.ay)
    local bx, by = self:project(candidate.bx, candidate.by)
    local length = math.sqrt((bx - ax) ^ 2 + (by - ay) ^ 2)
    if length <= half * 2 then
        return false
    end

    -- The point stays on its street while the whole name lies along the part of the street that the map names.
    local ux, uy = (bx - ax) / length, (by - ay) / length
    local along = (x - ax) * ux + (y - ay) * uy
    if along < half or along > length - half then
        return false
    end

    local nx, ny = self:besideOffset(candidate, ux, uy, thick, anchor.side)
    x, y = x + nx, y + ny
    if not self:fits(x, y, ux, uy, half, thick, margin) then
        return false
    end

    anchor.flip = CarMap.upright(ux, uy, anchor.flip, CarMap.flipMargin)
    self:addLabel(candidate, x, y, ux, uy, anchor.flip, half, thick)
    return true
end

-- Looks for a new place of a name, the middle of the longest stretch of its street where it fits whole, on the side of the street toward the middle of the free part first, and returns whether it found one.
function CarMap:search(candidate)
    local margin = CarMap.labelMargin * self.scale
    local width, height = self:measure(candidate.text)
    local half, thick = width * 0.5, height * 0.5
    if candidate.point then
        local x, y = self:project(candidate.ax, candidate.ay)
        if not self:tryPoint(candidate, x, y - candidate.raise * self.scale, half, thick, margin) then
            return false
        end

        self.anchors[candidate.text] = {x = candidate.ax, y = candidate.ay, side = 0, flip = false, alpha = 0}
        return true
    end

    local ax, ay = self:project(candidate.ax, candidate.ay)
    local bx, by = self:project(candidate.bx, candidate.by)
    local length = math.sqrt((bx - ax) ^ 2 + (by - ay) ^ 2)
    if length <= half * 2 then
        return false
    end

    local from, to = math.max(half, candidate.from * self.zoom), math.min(length - half, candidate.to * self.zoom)
    if to <= from then
        return false
    end

    local ux, uy = (bx - ax) / length, (by - ay) / length
    local side = 0
    if candidate.beside then
        local middleX, middleY = self.areaX + self.areaWidth * 0.5, self.areaY + self.areaHeight * 0.5
        side = (middleX - ax) * -uy + (middleY - ay) * ux >= 0 and 1 or -1
    end

    for _ = 1, candidate.beside and 2 or 1 do
        local nx, ny = self:besideOffset(candidate, ux, uy, thick, side)
        local first, last = self:findStretch(ax + nx, ay + ny, ux, uy, from, to, half, thick, margin)
        if first then
            local along = self:pickPlace(first, last, uy)
            local share = along / length
            local flip = CarMap.upright(ux, uy, nil, 0)
            self.anchors[candidate.text] = {x = candidate.ax + (candidate.bx - candidate.ax) * share, y = candidate.ay + (candidate.by - candidate.ay) * share, side = side, flip = flip, alpha = 0}
            self:addLabel(candidate, ax + ux * along + nx, ay + uy * along + ny, ux, uy, flip, half, thick)
            return true
        end
        side = -side
    end

    return false
end

-- Returns the offset of a name beside its street toward the side `side`, 1 or -1 of the direction from a to b, clear of the casing of the route, or none for a name on its street.
function CarMap:besideOffset(candidate, ux, uy, thick, side)
    if not candidate.beside then
        return 0, 0
    end

    local away = (CarMap.routeCasing * 0.5 + 2) * self.scale + thick
    return -uy * away * side, ux * away * side
end

-- Returns where along a stretch from `first` to `last` a new name goes. While the camera follows the car, the map moves down the display, so a name along a street that runs up the display goes near the top of its stretch, where it stays longest before the car or the bottom edge reaches it, and any other name goes to the middle of its stretch.
function CarMap:pickPlace(first, last, uy)
    if self.overview > 0 or math.abs(uy) < CarMap.uprightStreet then
        return (first + last) * 0.5
    end

    local inset = math.min(CarMap.topInset * self.scale, (last - first) * 0.5)
    return uy < 0 and last - inset or first + inset
end

-- Returns how far along a line from a point, between `first` and `last`, the longest stretch where a name fits starts and ends, or `nil` where it fits nowhere.
function CarMap:findStretch(ax, ay, ux, uy, first, last, half, thick, margin)
    local steps = math.max(1, math.min(CarMap.labelSamples, math.ceil((last - first) / (CarMap.labelStep * self.scale))))
    local runStart, bestStart, bestEnd = nil, nil, nil
    for step = 0, steps + 1 do
        local along = first + (last - first) * step / steps
        local fits = step <= steps and self:fits(ax + ux * along, ay + uy * along, ux, uy, half, thick, margin)
        if fits then
            runStart = runStart or along
        elseif runStart then
            local runEnd = first + (last - first) * (step - 1) / steps
            if not bestStart or runEnd - runStart > bestEnd - bestStart then
                bestStart, bestEnd = runStart, runEnd
            end
            runStart = nil
        end
    end

    return bestStart, bestEnd
end

function CarMap:tryPoint(candidate, x, y, half, thick, margin)
    if not self:fits(x, y, 1, 0, half, thick, margin) then
        return false
    end

    self:addLabel(candidate, x, y, 1, 0, false, half, thick)
    return true
end

-- Returns whether a name along the direction `ux`, `uy` turns over to read upright. A name that turned over keeps that until its street leans `margin` past the vertical the other way, and a name without a past, `nil`, reads upright at once.
function CarMap.upright(ux, uy, flipped, margin)
    local angle = math.atan(uy, ux)
    if flipped == nil then
        return math.abs(angle) > math.pi * 0.5
    end

    local shown = flipped and (angle + math.pi * 2) % (math.pi * 2) - math.pi or angle
    if math.abs(shown) > math.pi * 0.5 + margin then
        return not flipped
    end
    return flipped
end

function CarMap:addLabel(candidate, x, y, ux, uy, flip, half, thick)
    self.labelCount = self.labelCount + 1
    local label = self.labels[self.labelCount]
    label.text, label.kind, label.x, label.y, label.half, label.thick = candidate.text, candidate.kind, x, y, half, thick
    label.ux, label.uy = ux, uy
    label.rotation = math.atan(uy, ux) + (flip and math.pi or 0)
end

-- Returns whether one more name along the direction `ux`, `uy` through a point, `half` pixels to each side and `thick` pixels across, lies whole in the free part of the display and keeps `margin` pixels clear of the car and of the names placed before it.
function CarMap:fits(x, y, ux, uy, half, thick, margin)
    if self.labelCount >= CarMap.maxLabels then
        return false
    end

    local ax, ay, bx, by = x - ux * half, y - uy * half, x + ux * half, y + uy * half
    if not self:inArea(ax, ay, margin + thick) or not self:inArea(bx, by, margin + thick) then
        return false
    end

    local car = CarMap.carPoints * self.scale
    if CarMap.pointDistance(self.carX, self.carY, ax, ay, bx, by) < thick + car + margin then
        return false
    end

    for index = 1, self.labelCount do
        local label = self.labels[index]
        local cx, cy = label.x - label.ux * label.half, label.y - label.uy * label.half
        local dx, dy = label.x + label.ux * label.half, label.y + label.uy * label.half
        if CarMap.segmentDistance(ax, ay, bx, by, cx, cy, dx, dy) < thick + label.thick + margin then
            return false
        end
    end

    return true
end

-- Returns the distance from a point to the segment from a to b.
function CarMap.pointDistance(x, y, ax, ay, bx, by)
    local dx, dy = bx - ax, by - ay
    local length = dx * dx + dy * dy
    local t = length > 0 and math.max(0, math.min(1, ((x - ax) * dx + (y - ay) * dy) / length)) or 0
    local px, py = ax + dx * t - x, ay + dy * t - y
    return math.sqrt(px * px + py * py)
end

-- Returns which side of the line from p to q the point r lies on, by its sign.
function CarMap.side(px, py, qx, qy, rx, ry)
    return (qx - px) * (ry - py) - (qy - py) * (rx - px)
end

-- Returns the distance between the segments from a to b and from c to d, which is zero where they cross.
function CarMap.segmentDistance(ax, ay, bx, by, cx, cy, dx, dy)
    local side = CarMap.side
    local first, second = side(ax, ay, bx, by, cx, cy), side(ax, ay, bx, by, dx, dy)
    local third, fourth = side(cx, cy, dx, dy, ax, ay), side(cx, cy, dx, dy, bx, by)
    if first * second < 0 and third * fourth < 0 then
        return 0
    end

    local distance = math.min(CarMap.pointDistance(ax, ay, cx, cy, dx, dy), CarMap.pointDistance(bx, by, cx, cy, dx, dy))
    return math.min(distance, CarMap.pointDistance(cx, cy, ax, ay, bx, by), CarMap.pointDistance(dx, dy, ax, ay, bx, by))
end

-- Crosses day and night toward the appearance of the display. The first frame takes the appearance at once, so the map never crosses from day when the car starts at night.
function CarMap:blend(dt, appearance)
    local target = appearance == 'dark' and 1 or 0
    if self.night == target then
        return
    end

    if self.night == nil then
        self.night = target
    else
        local step = dt / CarMap.nightSeconds
        self.night = target > self.night and math.min(target, self.night + step) or math.max(target, self.night - step)
    end

    local night = self.night
    for name, from in pairs(self.day) do
        local to, color = self.dark[name], self.colors[name]
        color.r, color.g = from.r + (to.r - from.r) * night, from.g + (to.g - from.g) * night
        color.b, color.a = from.b + (to.b - from.b) * night, from.a + (to.a - from.a) * night
    end
end

-- Draws the map into the target of an output that shows, `display` being the display whose pans move it.
function CarMap:draw(output, dt, display)
    local target = output.target
    if not target then
        return
    end

    self:blend(dt, output.appearance)
    self:layout(dt, target.width, target.height, output.pixelDensity, output.workArea, display)
    local camera = self.camera
    camera.x, camera.y = target.width * 0.5, target.height * 0.5
    graphics2d.beginTarget(target, camera, {clear = self.colors.ground})
    self.point = self.scale / self.zoom
    graphics2d.pushTransform(self.view)
    Rides.city:draw(self.colors, self.visible)
    self:drawTraffic()
    local previewed = self:previewRoute()
    if previewed then
        self:drawTrip(previewed)
    elseif self:isGuiding() then
        self:drawRoute()
    end
    graphics2d.popTransform()
    self:drawCar()
    self:drawLabels()
end

-- Draws the cars of the city as small cars seen from above, along the way they drive.
function CarMap:drawTraffic()
    local shape, rect, colors, point = self.shape, self.rect, self.colors, self.point
    local length, width = CarMap.trafficLength * point, CarMap.trafficWidth * point
    shape.radius, shape.color, shape.borderWidth, shape.borderColor = width * 0.35, colors.traffic, 1.2 * point, colors.trafficEdge
    for _, car in ipairs(Rides.traffic.cars) do
        if car.x and (car.dx ~= 0 or car.dy ~= 0) then
            rect[1], rect[2], rect[3], rect[4] = car.x - length * 0.5, car.y - width * 0.5, length, width
            shape.rotation = math.atan(car.dy, car.dx)
            graphics2d.drawShape(rect, shape)
        end
    end
    shape.rotation, shape.borderWidth = 0, 0
end

-- Draws the route that the car already drove calmer, and the route ahead with a casing that reads on every color of the city and quiet chevrons that point the way, with the pin of the destination.
function CarMap:drawRoute()
    local drive, colors = self.drive, self.colors
    local whole, driven = drive.route, self.driven
    for index = 1, drive.segment * 2 do
        driven[index] = whole[index]
    end
    driven[drive.segment * 2 + 1], driven[drive.segment * 2 + 2] = drive.x, drive.y
    CarMap.trim(driven, drive.segment * 2 + 2)
    self.drivenStroke.color, self.drivenStroke.width = colors.driven, CarMap.routeWidth * self.point
    graphics2d.drawStroke(driven, self.drivenStroke)
    self:drawLine(self:routeAhead())
    self:drawPin(whole[#whole - 1], whole[#whole])
end

-- Draws the whole previewed trip from the car to its destination.
function CarMap:drawTrip(trip)
    local point, colors = self.point, self.colors
    self:drawLine(trip)
    graphics2d.drawCircle(trip[1], trip[2], 8 * point, colors.pinEdge)
    graphics2d.drawCircle(trip[1], trip[2], 5.5 * point, colors.pin)
    self:drawPin(trip[#trip - 1], trip[#trip])
end

function CarMap.trim(points, count)
    for index = count + 1, #points do
        points[index] = nil
    end
end

function CarMap:drawLine(route)
    if #route < 4 then
        return
    end

    self.casingStroke.color, self.casingStroke.width = self.colors.routeCasing, CarMap.routeCasing * self.point
    self.routeStroke.color, self.routeStroke.width = self.colors.route, CarMap.routeWidth * self.point
    graphics2d.drawStroke(route, self.casingStroke)
    graphics2d.drawStroke(route, self.routeStroke)
    self:drawChevrons(route)
end

-- Draws the destination as the square pin of the app: a light square, a dark square inside it and a light center.
function CarMap:drawPin(x, y)
    local colors, size = self.colors, CarMap.pinPoints * self.point
    self:drawSquare(x, y, size, size * 0.33, colors.pinEdge)
    self:drawSquare(x, y, size * 0.74, size * 0.2, colors.pin)
    self:drawSquare(x, y, size * 0.3, size * 0.1, colors.pinEdge)
end

function CarMap:drawSquare(x, y, half, radius, color)
    local shape, rect = self.shape, self.rect
    rect[1], rect[2], rect[3], rect[4] = x - half, y - half, half * 2, half * 2
    shape.radius, shape.color, shape.borderWidth = radius, color, 0
    graphics2d.drawShape(rect, shape)
end

function CarMap:drawChevrons(route)
    local chevron, colors = self.chevron, self.colors
    local spacing, size = CarMap.chevronSpacing * self.point, CarMap.chevronSize * self.point
    local offset = spacing * 0.5
    for index = 1, #route / 2 - 1 do
        local ax, ay, bx, by = route[index * 2 - 1], route[index * 2], route[index * 2 + 1], route[index * 2 + 2]
        local length = math.sqrt((bx - ax) ^ 2 + (by - ay) ^ 2)
        if length > 0 then
            local dx, dy = (bx - ax) / length, (by - ay) / length
            local along = offset
            while along < length do
                local x, y = ax + dx * along, ay + dy * along
                chevron[1][1], chevron[1][2] = x + dx * size, y + dy * size
                chevron[2][1], chevron[2][2] = x - dx * size * 0.6 - dy * size * 0.75, y - dy * size * 0.6 + dx * size * 0.75
                chevron[3][1], chevron[3][2] = x - dx * size * 0.6 + dy * size * 0.75, y - dy * size * 0.6 - dx * size * 0.75
                graphics2d.drawPolygon(chevron, colors.chevron)
                along = along + spacing
            end
            offset = along - length
        end
    end
end

-- Draws the car as a disc in the yellow of the app with a dark arrow that points where it drives, over a soft shadow.
function CarMap:drawCar()
    local drive, colors, rect = self.drive, self.colors, self.rect
    local x, y = self.carX, self.carY
    local aheadX, aheadY = self:project(drive.x + drive.headingX, drive.y + drive.headingY)
    local angle = math.atan(aheadY - y, aheadX - x) + math.pi * 0.5
    local size = CarMap.carPoints * self.scale
    local shadow = self.shadowShape
    rect[1], rect[2], rect[3], rect[4] = x - size * 1.1, y - size * 0.9, size * 2.2, size * 2.2
    shadow.color, shadow.softness = colors.shadow, size * 0.6
    graphics2d.drawShape(rect, shadow)

    local marker = self.markerShape
    rect[1], rect[2], rect[3], rect[4] = x - size, y - size, size * 2, size * 2
    marker.color, marker.borderWidth, marker.borderColor = colors.car, 2 * self.scale, colors.carEdge
    graphics2d.drawShape(rect, marker)

    local cosine, sine = math.cos(angle), math.sin(angle)
    for index, point in ipairs(CarMap.carShape) do
        local vertex = self.car[index]
        vertex[1] = x + (point[1] * cosine - point[2] * sine) * size
        vertex[2] = y + (point[1] * sine + point[2] * cosine) * size
    end
    graphics2d.drawPolygon(self.car, colors.carArrow)
end

-- Draws the names in the color of their kind, streets, places and water, each with a halo that keeps it legible over the map.
function CarMap:drawLabels()
    local style, colors = self.labelStyle, self.colors
    local color, halo = self.labelColor, self.haloColor
    style.size = CarMap.labelPoints * self.scale
    style.outlineWidth = 3 * self.scale
    style.color, style.outlineColor = color, halo
    for index = 1, self.labelCount do
        local label = self.labels[index]
        local alpha = self.anchors[label.text].alpha
        local ink = label.kind == 'water' and colors.waterLabel or colors.label
        color.r, color.g, color.b, color.a = ink.r, ink.g, ink.b, ink.a * alpha
        halo.r, halo.g, halo.b, halo.a = colors.halo.r, colors.halo.g, colors.halo.b, colors.halo.a * alpha
        style.rotation = label.rotation
        graphics2d.drawText(self.font, label.text, label.x, label.y, style)
    end
end

return CarMap
