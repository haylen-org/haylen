local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local scene = require('haylen.scene')
local viewport = require('haylen.viewport')
local window = require('haylen.window')

local Cluster = require('cluster')
local Controls = require('controls')
local Drive = require('drive')
local Layout = require('layout')
local Media = require('media')
local Panels = require('panels')
local Style = require('style')

local Cockpit = haylen.class('Cockpit', scene.Scene)

local iconNames = {'haylen', 'weather', 'thermometer', 'wifi', 'bluetooth', 'flag', 'bolt', 'tyre', 'leaf', 'traction', 'lane', 'cruise', 'trip', 'wheel', 'car', 'coolant'}

function Cockpit:load()
    self.media = Media.load()
end

function Cockpit:enter()
    Style.load()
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
    self.backdrop = {pivotX = 0, pivotY = 0}
    self:layOut()
    self:listen('windowResized', function() self:layOut() end)
    self:listen('windowSafeAreaChanged', function() self:layOut() end)
    if haylen.platform == 'headless' then
        require('tour').start(self)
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
        local bounds = self.layout.bounds
        self.backdrop.width, self.backdrop.height = bounds.width, bounds.height
    end
end

function Cockpit:update(dt)
    self.drive:update(dt)
    self.controls:update(dt)
    self.media:update(dt)
end

function Cockpit:render()
    local layout, drive, panels, cluster = self.layout, self.drive, self.panels, self.cluster
    if not layout.bounds then
        return
    end
    graphics2d.beginScreen()
    graphics2d.draw(Style.backdrop, layout.x, layout.y, self.backdrop)
    if layout.landscape then
        graphics2d.drawVector(self.chrome, layout.x, layout.y, self.backdrop)
        cluster:drawSideGauges(layout, drive)
    end

    cluster:drawGauge(layout.gauge, drive)
    cluster:drawRoad(layout.gauge, layout.road, drive)
    cluster:drawSpeed(layout.gauge, drive)
    cluster:drawStrip(layout.strip, drive)
    panels:drawStatus(layout.status, drive, self.controls)
    panels:drawNavigation(layout.navigation, drive)
    panels:drawTrip(layout.trip, drive, layout.scale)
    panels:drawBattery(layout.battery, drive)
    panels:drawConsumption(layout.consumption, drive)
    panels:drawTyres(layout.tyres, drive)
    panels:drawAssistants(layout.assistants, drive)
    self.controls:draw(layout)
end

function Cockpit:exit()
    self.media:close()
end

return Cockpit
