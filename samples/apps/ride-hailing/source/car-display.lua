-- The app on the displays of the car: the car of the driver, the guidance of its trips and a city map for each display that the plugin `rides-car` adds, the car display, the Dashboard and the instrument cluster of CarPlay and the car display of Android Auto and Android Automotive OS. Each map draws on an output of its display while the plugin adds it, so it comes and goes with the car, also while the phone shows another app or the car started the app alone.
local display = require('haylen.display')
local events = require('haylen.events')
local haylen = require('haylen')
local log = require('haylen.log')
local window = require('haylen.window')

local car = require('rides-car')

local CarButtons = require('car-buttons')
local CarDrive = require('car-drive')
local CarGuidance = require('car-guidance')
local CarMap = require('car-map')
local Places = require('data.places')

local CarDisplay = haylen.class('CarDisplay')

-- The surfaces of the plugin that show a map, and the car display of each platform, which pans, previews the trips and shows the buttons of the car.
CarDisplay.surfaces = {'carplay', 'dashboard', 'cluster', 'androidAuto'}
CarDisplay.carSurfaces = {ios = 'carplay', android = 'androidAuto'}
-- How much one press of a zoom button zooms, and the range of the zoom.
CarDisplay.zoomStep = 1.3
CarDisplay.minZoom = 0.5
CarDisplay.maxZoom = 2.5

-- Starts the car at the corner of the rider, with a map for each display of the car, whose listeners live as long as `owner`.
function CarDisplay:init(owner)
    self.owner = owner
    local corner = Places.here.corner
    self.drive = CarDrive(corner[1], corner[2])
    self.guidance = CarGuidance(owner, self.drive, car)
    self.buttons = CarButtons(owner, car)
    -- The car display and the Dashboard share the zoom that the zoom buttons change, and the cluster has the zoom that the car changes.
    self.zoom, self.clusterZoom = {zoom = 1}, {zoom = 1}
    self.views = {}
    for index, surface in ipairs(CarDisplay.surfaces) do
        local zoom = surface == 'cluster' and self.clusterZoom or self.zoom
        self.views[index] = {display = car.displays[surface], map = CarMap(self.drive, zoom, self.guidance), output = nil}
        if surface == CarDisplay.carSurfaces[haylen.platform] then
            self.carView = self.views[index]
        end
    end

    for _, shown in ipairs(display.list()) do
        self:open(shown.id)
    end
    events.on('displayConnected', function(info) self:open(info.display) end, {owner = owner})
    events.on('outputClosed', function(info) self:closed(info.output) end, {owner = owner})
    if not car.supported() then
        return
    end

    local carMap = self.carView.map
    car.on('recenter', function() carMap:recenter() end, {owner = owner})
    car.on('preview', function(event) carMap:preview(event.trip) end, {owner = owner})
    car.on('zoom', function(event) CarDisplay.changeZoom(self.zoom, event) end, {owner = owner})
    car.on('clusterZoom', function(event) CarDisplay.changeZoom(self.clusterZoom, event) end, {owner = owner})
end

-- Zooms a zoom by the factor of a pinch, or in or out by one step for the direction of a button, within its range.
function CarDisplay.changeZoom(zoom, event)
    local step = event.factor or (event.direction == 'in' and CarDisplay.zoomStep or 1 / CarDisplay.zoomStep)
    zoom.zoom = math.max(CarDisplay.minZoom, math.min(CarDisplay.maxZoom, zoom.zoom * step))
end

-- Opens an output on a display of the car that connected, in the color of the ground of the night map, which shows until the first frame of the map.
function CarDisplay:open(id)
    for _, view in ipairs(self.views) do
        if view.display == id and view.output == nil then
            view.output = display.open(id, {clearColor = CarMap.palettes.night.ground})
            log.info('The map draws on the display "' .. id .. '".')
        end
    end
end

function CarDisplay:closed(output)
    for _, view in ipairs(self.views) do
        if view.output == output then
            view.output = nil
        end
    end
end

-- Whether a map of the car shows now.
function CarDisplay:isShown()
    for _, view in ipairs(self.views) do
        if view.output and view.output.shown then
            return true
        end
    end
    return false
end

-- Drives the car and its guidance, and asks for every frame while a map of the car shows, since the car and the traffic move by themselves.
function CarDisplay:update(dt)
    self.delta = dt
    self.drive:update(dt)
    self.guidance:update(dt)
    if self:isShown() then
        window.requestRedraw()
    end
end

-- Draws the map of every display of the car that shows, and the images of the buttons of the car display once for its scale.
function CarDisplay:render()
    local dt = self.delta or 0
    for _, view in ipairs(self.views) do
        if view.output and view.output.shown then
            view.map:draw(view.output, dt, view.display)
        end
    end

    -- A platform without a car display of the plugin has no view of it.
    local output = self.carView and self.carView.output
    if car.supported() and output and output.shown then
        self.buttons:request(output.pixelDensity)
    end
    self.buttons:render()
end

return CarDisplay
