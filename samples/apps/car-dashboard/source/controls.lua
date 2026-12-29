local graphics2d = require('haylen.graphics2d')
local ui = require('haylen.ui')

local Console = require('console')
local Style = require('style')
local Text = require('text')

local Controls = {}
Controls.__index = Controls

local dock = {
    {id = 'home', label = 'Home'},
    {id = 'navigation', label = 'Navigation'},
    {id = 'music', label = 'Music'},
    {id = 'phone', label = 'Phone'},
    {id = 'apps', label = 'Apps'},
    {id = 'settings', label = 'Settings'},
}

local smallButton = {borderWidth = 1.25, borderColor = '#FF223859'}
local mapButton = {borderWidth = 1.6, borderColor = '#FF255986'}

function Controls.new(owner, drive, map, media)
    local self = setmetatable({owner = owner, drive = drive, map = map, media = media}, Controls)
    self.zones = {
        {id = 'driver', label = 'Driver', setpoint = 22, actual = 21, seat = 3, automatic = true},
        {id = 'passenger', label = 'Passenger', setpoint = 22, actual = 21, seat = 3, automatic = true},
    }
    self.cabinTemperature = 21
    self.gui = ui.mount(ui.stack{
        anchor = 'stretch',
        ui.stack{id = 'console', width = 1, height = 1, anchor = 'topLeft', anchorTo = 'parent'},
        ui.stack{id = 'dock-controls', anchor = 'stretch', anchorTo = 'parent'},
        ui.stack{id = 'map-controls', anchor = 'stretch', anchorTo = 'parent'},
    }, {owner = owner, sharedFocus = true})
    local tabs = {}
    for index, item in ipairs(dock) do
        tabs[index] = {id = item.id, root = function()
            return Console(item.id, self.drive, self.media, function() self:select('home') end)
        end}
    end
    self.tabs = ui.newNavigationTabs{gui = self.gui, id = 'console', tabs = tabs, owner = owner}
    self.tabs:on('change', function(event)
        self.gui:set('map-controls', {visible = event.selected == 'home'})
    end, {owner = owner})
    return self
end

function Controls:select(id)
    self.tabs:select(id)
end

function Controls:home()
    return self.tabs.selected == 'home'
end

function Controls:change(zone, delta)
    zone.setpoint = math.max(16, math.min(28, zone.setpoint + delta))
    self:showTemperature(zone)
end

function Controls.temperatureHint(zone)
    return Text.format('%.1f °C', zone.setpoint, 0.1)
end

function Controls.seatHint(zone)
    return zone.seat == 0 and 'Off' or Text.format('Level %d', zone.seat, 1)
end

function Controls:compassHint()
    return self.map.northUp and 'North up' or 'Heading up'
end

function Controls:showTemperature(zone)
    local hint = Controls.temperatureHint(zone)
    self.gui:set(zone.id .. '-down', {accessibilityHint = hint})
    self.gui:set(zone.id .. '-up', {accessibilityHint = hint})
end

function Controls:heatSeat(zone)
    zone.seat = (zone.seat + 1) % 4
    self.gui:set(zone.id .. '-seat', {accessibilityHint = Controls.seatHint(zone)})
end

function Controls:toggleClimate(zone)
    zone.automatic = not zone.automatic
    self.gui:set(zone.id .. '-auto', {text = zone.automatic and 'AUTO' or 'OFF'})
end

function Controls:update(dt)
    for _, zone in ipairs(self.zones) do
        local target = zone.automatic and zone.setpoint or 24
        target = target + zone.seat * 0.12
        zone.actual = target + (zone.actual - target) * math.exp(-dt * 0.05)
    end
    self.cabinTemperature = (self.zones[1].actual + self.zones[2].actual) * 0.5
end

function Controls.button(nodes, layout, options, x, y, width, height)
    options.anchor = 'topLeft'
    options.anchorTo = 'parent'
    local bounds = layout:screenRect(x, y, width, height)
    options.margin = {bounds.y - layout.safeY, 0, 0, bounds.x - layout.safeX}
    options.width, options.height = bounds.width, bounds.height
    options.variant = options.variant or 'toolbar'
    options.cursor = 'pointingHand'
    nodes[#nodes + 1] = ui.button(options)
end

function Controls:build(layout)
    local nodes, mapNodes, dockButtons = {}, {}, {}
    local nav = layout.navigation
    local bounds = layout:screenRect(nav.x, nav.y, nav.width, nav.height)
    self.gui:set('console', {width = bounds.width, height = bounds.height, margin = {bounds.y - layout.safeY, 0, 0, bounds.x - layout.safeX}})
    local scale = layout.scale
    self.round = {metrics = {controlRadius = 28 * scale, controlPaddingX = 0, iconSize = 31 * scale}}
    self.autoStyle = {metrics = {controlHeight = 28 * scale, controlRadius = 8 * scale, controlPaddingX = 0}, fonts = {button = {size = 19 * scale}}, colors = {text = '#FFD369FF'}}
    local mapX, mapY = nav.x + nav.width - 66, nav.y + 149
    local mapActions = {
        {id = 'search', label = 'Choose destination', run = function() self:select('navigation') end},
        {id = 'plus', label = 'Zoom in', run = function() self.map:changeZoom(1.3) end},
        {id = 'minus', label = 'Zoom out', run = function() self.map:changeZoom(1 / 1.3) end},
        {id = 'compass', label = 'Change map orientation', run = function()
            self.map.northUp = not self.map.northUp
            self.gui:set('map-compass', {accessibilityHint = self:compassHint()})
        end},
    }
    local offsets = {0, 63, 113, 175}
    self.mapX, self.mapY = mapX, mapY
    for index, action in ipairs(mapActions) do
        local y = mapY + offsets[index]
        local options = {id = 'map-' .. action.id, icon = 'icons/' .. action.id .. '.svg', iconColor = 'text', style = self.round, accessibilityLabel = action.label, onClick = action.run}
        if action.id == 'compass' then
            options.iconColor = false
            options.accessibilityHint = self:compassHint()
        end
        local height = (index == 2 or index == 3) and 50 or 54
        Controls.button(mapNodes, layout, options, mapX - 27, y - height * 0.5, 54, height)
    end

    local bar = layout.dock
    local width = bar.width / #dock
    local dockStyle = {
        metrics = {controlRadius = 18 * scale, controlPaddingX = 0, iconSize = 38 * scale, contentSpacing = 8 * scale},
        fonts = {button = {size = 15.5 * scale}},
        colors = {text = '#FFD3DCF6'},
    }
    for index, item in ipairs(dock) do
        local x, y = bar.x + width * (index - 0.5), bar.y + bar.height * 0.46
        dockButtons[index] = {x = x, y = y, id = item.id}
        local label = item.id ~= 'home' and item.label or nil
        local options = {
            id = 'dock-' .. item.id, text = label, accessibilityLabel = item.label, icon = 'icons/' .. item.id .. '.svg',
            iconPlacement = 'top', style = dockStyle, autofocus = item.id == 'home',
            onClick = function() self:select(item.id) end,
        }
        Controls.button(nodes, layout, options, x - width * 0.472, y - 36, width * 0.944, 76)
    end

    self:buildZone(nodes, layout, self.zones[1], layout.driver, false)
    self:buildZone(nodes, layout, self.zones[2], layout.passenger, true)
    self.dockButtons = dockButtons
    self.gui:replaceChildren('map-controls', mapNodes)
    self.gui:replaceChildren('dock-controls', nodes)
end

function Controls:buildZone(nodes, layout, zone, rect, mirrored)
    local gaps = rect.width / 355
    local center = rect.x + (mirrored and 220 or 139) * gaps
    local first = center - 108 * gaps
    local second = center + 98 * gaps
    if mirrored then
        first, second = center - 102 * gaps, center + 101 * gaps
    end
    local seatX = rect.x + (mirrored and 32 or 321) * gaps
    local y = rect.y + 39
    zone.x, zone.y, zone.first, zone.second, zone.seatX = center, y, first, second, seatX
    local down = {id = zone.id .. '-down', icon = 'icons/minus.svg', accessibilityLabel = 'Decrease ' .. zone.label:lower() .. ' temperature', accessibilityHint = Controls.temperatureHint(zone), style = self.round, onClick = function() self:change(zone, -0.5) end}
    local up = {id = zone.id .. '-up', icon = 'icons/plus.svg', accessibilityLabel = 'Increase ' .. zone.label:lower() .. ' temperature', accessibilityHint = Controls.temperatureHint(zone), style = self.round, onClick = function() self:change(zone, 0.5) end}
    local seat = {id = zone.id .. '-seat', icon = 'icons/seat.svg', accessibilityLabel = zone.label .. ' seat heating', accessibilityHint = Controls.seatHint(zone), style = self.round, onClick = function() self:heatSeat(zone) end}
    local automatic = {id = zone.id .. '-auto', text = zone.automatic and 'AUTO' or 'OFF', accessibilityLabel = zone.label .. ' automatic climate', style = self.autoStyle, onClick = function() self:toggleClimate(zone) end}
    Controls.button(nodes, layout, down, first - 27, y - 27, 54, 54)
    Controls.button(nodes, layout, up, second - 27, y - 27, 54, 54)
    Controls.button(nodes, layout, seat, seatX - 29, y - 30, 58, 47)
    Controls.button(nodes, layout, automatic, center - 35, y + 12, 70, 30)
end

function Controls:draw(layout)
    if not layout.landscape then
        Style.drawCard(layout.dock, Style.panel)
        Style.drawCard(layout.driver, Style.tripPanel)
        Style.drawCard(layout.passenger, Style.tripPanel)
    end
    if self:home() then
        local x, y = self.mapX, self.mapY
        Style.drawShape(x - 27, y - 27, 54, 54, 27, '#F207152A', mapButton)
        Style.drawShape(x - 27, y + 38, 54, 100, 25, '#F207152A', mapButton)
        graphics2d.drawLine(x - 19, y + 88, x + 19, y + 88, 1, '#FF264560')
        Style.drawShape(x - 27, y + 148, 54, 54, 27, '#F207152A', mapButton)
    end
    for _, control in ipairs(self.dockButtons) do
        if control.id == self.tabs.selected then
            Style.drawShape(control.x - 48, control.y - 36, 96, 74, 18, '#FFFFFFFF', Style.selection)
        end
    end
    for _, zone in ipairs(self.zones) do
        Style.drawShape(zone.first - 27, zone.y - 27, 54, 54, 27, '#E416213B', smallButton)
        Style.drawShape(zone.second - 27, zone.y - 27, 54, 54, 27, '#E416213B', smallButton)
        Style.drawReading(Text.format('%.1f', zone.setpoint, 0.1), '°C', zone.x, zone.y - 14, 36, 25, 0.5)
        for level = 1, 3 do
            local color = level <= zone.seat and Style.color.orange or '#FF472B35'
            Style.drawShape(zone.seatX - 20 + (level - 1) * 14, zone.y + 21, 11, 8, 4, color)
        end
    end
end

return Controls
