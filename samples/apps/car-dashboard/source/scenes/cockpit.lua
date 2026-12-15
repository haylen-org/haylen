local assets = require('haylen.assets')
local display = require('haylen.display')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local log = require('haylen.log')
local scene = require('haylen.scene')
local viewport = require('haylen.viewport')
local window = require('haylen.window')

local car = require('dashboard-car')

local CarButtons = require('car-buttons')
local CarMap = require('car-map')
local Cluster = require('cluster')
local Console = require('console')
local Controls = require('controls')
local Drive = require('drive')
local Guidance = require('guidance')
local Layout = require('layout')
local Map = require('map')
local Media = require('media')
local Panels = require('panels')
local Style = require('style')

local Cockpit = haylen.class('Cockpit', scene.Scene)

-- The displays of CarPlay that show the map: the car display, the Dashboard of CarPlay and the instrument cluster.
local carSurfaces = {'carplay', 'dashboard', 'cluster'}

local iconNames = {'haylen', 'weather', 'thermometer', 'wifi', 'bluetooth', 'flag', 'bolt', 'tyre', 'leaf', 'traction', 'lane', 'cruise', 'trip', 'wheel', 'car', 'coolant'}

function Cockpit:load(context)
    assets.defineGroup('cockpit-icons', {'icons/'})
    context:preload('cockpit-icons'):await()
    self.consoleIcons = Console.loadIcons()
    self.media = Media.load()
end

function Cockpit:enter()
    Style.load()
    Console.installIcons(self.consoleIcons)
    local images = {
        rear = assets.texture('images/car-rear.png', {filter = 'linear', mipmaps = true}),
        top = assets.texture('images/car-top.png', {filter = 'linear', mipmaps = true}),
    }
    local icons = {}
    for _, name in ipairs(iconNames) do
        icons[name] = assets.vectorImage('icons/' .. name .. '.svg')
    end
    self.chrome = assets.vectorImage('ui/cockpit.svg')
    self.drive = Drive.new()
    self.layout = Layout.new()
    self.cluster = Cluster.new(images, icons)
    self.panels = Panels.new(images, icons)
    self.controls = Controls.new(self, self.drive, self.panels.map, self.media)
    self.guidance = Guidance.new(self, self.drive, self.panels.map, car)
    self.carButtons = CarButtons.new(self, car)
    self.delta = 0
    self:followCarDisplays()
    self.camera = graphics2d.newCamera()
    self.canvas = {debugDrawings = false}
    self.backdrop = {pivotX = 0, pivotY = 0}
    self:layOut()
    self:listen('windowResized', function() self:layOut() end)
    self:listen('windowSafeAreaChanged', function() self:layOut() end)
    if haylen.platform == 'headless' then
        require('tour').start(self)
    end
end

-- Each display of CarPlay that shows the map gets a map of its own, with its own camera, names and night, which draws on an output of the display while the plugin adds it, so it comes and goes with the car. The map of the car display pans and previews the trips that the driver looks at there. It and the Dashboard follow the zoom of the map of the cockpit, which the zoom buttons of the car display change, and the instrument cluster has a zoom of its own, which the car changes.
function Cockpit:followCarDisplays()
    self.clusterZoom = {zoom = 1}
    self.carViews = {}
    for index, surface in ipairs(carSurfaces) do
        local zoom = surface == 'cluster' and self.clusterZoom or self.panels.map
        self.carViews[index] = {display = car.displays[surface], map = CarMap.new(self.drive, zoom, self.guidance), output = nil}
    end
    self.carView = self.carViews[1]

    for _, shown in ipairs(display.list()) do
        self:openCarDisplay(shown.id)
    end
    self:listen('displayConnected', function(info) self:openCarDisplay(info.display) end)
    self:listen('outputClosed', function(info)
        for _, view in ipairs(self.carViews) do
            if view.output and info.output == view.output.id then
                view.output = nil
            end
        end
    end)
    if car.available() then
        local carMap = self.carView.map
        car.onRecenter(function() carMap:recenter() end, {owner = self})
        car.onPreview(function(event) carMap:preview(event.trip) end, {owner = self})
        car.onClusterZoom(function(event) Map.changeZoom(self.clusterZoom, event.direction == 'in' and Map.zoomStep or 1 / Map.zoomStep) end, {owner = self})
    end
end

function Cockpit:openCarDisplay(id)
    for _, view in ipairs(self.carViews) do
        if view.display == id and view.output == nil then
            view.output = display.open(id, {clearColor = CarMap.palettes.night.ground})
            log.info('The map draws on the display "' .. id .. '".')
        end
    end
end

function Cockpit:layOut()
    local pixelWidth, pixelHeight = window.framebufferSize()
    if pixelWidth == 0 or pixelHeight == 0 then
        return
    end
    local landscape = pixelWidth >= pixelHeight
    local design = landscape and Layout.landscapeSize or Layout.portraitSize
    local width, height = viewport.designSize()
    if width ~= design[1] or height ~= design[2] then
        viewport.setDesignSize(design[1], design[2])
    end
    local safe = viewport.safeRect()
    if self.layout:update(safe, landscape) then
        self.cluster:layOut(self.layout.gauge)
        self.controls:build(self.layout)
        local layout = self.layout
        local bounds = layout.bounds
        self.camera.viewport = {bounds.x, bounds.y, bounds.width, bounds.height}
        self.camera.zoom = {layout.scale, layout.scale}
        self.camera.x, self.camera.y = layout.width * 0.5, layout.height * 0.5
        self.backdrop.width, self.backdrop.height = layout.width, layout.height
    end
end

function Cockpit:update(dt)
    self.delta = dt
    self.drive:update(dt)
    self.guidance:update(dt)
    self.controls:update(dt)
    self.media:update(dt)
end

function Cockpit:render()
    local layout, drive, panels, cluster = self.layout, self.drive, self.panels, self.cluster
    if not layout.bounds then
        return
    end
    graphics2d.beginWorld(self.camera, self.canvas)
    graphics2d.draw(Style.backdrop, 0, 0, self.backdrop)
    if layout.landscape then
        graphics2d.drawVector(self.chrome, 0, 0, self.backdrop)
        cluster:drawSideGauges(drive)
    end

    cluster:drawGauge(layout.gauge, drive)
    cluster:drawRoad(layout.gauge, layout.road, drive)
    cluster:drawSpeed(layout.gauge, drive)
    cluster:drawStrip(layout.strip, drive)
    panels:drawStatus(layout.status, drive, self.controls, layout.width * 0.5)
    if self.controls:home() then
        panels:drawNavigation(layout.navigation, drive)
    else
        Style.drawCard(layout.navigation, Style.consolePanel)
    end
    panels:drawTrip(layout.trip, drive)
    panels:drawBattery(layout.battery, drive)
    panels:drawConsumption(layout.consumption, drive)
    panels:drawTyres(layout.tyres, drive)
    panels:drawAssistants(layout.assistants, drive)
    self.controls:draw(layout)
    for _, view in ipairs(self.carViews) do
        if view.output and view.output.shown then
            view.map:draw(view.output, self.delta, view.display)
        end
    end
    local carOutput = self.carView.output
    if carOutput and carOutput.shown then
        self.carButtons:request(carOutput.scale)
    end
    self.carButtons:render()
end

function Cockpit:exit()
    Console.removeIcons()
    self.media:close()
end

return Cockpit
