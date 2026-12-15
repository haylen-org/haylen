-- The map of the car display: the city around the car on the whole display of CarPlay, with its avenues, streets, buildings, parks and lake, the route of the guidance, the car and the names of the streets and places, kept clear of the panels that CarPlay draws over it. While the driver follows the car, the camera turns with the car and keeps more of the road ahead in view, closer near a turn. While the driver previews a trip, it shows the whole trip, north up. The colors follow the day and night of the car.
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local m = require('haylen.math')

local City = require('city')
local Drive = require('drive')

local CarMap = {}
CarMap.__index = CarMap

-- Where the car sits in the free part of the display, as a share of its height from the top.
CarMap.carHeight = 0.75
-- The size of a street name in points, the smallest that a driver reads at a glance on the small screens of cars.
CarMap.labelPoints = 16
CarMap.minimumLabelPoints = 15
CarMap.maxLabels = 7
-- How many avenues on each side of the car the map tries to name.
CarMap.avenueReach = 2
-- The room in points between a street name and the edges of the free part of the display.
CarMap.labelMargin = 12
-- The most places along a street that a street name tries, one every few points of the street on the display.
CarMap.labelSamples = 160
CarMap.labelStep = 4
-- How many meters the longer side of the free part of the display spans on a straight road and at most near a turn, how near a turn the camera starts to close in, where in the free part the turn stays, as a share of its height from the top, and how much road past the turn stays in view.
CarMap.straightMeters = 700
CarMap.turnMeters = 320
CarMap.turnReach = 400
CarMap.turnHeight = 0.25
CarMap.turnLead = 40
-- The room in points around a trip that the preview shows, and the room above it for the name of its destination.
CarMap.previewMargin = 32
CarMap.destinationRoom = 30
-- How fast the camera turns, zooms, follows the free part of the display, moves between the car and a preview and comes back to the car, and how long day and night take to cross.
CarMap.turnRate = 4
CarMap.zoomRate = 2.5
CarMap.areaRate = 6
CarMap.previewRate = 3
CarMap.recenterRate = 6
CarMap.nightSeconds = 0.5
-- The points of the display that a meter takes when the map shows the whole city in its overview, the calm view of a preview, and when it shows every detail, buildings, trees and small streets. Between them one view fades into the other as the camera zooms.
CarMap.overviewPoints = 0.18
CarMap.detailPoints = 0.36
-- The overview keeps one avenue in every few as the main roads of the city, thin and dim, at this width in points, and lets the others fade out.
CarMap.mainAvenueEvery = 4
CarMap.overviewAvenue = 1.2
-- The colors that fade in with the details as the camera zooms in.
CarMap.detailColors = {'block', 'plaza', 'park', 'building1', 'building2', 'building3', 'buildingShadow', 'tree', 'treeLight', 'street', 'streetCasing', 'avenueCasing'}
-- How far in meters the buildings cast their shadows.
CarMap.buildingShadow = 2.5
-- The widths of the roads in meters, which grow and shrink with the zoom like the roads they draw.
CarMap.street = 10
CarMap.avenue = 20
CarMap.casing = 3
-- The width in meters of the edge of the lake.
CarMap.shore = 5
-- The route, its chevrons and its pins keep their size in points at every zoom, so the way stays as easy to read near a turn as on a straight road.
CarMap.routeWidth = 7
CarMap.routeCasing = 11
CarMap.chevronSpacing = 60
-- The least room in points between two chevrons, so they stay apart far out.
CarMap.chevronGap = 28
CarMap.chevronSize = 3.4
CarMap.pinPoints = 11
-- The size of the marker of the car in points.
CarMap.carPoints = 13
-- The points of one step of a scroll, as the engine counts the points of a precise scroll, so a pan moves the map as far as the finger moved.
CarMap.pointsPerStep = 40

-- The colors of the day and of the night, in the flat cel-shaded tones and clean outlines of the art of the repository, with blocks, buildings, streets, avenues, parks and water each in a tone of their own.
CarMap.palettes = {
    day = {
        ground = '#FFEDE6D5', block = '#FFF5F0E4', plaza = '#FFE9E1CF', building1 = '#FFDCCFB4', building2 = '#FFE6DAC2', building3 = '#FFD1C29F', buildingShadow = '#40806A3A',
        park = '#FFAEDB8E', parkEdge = '#FF8CC56C', tree = '#FF76B653', treeLight = '#FF95CC6E', water = '#FF8DCDE6', shore = '#FF6DB5D5',
        street = '#FFFFFFFF', streetCasing = '#FFD8CDB3', avenue = '#FFFFF1C6', avenueCasing = '#FFC9B68A', overviewAvenue = '#FFDCCFB0',
        route = '#FF2F86F6', routeCasing = '#FF1B4E9C', driven = '#FFA3B8D6', chevron = '#C8FFFFFF',
        label = '#FF1E1B33', halo = '#F2FFFFFF', waterLabel = '#FF2A6E96', parkLabel = '#FF2F6B2A', placeHalo = '#E6FFFFFF',
        car = '#FFFFFFFF', carArrow = '#FF2F86F6', carEdge = '#FF1E1B33', shadow = '#551E1B33', pin = '#FFF0473E', pinEdge = '#FFFFFFFF',
    },
    night = {
        ground = '#FF141A34', block = '#FF1D2445', plaza = '#FF232B50', building1 = '#FF283160', building2 = '#FF2E386B', building3 = '#FF252D58', buildingShadow = '#80080C1E',
        park = '#FF1E4A3A', parkEdge = '#FF2A6550', tree = '#FF2E7A57', treeLight = '#FF3A9168', water = '#FF123A64', shore = '#FF2A6296',
        street = '#FF3A4479', streetCasing = '#FF11162E', avenue = '#FF5B6BB3', avenueCasing = '#FF0D1126', overviewAvenue = '#FF2F3A6C',
        route = '#FF3FC8FF', routeCasing = '#FF0B3352', driven = '#FF34507C', chevron = '#B30B2540',
        label = '#FFFFFFFF', halo = '#F20D1126', waterLabel = '#FF9AD6FF', parkLabel = '#FFA6E8A0', placeHalo = '#E60D1126',
        car = '#FFFFFFFF', carArrow = '#FF2F86F6', carEdge = '#FF0D1126', shadow = '#80000000', pin = '#FFF0473E', pinEdge = '#FFFFFFFF',
    },
}

local carShape = {{0, -0.62}, {0.46, 0.48}, {0, 0.24}, {-0.46, 0.48}}

-- Makes the map of the drive `drive`, whose zoom follows `map`, the map of the cockpit or the zoom of an instrument cluster, and whose route shows while `guidance` guides a trip.
function CarMap.new(drive, map, guidance)
    local self = setmetatable({}, CarMap)
    self.drive, self.map, self.guidance = drive, map, guidance
    self.angle, self.meters, self.night, self.panX, self.panY = nil, CarMap.straightMeters, nil, 0, 0
    self.recentering = false
    self.previewTrip, self.overview = nil, 0
    self.area = nil
    self.view = m.identity()
    self.camera = graphics2d.newCamera()
    self.corners, self.trip, self.tripCount, self.whole, self.route, self.driven, self.chevron, self.car = {}, {}, 0, {}, {}, {}, {}, {}
    self.shoreline = graphics2d.newPath()
    self.labels = {}
    for index = 1, CarMap.maxLabels do
        self.labels[index] = {text = '', x = 0, y = 0, rotation = 0, ux = 1, uy = 0, half = 0, thick = 0, kind = 'street'}
    end
    self.labelCount = 0
    self.labelStyle = {size = 0, outlineWidth = 0, anchor = {0.5, 0.5}, rotation = 0}
    self.measureStyle = {size = 0}
    self.drivenStroke = {width = CarMap.routeWidth, join = 'round', cap = 'round'}
    self.casingStroke = {width = CarMap.routeCasing, join = 'round', cap = 'round'}
    self.routeStroke = {width = CarMap.routeWidth, join = 'round', cap = 'round'}
    self.shoreStroke = {width = CarMap.shore, join = 'round'}
    self.lakeFill = {}
    self.shape = {radius = 4, borderWidth = 0}
    self.shadowShape = {kind = 'ellipse', softness = 0}
    self.markerShape = {kind = 'ellipse', borderWidth = 0}
    self.rect = {0, 0, 0, 0}
    self.colors = {}
    self.day, self.dark = {}, {}
    for name, value in pairs(CarMap.palettes.day) do
        self.day[name] = m.color(value)
        self.dark[name] = m.color(CarMap.palettes.night[name])
        self.colors[name] = m.color(value)
    end
    self.faded = {}
    for _, name in ipairs(CarMap.detailColors) do
        self.faded[name] = m.color(CarMap.palettes.day[name])
    end
    self.overviewBlock, self.avenueColor, self.minorAvenueColor = m.color(CarMap.palettes.day.block), m.color(CarMap.palettes.day.avenue), m.color(CarMap.palettes.day.avenue)
    self.buildingColors = {self.faded.building1, self.faded.building2, self.faded.building3}
    for index = 1, #carShape do
        self.car[index] = {0, 0}
    end
    for index = 1, 3 do
        self.chevron[index] = {0, 0}
    end
    self:buildShore()
    return self
end

-- The shore of the lake is one smooth path, which the map fills with water and outlines.
function CarMap:buildShore()
    local points = City.lakeShore()
    local path = self.shoreline
    local count = #points
    local last = points[count]
    path:moveTo((last[1] + points[1][1]) * 0.5, (last[2] + points[1][2]) * 0.5)
    for index = 1, count do
        local point, after = points[index], points[index % count + 1]
        path:quadraticTo(point[1], point[2], (point[1] + after[1]) * 0.5, (point[2] + after[2]) * 0.5)
    end
    path:close()
end

-- Moves the map back onto the car after the driver panned it.
function CarMap:recenter()
    self.recentering = true
end

-- Shows the whole trip of the route `trip` while the driver previews it, and follows the car again for `nil`.
function CarMap:preview(trip)
    self.previewTrip = trip
    if trip then
        self.tripCount = City.corners(Drive.routes[trip], self.trip)
    end
end

-- Whether the route of the drive shows, which it does while the guidance guides it.
function CarMap:isGuiding()
    return self.guidance.guidedTrip ~= nil
end

-- Follows the free part of the display smoothly, so the camera glides when CarPlay shows or hides its panels and its bar.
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

-- Places the camera for a target of `width` by `height` pixels at `scale` pixels in a point, whose free part is `area` in points, and lays out the names of the streets.
function CarMap:layout(dt, width, height, scale, area, display)
    local drive = self.drive
    local heading = math.atan(drive.headingY, drive.headingX)
    local target = -math.pi * 0.5 - heading
    if self.angle == nil then
        self.angle = target
    else
        local turn = (target - self.angle + math.pi) % (math.pi * 2) - math.pi
        self.angle = self.angle + turn * (1 - math.exp(-dt * CarMap.turnRate))
    end

    local overview = self.previewTrip and 1 or 0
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
    local meters = self:targetMeters() / self.map.zoom
    self.meters = self.meters + (meters - self.meters) * (1 - math.exp(-dt * CarMap.zoomRate))
    self:placeCamera()
    self:placeLabels()
end

-- Returns how many meters the longer side of the free part spans: the span of a straight road, and near a turn of the guidance the span that keeps the turn in the upper part of the free part, which closes in on the turn as the car comes near it.
function CarMap:targetMeters()
    local drive = self.drive
    local distance = drive:distanceToTurn()
    if not self:isGuiding() or drive.segment >= #drive.route.blocks or distance >= CarMap.turnReach then
        return CarMap.straightMeters
    end

    local room = self.areaHeight * (CarMap.carHeight - CarMap.turnHeight)
    local needed = math.max(self.areaWidth, self.areaHeight) * (distance + CarMap.turnLead) / room
    return math.max(CarMap.turnMeters, math.min(CarMap.straightMeters, needed))
end

-- Blends the camera that follows the car with the camera that shows the previewed trip, each a point of the world at a point of the display with a zoom and a turn.
function CarMap:placeCamera()
    local drive = self.drive
    local zoom = math.max(self.areaWidth, self.areaHeight) / self.meters
    local angle = self.angle
    local focusX, focusY = drive.x, drive.y
    local anchorX = self.areaX + self.areaWidth * 0.5 + self.panX
    local anchorY = self.areaY + self.areaHeight * CarMap.carHeight + self.panY

    local blend = self.overview * self.overview * (3 - 2 * self.overview)
    if blend > 0 and self.tripCount > 0 then
        local left, top, right, bottom = self:tripBounds()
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
    self.freeX, self.freeY = self:unproject(self.areaX + self.areaWidth * 0.5, self.areaY + self.areaHeight * 0.5)
    self.reach = math.sqrt(self.width * self.width + self.height * self.height) * 0.5 / zoom
end

function CarMap:tripBounds()
    local trip = self.trip
    local left, top, right, bottom = math.huge, math.huge, -math.huge, -math.huge
    for index = 1, self.tripCount do
        local x, y = trip[index * 2 - 1], trip[index * 2]
        left, right, top, bottom = math.min(left, x), math.max(right, x), math.min(top, y), math.max(bottom, y)
    end
    return left, top, right, bottom
end

-- Returns the point of the city in meters under a point of the display in pixels.
function CarMap:unproject(x, y)
    local view = self.view
    local determinant = view.a * view.d - view.b * view.c
    local dx, dy = x - view.tx, y - view.ty
    return (view.d * dx - view.c * dy) / determinant, (view.a * dy - view.b * dx) / determinant
end

function CarMap:project(x, y)
    local view = self.view
    return view.a * x + view.c * y + view.tx, view.b * x + view.d * y + view.ty
end

function CarMap:inArea(x, y, margin)
    return x >= self.areaX + margin and x <= self.areaX + self.areaWidth - margin and y >= self.areaY + margin and y <= self.areaY + self.areaHeight - margin
end

-- Names the streets of the previewed trip or of the route ahead, the destination, the places of the city in view and the avenues that cross ahead, in that order, each where it fits whole in the free area beside its street, away from the car and from the names before it, never upside down.
function CarMap:placeLabels()
    local margin = CarMap.labelMargin * self.scale
    self.labelCount = 0
    if self.previewTrip then
        self:placeDestinationLabel(Drive.routes[self.previewTrip].name, self.trip[self.tripCount * 2 - 1], self.trip[self.tripCount * 2], margin)
        self:placePlaceLabels(margin)
        self:placeTripLabels(margin)
        return
    end

    if self:isGuiding() then
        self:placeRouteLabels(margin)
    end
    self:placePlaceLabels(margin)
    self:placeAvenueLabels(margin)
end

-- A place shows its name on its middle line at its point nearest to the middle of the free part, so a lake beside the road keeps its name in view. A place too small on the display for its name, as far out, shows the name beside its edge, above, below, to the left or to the right, wherever it fits first.
function CarMap:placePlaceLabels(margin)
    local _, labelHeight = self:measure('Mg')
    for _, place in ipairs(City.places()) do
        local short = math.min(place.right - place.left, place.bottom - place.top)
        local px = math.max(place.left + short * 0.5, math.min(place.right - short * 0.5, self.freeX))
        local py = math.max(place.top + short * 0.5, math.min(place.bottom - short * 0.5, self.freeY))
        local x, y = self:project(px, py)
        local across = short * self.zoom
        if across >= labelHeight * 2 then
            self:placePointLabel(place.name, place.kind, x, y, margin)
        else
            local gap = 3 * self.scale
            local up, side = across * 0.5 + labelHeight * 0.5 + gap, across * 0.5 + self:measure(place.name) * 0.5 + gap
            local name, kind = place.name, place.kind
            if not self:placePointLabel(name, kind, x, y - up, margin) and not self:placePointLabel(name, kind, x, y + up, margin) and not self:placePointLabel(name, kind, x - side, y, margin) then
                self:placePointLabel(name, kind, x + side, y, margin)
            end
        end
    end
end

function CarMap:placeDestinationLabel(name, x, y, margin)
    local px, py = self:project(x, y)
    self:placePointLabel(name, 'place', px, py - CarMap.destinationRoom * self.scale, margin)
end

function CarMap:placeRouteLabels(margin)
    local drive = self.drive
    local corners = self.corners
    local count = City.routeCorners(drive, 0, CarMap.maxLabels, corners)
    for index = 1, count - 1 do
        local street = drive.route.streets[drive.segment + index - 1]
        if street then
            local ax, ay = self:project(corners[index * 2 - 1], corners[index * 2])
            local bx, by = self:project(corners[index * 2 + 1], corners[index * 2 + 2])
            self:placeStreetLabel(street, ax, ay, bx, by, margin, true)
        end
    end

    if drive.segment + count - 2 >= #drive.route.blocks then
        self:placeDestinationLabel(drive.route.name, corners[count * 2 - 1], corners[count * 2], margin)
    end
end

function CarMap:placeTripLabels(margin)
    local route, trip = Drive.routes[self.previewTrip], self.trip
    for index = 1, self.tripCount - 1 do
        local ax, ay = self:project(trip[index * 2 - 1], trip[index * 2])
        local bx, by = self:project(trip[index * 2 + 1], trip[index * 2 + 2])
        self:placeStreetLabel(route.streets[index], ax, ay, bx, by, margin, true)
    end
end

-- Names the road of the car and then the avenues in view, nearest first, by the names that the route gives them or their own.
function CarMap:placeAvenueLabels(margin)
    local drive, block = self.drive, Drive.block
    local column, row = math.floor(drive.x / block + 0.5), math.floor(drive.y / block + 0.5)
    local vertical = drive.headingX == 0
    self:placeAvenueLabel(vertical, vertical and column or row, margin)
    for step = 0, CarMap.avenueReach do
        for side = -1, 1, 2 do
            self:placeAvenueLabel(not vertical, (vertical and row or column) + step * side, margin)
            if step > 0 then
                self:placeAvenueLabel(vertical, (vertical and column or row) + step * side, margin)
            end
        end
    end
end

function CarMap:placeAvenueLabel(vertical, index, margin)
    if self.labelCount >= CarMap.maxLabels then
        return
    end

    local line, reach = index * Drive.block, self.reach
    local name = self:routeNameOf(vertical, line) or City.avenueName(vertical, index)
    local ax, ay, bx, by
    if vertical then
        ax, ay = self:project(line, self.centerY - reach)
        bx, by = self:project(line, self.centerY + reach)
    else
        ax, ay = self:project(self.centerX - reach, line)
        bx, by = self:project(self.centerX + reach, line)
    end
    self:placeStreetLabel(name, ax, ay, bx, by, margin)
end

-- Returns the name that the route gives an avenue, if a segment of the route runs along it.
function CarMap:routeNameOf(vertical, line)
    local drive = self.drive
    local corners = self.corners
    local count = City.routeCorners(drive, drive.segmentDistance, #drive.route.blocks, corners)
    for index = 1, count - 1 do
        local ax, ay, bx, by = corners[index * 2 - 1], corners[index * 2], corners[index * 2 + 1], corners[index * 2 + 2]
        if vertical and math.abs(ax - bx) < 1 and math.abs(ax - line) < 1 then
            return drive.route.streets[drive.segment + index - 1]
        end
        if not vertical and math.abs(ay - by) < 1 and math.abs(ay - line) < 1 then
            return drive.route.streets[drive.segment + index - 1]
        end
    end
end

function CarMap:measure(text)
    self.measureStyle.size = CarMap.labelPoints * self.scale
    return graphics2d.measureText(nil, text, self.measureStyle)
end

function CarMap:addLabel(text, kind, x, y, rotation, half, thick)
    if self.labelCount >= CarMap.maxLabels then
        return
    end

    for index = 1, self.labelCount do
        if self.labels[index].text == text then
            return
        end
    end

    self.labelCount = self.labelCount + 1
    local label = self.labels[self.labelCount]
    label.text, label.kind, label.x, label.y, label.rotation, label.half, label.thick = text, kind, x, y, rotation, half, thick
    label.ux, label.uy = math.cos(rotation), math.sin(rotation)
end

-- Names a street from a to b on its line, or beside it for a street of the route, so the name never covers the route.
function CarMap:placeStreetLabel(text, ax, ay, bx, by, margin, beside)
    local width, height = self:measure(text)
    local found, x, y = self:findLabelPoint(ax, ay, bx, by, width * 0.5, height * 0.5, margin, beside)
    if not found then
        return
    end

    local rotation = math.atan(by - ay, bx - ax)
    if rotation > math.pi * 0.5 then
        rotation = rotation - math.pi
    elseif rotation < -math.pi * 0.5 then
        rotation = rotation + math.pi
    end
    self:addLabel(text, 'street', x, y, rotation, width * 0.5, height * 0.5)
end

-- Names a place at a point, and returns whether the name fits there.
function CarMap:placePointLabel(text, kind, x, y, margin)
    local width, height = self:measure(text)
    local half, thick = width * 0.5, height * 0.5
    if self:inArea(x - half, y, margin) and self:inArea(x + half, y, margin) and self:isClear(x, y, 1, 0, half, thick, margin) then
        self:addLabel(text, kind, x, y, 0, half, thick)
        return true
    end

    return false
end

-- Returns the place along a street from a to b where its name fits best: `half` pixels along the street on each side and `thick` pixels across it, whole in the free area, away from the car and from the names placed before it, in the middle of the longest stretch where it fits. A name beside the street sits on the side toward the middle of the free area.
function CarMap:findLabelPoint(ax, ay, bx, by, half, thick, margin, beside)
    local length = math.sqrt((bx - ax) ^ 2 + (by - ay) ^ 2)
    if length <= 0 then
        return false
    end

    local ux, uy = (bx - ax) / length, (by - ay) / length
    local nx, ny = 0, 0
    if beside then
        local away = CarMap.routeCasing * 0.5 * self.scale + thick + 2 * self.scale
        nx, ny = -uy * away, ux * away
        local middleX, middleY = self.areaX + self.areaWidth * 0.5, self.areaY + self.areaHeight * 0.5
        if (middleX - ax) * nx + (middleY - ay) * ny < 0 then
            nx, ny = -nx, -ny
        end
    end

    local dx, dy = ux * half, uy * half
    local steps = math.min(CarMap.labelSamples, math.ceil(length / (CarMap.labelStep * self.scale)))
    local runStart, bestStart, bestEnd = nil, nil, nil
    for step = 0, steps + 1 do
        local t = step / steps
        local x, y = ax + (bx - ax) * t + nx, ay + (by - ay) * t + ny
        local fits = step <= steps and self:inArea(x - dx, y - dy, margin) and self:inArea(x + dx, y + dy, margin) and self:isClear(x, y, ux, uy, half, thick, margin)
        if fits then
            runStart = runStart or t
        elseif runStart then
            local runEnd = (step - 1) / steps
            if not bestStart or runEnd - runStart > bestEnd - bestStart then
                bestStart, bestEnd = runStart, runEnd
            end
            runStart = nil
        end
    end
    if not bestStart then
        return false
    end

    local t = (bestStart + bestEnd) * 0.5
    return true, ax + (bx - ax) * t + nx, ay + (by - ay) * t + ny
end

-- Whether a name along the direction `ux`, `uy` through a point, `half` pixels to each side and `thick` pixels across, keeps `margin` pixels clear of the car and of the names placed before it.
function CarMap:isClear(x, y, ux, uy, half, thick, margin)
    local ax, ay, bx, by = x - ux * half, y - uy * half, x + ux * half, y + uy * half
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

-- Returns which side of the line from p to q the point r lies on, by the sign.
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

    return math.min(CarMap.pointDistance(ax, ay, cx, cy, dx, dy), CarMap.pointDistance(bx, by, cx, cy, dx, dy), CarMap.pointDistance(cx, cy, ax, ay, bx, by), CarMap.pointDistance(dx, dy, ax, ay, bx, by))
end

-- Crosses day and night toward the appearance of the display.
-- The first frame takes the appearance at once, so the map never crosses from day when the car starts at night.
function CarMap:blend(dt, appearance)
    local target = appearance == 'dark' and 1 or 0
    if self.night == target then
        return
    end

    local step = dt / CarMap.nightSeconds
    if self.night == nil then
        self.night = target
    else
        self.night = target > self.night and math.min(target, self.night + step) or math.max(target, self.night - step)
    end
    for name, color in pairs(self.colors) do
        local from, to = self.day[name], self.dark[name]
        color.r, color.g, color.b, color.a = from.r + (to.r - from.r) * self.night, from.g + (to.g - from.g) * self.night, from.b + (to.b - from.b) * self.night, from.a + (to.a - from.a) * self.night
    end
end

-- Draws the map into the target of an output that shows.
function CarMap:draw(output, dt, display)
    local target = output.target
    if not target then
        return
    end

    self:blend(dt, output.appearance)
    self:layout(dt, target.width, target.height, output.scale, output.workArea, display)
    local camera = self.camera
    camera.x, camera.y = target.width * 0.5, target.height * 0.5
    graphics2d.beginTarget(target, camera, {clear = self.colors.ground})
    self.point = self.scale / self.zoom
    graphics2d.pushTransform(self.view)
    self:drawCity()
    if self.previewTrip then
        self:drawTrip()
    elseif self:isGuiding() then
        self:drawRoute()
    end
    graphics2d.popTransform()
    self:drawCar()
    self:drawLabels()
end

-- Returns the squares of the grid in view.
function CarMap:viewRange()
    local left, top, right, bottom = math.huge, math.huge, -math.huge, -math.huge
    for corner = 0, 3 do
        local x, y = self:unproject(corner % 2 * self.width, corner // 2 * self.height)
        left, right, top, bottom = math.min(left, x), math.max(right, x), math.min(top, y), math.max(bottom, y)
    end

    local block, margin = Drive.block, CarMap.avenue
    return math.floor((left - margin) / block), math.floor((right + margin) / block), math.floor((top - margin) / block), math.floor((bottom + margin) / block)
end

-- Draws the city in view: the blocks of every square with their buildings, plazas, small parks and trees, the streets and avenues over them, each road with a casing under it, and the lake and the large park. Far out, as in the preview of a whole trip, the city turns into its calm overview: the blocks merge into one soft fill, the main avenues stay as thin dim lines, and the lake and the park keep their shapes. The details fade in as the camera zooms in, so nothing pops.
function CarMap:drawCity()
    local firstColumn, lastColumn, firstRow, lastRow = self:viewRange()
    local detail = self:fadeDetails()
    graphics2d.pushLayerOffset(0)
    if detail < 1 then
        self:drawOverviewGround(firstColumn, lastColumn, firstRow, lastRow, 1 - detail)
    end
    if detail > 0 then
        self:drawBlocks(firstColumn, lastColumn, firstRow, lastRow)
    end
    graphics2d.popLayerOffset()

    if detail > 0 then
        self:drawRoads(firstColumn, lastColumn, firstRow, lastRow, true, detail)
    end
    self:drawRoads(firstColumn, lastColumn, firstRow, lastRow, false, detail)
    self:drawLake()
    self:drawBigPark(detail)
end

-- Returns how much of the details shows at the zoom of the camera, from 0 in the overview to 1, and fades their colors by it.
function CarMap:fadeDetails()
    local share = (self.zoom / self.scale - CarMap.overviewPoints) / (CarMap.detailPoints - CarMap.overviewPoints)
    share = math.max(0, math.min(1, share))
    local detail = share * share * (3 - 2 * share)
    local colors = self.colors
    for name, color in pairs(self.faded) do
        local base = colors[name]
        color.r, color.g, color.b, color.a = base.r, base.g, base.b, base.a * detail
    end

    local overview, avenue, block = colors.overviewAvenue, colors.avenue, colors.block
    local color = self.avenueColor
    color.r, color.g, color.b = overview.r + (avenue.r - overview.r) * detail, overview.g + (avenue.g - overview.g) * detail, overview.b + (avenue.b - overview.b) * detail
    self.overviewBlock.r, self.overviewBlock.g, self.overviewBlock.b = block.r, block.g, block.b
    return detail
end

-- Covers the view with the color of the blocks at `alpha`, the calm ground of the overview, where the blocks of the city merge into one soft fill without outlines.
function CarMap:drawOverviewGround(firstColumn, lastColumn, firstRow, lastRow, alpha)
    local shape, rect, size = self.shape, self.rect, Drive.block
    self.overviewBlock.a = self.colors.block.a * alpha
    shape.color, shape.radius = self.overviewBlock, 0
    rect[1], rect[2] = firstColumn * size, firstRow * size
    rect[3], rect[4] = (lastColumn - firstColumn + 1) * size, (lastRow - firstRow + 1) * size
    graphics2d.drawShape(rect, shape)
end

function CarMap:drawBlocks(firstColumn, lastColumn, firstRow, lastRow)
    local faded, shape, rect = self.faded, self.shape, self.rect
    for column = firstColumn, lastColumn do
        for row = firstRow, lastRow do
            local tile = City.tile(column, row)
            shape.radius = 6
            for _, block in ipairs(tile.blocks) do
                rect[1], rect[2], rect[3], rect[4] = block[1], block[2], block[3], block[4]
                shape.color = block.kind == 'park' and faded.park or block.kind == 'plaza' and faded.plaza or faded.block
                graphics2d.drawShape(rect, shape)
            end
            self:drawBuildings(tile)
        end
    end
end

-- Draws the buildings of a square over the soft shadow that the sun casts to the south east, and the trees of its small parks with their light side.
function CarMap:drawBuildings(tile)
    local faded, shape, rect = self.faded, self.shape, self.rect
    local offset = CarMap.buildingShadow
    shape.radius = 2.5
    shape.color = faded.buildingShadow
    for _, building in ipairs(tile.buildings) do
        rect[1], rect[2], rect[3], rect[4] = building[1] + offset, building[2] + offset, building[3], building[4]
        graphics2d.drawShape(rect, shape)
    end
    for _, building in ipairs(tile.buildings) do
        rect[1], rect[2], rect[3], rect[4] = building[1], building[2], building[3], building[4]
        shape.color = self.buildingColors[building.shade]
        graphics2d.drawShape(rect, shape)
    end
    for _, tree in ipairs(tile.trees) do
        graphics2d.drawCircle(tree[1], tree[2], tree[3], faded.tree)
        graphics2d.drawCircle(tree[1] - tree[3] * 0.3, tree[2] - tree[3] * 0.3, tree[3] * 0.45, faded.treeLight)
    end
end

function CarMap:drawLake()
    local colors = self.colors
    self.lakeFill.color = colors.water
    self.shoreline:fill(0, 0, self.lakeFill)
    self.shoreStroke.color, self.shoreStroke.width = colors.shore, math.max(CarMap.shore, self.point)
    self.shoreline:stroke(0, 0, self.shoreStroke)
end

-- Draws the large park with its edge, and its trees as the details show.
function CarMap:drawBigPark(detail)
    local colors, faded, shape, rect = self.colors, self.faded, self.shape, self.rect
    local park, block = City.bigPark, Drive.block
    local left, top = park.left * block + 14, park.top * block + 14
    local width, height = (park.right - park.left + 1) * block - 28, (park.bottom - park.top + 1) * block - 28
    rect[1], rect[2], rect[3], rect[4] = left, top, width, height
    shape.radius, shape.color, shape.borderWidth, shape.borderColor = 30, colors.park, math.max(3, self.point), colors.parkEdge
    graphics2d.drawShape(rect, shape)
    shape.borderWidth = 0
    if detail <= 0 then
        return
    end

    for column = 0, 15 do
        for row = 0, 15 do
            local jitterX, jitterY = City.hash(column, row, 70), City.hash(column, row, 71)
            if City.hash(column, row, 72) < 0.55 then
                local x, y = left + 20 + column * (width - 40) / 15 + (jitterX - 0.5) * 30, top + 20 + row * (height - 40) / 15 + (jitterY - 0.5) * 30
                local radius = 7 + City.hash(column, row, 73) * 6
                graphics2d.drawCircle(x, y, radius, faded.tree)
                graphics2d.drawCircle(x - radius * 0.3, y - radius * 0.3, radius * 0.45, faded.treeLight)
            end
        end
    end
end

-- Draws the casings of every road first and then the roads, so crossings join cleanly: the streets of the squares, which fade with the details, and then the avenues of the grid, which are wider and brighter, and thin and dim in the overview.
function CarMap:drawRoads(firstColumn, lastColumn, firstRow, lastRow, casing, detail)
    local faded = self.faded
    local extra = casing and CarMap.casing * 2 or 0
    local streetColor = casing and faded.streetCasing or faded.street
    local avenueColor = casing and faded.avenueCasing or self.avenueColor
    for column = firstColumn, detail > 0 and lastColumn or firstColumn - 1 do
        for row = firstRow, lastRow do
            for _, street in ipairs(City.tile(column, row).streets) do
                local reach = CarMap.street * 0.5
                local dx, dy = street[3] - street[1], street[4] - street[2]
                local length = math.sqrt(dx * dx + dy * dy)
                graphics2d.drawLine(street[1] - dx / length * reach, street[2] - dy / length * reach, street[3] + dx / length * reach, street[4] + dy / length * reach, CarMap.street + extra, streetColor)
            end
        end
    end

    local width = CarMap.overviewAvenue * self.point + (CarMap.avenue - CarMap.overviewAvenue * self.point) * detail + extra
    -- The casings already fade with the details, and the other avenues fade out of the overview but the main ones.
    local minorColor = avenueColor
    if not casing then
        minorColor = self.minorAvenueColor
        minorColor.r, minorColor.g, minorColor.b, minorColor.a = avenueColor.r, avenueColor.g, avenueColor.b, avenueColor.a * detail
    end
    local block, reach, every = Drive.block, width * 0.5, CarMap.mainAvenueEvery
    for column = firstColumn, lastColumn + 1 do
        local verticalColor = column % every == 0 and avenueColor or minorColor
        for row = firstRow, lastRow + 1 do
            local x, y = column * block, row * block
            if verticalColor.a > 0 and not City.isOpenEdge(column, row, true) then
                graphics2d.drawLine(x, y - reach, x, y + block + reach, width, verticalColor)
            end
            local horizontalColor = row % every == 0 and avenueColor or minorColor
            if horizontalColor.a > 0 and not City.isOpenEdge(column, row, false) then
                graphics2d.drawLine(x - reach, y, x + block + reach, y, width, horizontalColor)
            end
        end
    end
end

-- Draws the route that the drive already took calmer, and the route ahead with a casing that reads on every color of the city and quiet chevrons that point the way, with the pin of the destination.
function CarMap:drawRoute()
    local drive, colors = self.drive, self.colors
    local trip = self.whole
    local count = City.corners(drive.route, trip)
    local driven, route = self.driven, self.route
    for index = 1, drive.segment * 2 do
        driven[index] = trip[index]
    end
    driven[drive.segment * 2 + 1], driven[drive.segment * 2 + 2] = drive.x, drive.y
    CarMap.trim(driven, drive.segment * 2 + 2)
    self.drivenStroke.color, self.drivenStroke.width = colors.driven, CarMap.routeWidth * self.point
    graphics2d.drawStroke(driven, self.drivenStroke)

    route[1], route[2] = drive.x, drive.y
    local length = 2
    for index = drive.segment + 1, count do
        route[length + 1], route[length + 2] = trip[index * 2 - 1], trip[index * 2]
        length = length + 2
    end
    CarMap.trim(route, length)
    self:drawLine(route)
    self:drawPin(trip[count * 2 - 1], trip[count * 2])
end

-- Draws the whole previewed trip from its start to its destination.
function CarMap:drawTrip()
    local route, trip = self.route, self.trip
    for index = 1, self.tripCount * 2 do
        route[index] = trip[index]
    end
    CarMap.trim(route, self.tripCount * 2)
    self:drawLine(route)
    local point = self.point
    graphics2d.drawCircle(trip[1], trip[2], 7 * point, self.colors.routeCasing)
    graphics2d.drawCircle(trip[1], trip[2], 4.5 * point, self.colors.pinEdge)
    self:drawPin(trip[self.tripCount * 2 - 1], trip[self.tripCount * 2])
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

function CarMap:drawPin(x, y)
    local colors, size = self.colors, CarMap.pinPoints * self.point
    graphics2d.drawCircle(x, y, size, colors.pinEdge)
    graphics2d.drawCircle(x, y, size * 0.8, colors.pin)
    graphics2d.drawCircle(x, y, size * 0.3, colors.pinEdge)
end

function CarMap:drawChevrons(route)
    local chevron, colors = self.chevron, self.colors
    local spacing, size = math.max(CarMap.chevronSpacing, CarMap.chevronGap * self.point), CarMap.chevronSize * self.point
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

-- Draws the car as a white disc with a blue arrow that points where it drives, over a soft shadow.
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
    marker.color, marker.borderWidth, marker.borderColor = colors.car, 1.5 * self.scale, colors.carEdge
    graphics2d.drawShape(rect, marker)
    local cosine, sine = math.cos(angle), math.sin(angle)
    for index, point in ipairs(carShape) do
        local vertex = self.car[index]
        vertex[1] = x + (point[1] * cosine - point[2] * sine) * size
        vertex[2] = y + (point[1] * sine + point[2] * cosine) * size
    end
    graphics2d.drawPolygon(self.car, colors.carArrow)
end

-- Draws the names in the color of their kind, streets and places, each with a halo that keeps it legible over the map.
function CarMap:drawLabels()
    local style, colors = self.labelStyle, self.colors
    style.size = CarMap.labelPoints * self.scale
    style.outlineWidth = 3 * self.scale
    for index = 1, self.labelCount do
        local label = self.labels[index]
        if label.kind == 'water' then
            style.color, style.outlineColor = colors.waterLabel, colors.placeHalo
        elseif label.kind == 'park' then
            style.color, style.outlineColor = colors.parkLabel, colors.placeHalo
        else
            style.color, style.outlineColor = colors.label, colors.halo
        end
        style.rotation = label.rotation
        graphics2d.drawText(nil, label.text, label.x, label.y, style)
    end
end

return CarMap
