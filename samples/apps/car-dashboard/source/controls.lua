local ui = require('haylen.ui')

local Console = require('console')
local Style = require('style')
local Text = require('text')

local Controls = {}
Controls.__index = Controls

local dock = {
    {id = 'home', label = 'Início'},
    {id = 'navigation', label = 'Navegação'},
    {id = 'music', label = 'Música'},
    {id = 'phone', label = 'Telefone'},
    {id = 'apps', label = 'Apps'},
    {id = 'settings', label = 'Configurações'},
}

local round = {metrics = {controlRadius = 32, controlPaddingX = 0, iconSize = 31}, colors = {text = '#FFF2F5FF'}}
local autoStyle = {metrics = {controlHeight = 28, controlRadius = 8, controlPaddingX = 0}, fonts = {button = {size = 19}}, colors = {text = '#FFD369FF'}}
local smallButton = {borderWidth = 1.25, borderColor = '#FF223859'}
local mapButton = {borderWidth = 1.6, borderColor = '#FF255986'}

function Controls.new(owner, drive, map, media)
    local self = setmetatable({owner = owner, drive = drive, map = map, media = media}, Controls)
    self.zones = {
        {id = 'driver', label = 'motorista', setpoint = 22, actual = 21, seat = 3, automatic = true},
        {id = 'passenger', label = 'passageiro', setpoint = 22, actual = 21, seat = 3, automatic = true},
    }
    self.cabinTemperature = 21
    self.selected = 'home'
    self.gui = ui.mount(ui.stack{id = 'frame', anchor = 'stretch'}, {owner = owner, sharedFocus = true})
    return self
end

function Controls:select(id)
    if id == 'home' then
        if self.presentation then
            self.presentation:dismiss()
        end
        return
    end
    if self.presentation then
        return
    end
    self.selected = id
    local screen = Console(id, self.drive, self.map, self.media)
    self.presentation = ui.present(screen, {
        detents = {'fit'}, maxWidth = 590, owner = self.owner,
        onDismiss = function()
            self.presentation = nil
            self.selected = 'home'
        end,
    })
end

function Controls:change(zone, delta)
    zone.setpoint = math.max(16, math.min(28, zone.setpoint + delta))
    self:showTemperature(zone)
end

function Controls:showTemperature(zone)
    local value = Text.format('%.1f °C', zone.setpoint, 0.1)
    self.gui:set(zone.id .. '-down', {accessibilityHint = value})
    self.gui:set(zone.id .. '-up', {accessibilityHint = value})
end

function Controls:heatSeat(zone)
    zone.seat = (zone.seat + 1) % 4
    local status = zone.seat == 0 and 'desligado' or Text.format('nível %d', zone.seat, 1)
    self.gui:set(zone.id .. '-seat', {accessibilityHint = status})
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

local function button(nodes, layout, options, x, y, width, height)
    options.anchor = 'topLeft'
    options.anchorTo = 'parent'
    options.margin = {y - layout.safeY, 0, 0, x - layout.safeX}
    options.width, options.height = width, height
    options.variant = options.variant or 'toolbar'
    options.cursor = 'pointingHand'
    nodes[#nodes + 1] = ui.button(options)
end

function Controls:build(layout)
    local nodes, mapButtons, dockButtons = {}, {}, {}
    local nav = layout.navigation
    local mapX, mapY = nav.x + nav.width - 66, nav.y + 149
    local mapActions = {
        {id = 'search', label = 'Escolher destino', run = function() self:select('navigation') end},
        {id = 'plus', label = 'Aproximar mapa', run = function() self.map:changeZoom(1.3) end},
        {id = 'minus', label = 'Afastar mapa', run = function() self.map:changeZoom(1 / 1.3) end},
        {id = 'compass', label = 'Alternar orientação do mapa', run = function()
            self.map.northUp = not self.map.northUp
            self.gui:set('map-compass', {accessibilityHint = self.map.northUp and 'Norte para cima' or 'Sentido da viagem para cima'})
        end},
    }
    local offsets = {0, 63, 112, 174}
    for index, action in ipairs(mapActions) do
        local y = mapY + offsets[index]
        mapButtons[index] = {x = mapX, y = y}
        local options = {id = 'map-' .. action.id, icon = 'icons/' .. action.id .. '.svg', iconColor = 'text', style = round, accessibilityLabel = action.label, onClick = action.run}
        if action.id == 'compass' then
            options.iconColor = false
        end
        button(nodes, layout, options, mapX - 27, y - 26, 54, 52)
    end

    local bar = layout.dock
    local width = bar.width / #dock
    local scale = layout.scale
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
        button(nodes, layout, options, x - width * 0.472, y - 36, width * 0.944, 76)
    end

    self:buildZone(nodes, layout, self.zones[1], layout.driver, false)
    self:buildZone(nodes, layout, self.zones[2], layout.passenger, true)
    self.mapButtons, self.dockButtons = mapButtons, dockButtons
    self.gui:replaceChildren('frame', nodes)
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
    local down = {id = zone.id .. '-down', icon = 'icons/minus.svg', accessibilityLabel = 'Diminuir temperatura do ' .. zone.label, style = round, onClick = function() self:change(zone, -0.5) end}
    local up = {id = zone.id .. '-up', icon = 'icons/plus.svg', accessibilityLabel = 'Aumentar temperatura do ' .. zone.label, style = round, onClick = function() self:change(zone, 0.5) end}
    local seat = {id = zone.id .. '-seat', icon = 'icons/seat.svg', accessibilityLabel = 'Aquecimento do banco do ' .. zone.label, style = round, onClick = function() self:heatSeat(zone) end}
    local automatic = {id = zone.id .. '-auto', text = zone.automatic and 'AUTO' or 'OFF', accessibilityLabel = 'Climatização automática do ' .. zone.label, style = autoStyle, onClick = function() self:toggleClimate(zone) end}
    button(nodes, layout, down, first - 27, y - 27, 54, 54)
    button(nodes, layout, up, second - 27, y - 27, 54, 54)
    button(nodes, layout, seat, seatX - 29, y - 30, 58, 47)
    button(nodes, layout, automatic, center - 35, y + 12, 70, 30)
end

function Controls:draw(layout)
    if not layout.landscape then
        Style.drawCard(layout.dock, Style.panel)
        Style.drawCard(layout.driver, Style.tripPanel)
        Style.drawCard(layout.passenger, Style.tripPanel)
    end
    for _, control in ipairs(self.mapButtons) do
        Style.drawShape(control.x - 27, control.y - 27, 54, 54, 27, '#ED07182B', mapButton)
    end
    for _, control in ipairs(self.dockButtons) do
        if control.id == self.selected then
            Style.drawShape(control.x - 48, control.y - 36, 96, 74, 18, '#FFFFFFFF', Style.selection)
        end
    end
    for _, zone in ipairs(self.zones) do
        Style.drawShape(zone.first - 27, zone.y - 27, 54, 54, 27, '#E416213B', smallButton)
        Style.drawShape(zone.second - 27, zone.y - 27, 54, 54, 27, '#E416213B', smallButton)
        Style.drawText(Text.format('%.1f °C', zone.setpoint, 0.1), zone.x, zone.y - 14, 35, Style.color.text, 0.5, 0.5, true)
        for level = 1, 3 do
            local color = level <= zone.seat and Style.color.orange or '#FF472B35'
            Style.drawShape(zone.seatX - 20 + (level - 1) * 14, zone.y + 21, 11, 8, 4, color)
        end
    end
end

return Controls
