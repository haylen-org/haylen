local graphics2d = require('haylen.graphics2d')

local Drive = require('drive')
local Map = require('map')
local Style = require('style')
local Text = require('text')

local Panels = {}
Panels.__index = Panels

local outline = {borderWidth = 1.7, borderColor = '#FF215B8E'}
local terminal = {borderWidth = 1.7, borderColor = '#FFA0B7D4'}
local tileEdge = {borderWidth = 1.2, borderColor = '#FF153955'}
local greenEdge = {borderWidth = 1.2, borderColor = '#FF115246'}
local arrowStroke = {width = 7, color = Style.color.text, cap = 'round', join = 'round'}
local tyreOffsets = {{-1, -0.255}, {1, -0.255}, {-1, 0.265}, {1, 0.265}}
local tiles = {
    {icon = 'leaf', first = 'Eco', color = '#FF55FF70'},
    {icon = 'traction', first = 'Controle', second = 'de tração', color = '#FFBDCCEC'},
    {icon = 'abs', first = 'ABS', color = '#FFFFD423'},
    {icon = 'lane', first = 'Assistente', second = 'de faixa', color = '#FF00F1A9'},
}

function Panels.new(images, icons)
    local self = setmetatable({images = images, icons = icons, map = Map.new()}, Panels)
    self.arrow = graphics2d.newPath()
    self.brandOptions = {width = 53, height = 43, pivotX = 0.5, pivotY = 0.5}
    self.topOptions = {pivotX = 0.5, pivotY = 0.5}
    self.chartLine, self.chartArea, self.chartIndices = {}, {}, {}
    for index = 1, Drive.historySize do
        self.chartLine[index] = {0, 0}
        self.chartArea[index * 2 - 1] = {x = 0, y = 0, color = '#BD00BD52'}
        self.chartArea[index * 2] = {x = 0, y = 0, color = '#0002D38D'}
        if index < Drive.historySize then
            local a = index * 2 - 1
            local n = #self.chartIndices
            self.chartIndices[n + 1], self.chartIndices[n + 2], self.chartIndices[n + 3] = a, a + 2, a + 1
            self.chartIndices[n + 4], self.chartIndices[n + 5], self.chartIndices[n + 6] = a + 2, a + 3, a + 1
        end
    end
    return self
end

function Panels:drawStatus(status, drive, climate)
    local icons = self.icons
    local x, y = status.x, status.y
    local center, right = x + status.width * 0.5, x + status.width
    local compact = status.width < 1200
    local cabinX = compact and x + 163 or x + 213

    Style.drawIcon(icons.weather, x + 21, y + 42, 47, '#FFFFFFFF')
    Style.drawText('24 °C', x + 62, y + 33, 28, Style.color.text, 0, 0.5, true)
    Style.drawText('Externo', x + 66, y + 62, 17, Style.color.muted, 0, 0.5)
    graphics2d.drawLine(cabinX - 36, y + 24, cabinX - 36, y + 65, 1, '#FF34476B')
    Style.drawIcon(icons.thermometer, cabinX + 20, y + 43, 46, Style.color.muted)
    Style.drawText(Text.format('%.0f °C', climate.cabinTemperature, 1), cabinX + 54, y + 33, 28, Style.color.text, 0, 0.5, true)
    Style.drawText('Cabine', cabinX + 57, y + 62, 17, Style.color.muted, 0, 0.5)

    graphics2d.drawVector(icons.haylen, center - 83, y + 39, self.brandOptions)
    Style.drawText('Haylen', center - 43, y + 39, 38, Style.color.text, 0, 0.5, true)
    local statusText = drive.paused and 'SIMULAÇÃO PAUSADA' or 'SIMULAÇÃO'
    Style.drawText(statusText, center - 9, y + 69, 10, '#FFA2B5D8', 0.5, 0.5)

    Style.drawText(Text.clock(drive.clock), right, y + 42, 38, Style.color.text, 1, 0.5, true)
    Style.drawIcon(icons.bluetooth, right - 324, y + 42, 31, Style.color.muted)
    Style.drawIcon(icons.wifi, right - 257, y + 42, 36, Style.color.muted)
    Style.drawText('4G', right - 178, y + 46, 19, Style.color.muted, 1, 0.5)
    for bar = 1, 4 do
        local height = 6 + bar * 5
        Style.drawShape(right - 179 + bar * 9, y + 54 - height, 5, height, 1, Style.color.muted)
    end
end

function Panels:shapeArrow(direction)
    if self.direction == direction then
        return
    end
    self.direction = direction
    local arrow = self.arrow
    arrow:clear()
    arrow:moveTo(0, 22)
    arrow:lineTo(0, 1)
    arrow:quadraticTo(0, -15, 15 * direction, -15)
    arrow:lineTo(38 * direction, -15)
    arrow:moveTo(29 * direction, -25)
    arrow:lineTo(40 * direction, -15)
    arrow:lineTo(29 * direction, -5)
end

function Panels:drawNavigation(card, drive)
    Style.drawCard(card, Style.routePanel)
    local x, y, width, height = card.x, card.y, card.width, card.height
    local footer = y + height - 65
    self.map:draw(x + 1.8, y + 45, width - 3.6, footer - y - 45, drive)
    Style.drawShape(x + 1.8, y + 45, width - 3.6, 79, 0, '#FFFFFFFF', Style.mapShade)
    if drive.segment == #drive.route.blocks then
        Style.drawIcon(self.icons.flag, x + 66, y + 55, 55, Style.color.text)
    else
        local direction = drive.route.turns[drive.segment]
        self:shapeArrow(direction)
        self.arrow:stroke(x + (direction == 1 and 49 or 87), y + 56, arrowStroke)
    end
    local distance = drive.arrived and 'Você chegou' or Text.distance(drive:distanceToTurn(), true)
    local street = drive.arrived and drive.route.name or drive.route.streets[drive.segment]
    Style.drawText(distance, x + 124, y + 40, 34, Style.color.text, 0, 0.5, true)
    Style.drawText(street, x + 124, y + 76, 23, Style.color.muted, 0, 0.5)

    graphics2d.drawLine(x + 2, footer, x + width - 2, footer, 1, '#FF22558C')
    local mid = footer + 32
    local first, second, third = x + width * 0.16, x + width * 0.52, x + width * 0.83
    Style.drawIcon(self.icons.flag, first - 25, mid, 27, Style.color.text)
    Style.drawText(Text.distance(drive:distanceToDestination()), first, mid, 24, Style.color.text, 0, 0.5, true)
    Style.drawText(Text.duration(drive:minutesToDestination() * 60), second, mid, 24, Style.color.text, 0.5, 0.5, true)
    Style.drawText(Text.clock(drive.clock + drive:minutesToDestination() * 60), third, mid, 25, Style.color.text, 0.5, 0.5, true)
    for _, fraction in ipairs({0.37, 0.675}) do
        local line = x + width * fraction
        graphics2d.drawLine(line, mid - 13, line, mid + 13, 1.1, '#FF265274')
    end
end

local function reading(label, value, x, y, scale)
    Style.drawText(label, x, y, 17 * scale, Style.color.muted, 0.5, 0.5)
    Style.drawText(value, x, y + 39 * scale, 24 * scale, Style.color.text, 0.5, 0.5, true)
end

function Panels:drawTrip(card, drive, scale)
    Style.drawCard(card, Style.tripPanel)
    local x, y, width = card.x, card.y, card.width
    Style.drawIcon(self.icons.trip, x + 41, y + 30, 29, Style.color.cyan)
    Style.drawText('Computador de bordo', x + 68, y + 30, 21, Style.color.text, 0, 0.5, true)
    local average = drive:averageEfficiency()
    reading('Trip A', Text.format('%.1f km', drive.trip.distance, 0.1), x + width * 0.175, y + 73 * scale, scale)
    reading('Cons. médio', average and Text.format('%.1f km/kWh', average, 0.1) or '— km/kWh', x + width * 0.51, y + 73 * scale, scale)
    reading('Tempo', Text.duration(drive.trip.seconds), x + width * 0.85, y + 73 * scale, scale)
    for _, fraction in ipairs({0.335, 0.69}) do
        local line = x + width * fraction
        graphics2d.drawLine(line, y + 66 * scale, line, y + 126 * scale, 1, '#FF193857')
    end
end

function Panels:drawBattery(card, drive)
    Style.drawCard(card, Style.panel)
    local x, mid, width = card.x, card.y + card.height * 0.5, card.width
    Style.drawIcon(self.icons.bolt, x + 54, mid, 64, Style.color.green)
    local charge = drive:charge()
    local left = x + 95
    Style.drawText(Text.format('%.0f %%', charge * 100, 1), left, mid - 17, 37, Style.color.text, 0, 0.5, true)
    local barWidth = width - 262
    Style.drawShape(left, mid + 8, barWidth, 26, 6, '#FF092036', terminal)
    Style.drawShape(left + 4, mid + 12, (barWidth - 8) * charge, 18, 3, '#FFFFFFFF', Style.battery)
    Style.drawShape(left + barWidth - 1, mid + 16, 5, 10, 1, '#FFA0B7D4')
    Style.drawText('Autonomia', x + width - 27, mid - 22, 20, Style.color.muted, 1, 0.5)
    Style.drawText(Text.format('%.0f km', drive:range(), 1), x + width - 27, mid + 14, 32, Style.color.text, 1, 0.5, true)
end

function Panels:drawConsumption(card, drive)
    Style.drawCard(card, Style.panel)
    local x, y = card.x, card.y
    Style.drawText('Consumo de energia', x + 27, y + 25, 19, Style.color.text, 0, 0.5, true)
    local chartX, chartY = x + 27, y + 36
    local chartWidth, chartHeight = card.width - 138, card.height - 52
    local low, high = math.huge, -math.huge
    for _, value in ipairs(drive.history) do
        low, high = math.min(value, low), math.max(value, high)
    end
    local span = math.max(1, high - low)
    for index, value in ipairs(drive.history) do
        local px = chartX + chartWidth * (index - 1) / (Drive.historySize - 1)
        local py = chartY + chartHeight * (0.11 + 0.83 * (high - value) / span)
        self.chartLine[index][1], self.chartLine[index][2] = px, py
        local top, bottom = self.chartArea[index * 2 - 1], self.chartArea[index * 2]
        top.x, top.y = px, py
        bottom.x, bottom.y = px, chartY + chartHeight
    end
    graphics2d.drawMesh(nil, self.chartArea, self.chartIndices)
    graphics2d.drawPolyline(self.chartLine, 2.6, Style.color.green, false)
    local valueX = x + card.width - 51
    graphics2d.drawLine(valueX - 49, y + 43, valueX - 49, y + card.height - 22, 1, '#FF14304B')
    local positive = drive.consumption > 0.5
    local use = positive and Text.format('%.1f', 100 / drive.consumption, 0.1) or Text.format('%.1f', drive.consumption, 0.1)
    Style.drawText(use, valueX, y + 57, 30, Style.color.text, 0.5, 0.5, true)
    Style.drawText(positive and 'km/kWh' or 'kWh/100 km', valueX, y + 83, 15, Style.color.text, 0.5, 0.5)
end

function Panels:drawTyres(card, drive)
    Style.drawCard(card, Style.panel)
    local x, y, width, height = card.x, card.y, card.width, card.height
    Style.drawIcon(self.icons.tyre, x + 41, y + 25, 28, Style.color.amber)
    Style.drawText('Pressão dos pneus', x + 69, y + 25, 19, Style.color.text, 0, 0.5, true)
    local cx, cy = x + width * 0.505, y + height * 0.59
    local carHeight = height - 47
    self.topOptions.width, self.topOptions.height = carHeight * 0.5, carHeight
    for index, offset in ipairs(tyreOffsets) do
        local tx, ty = cx + offset[1] * carHeight * 0.285, cy + offset[2] * carHeight
        Style.drawShape(tx - 7, ty - 14, 14, 28, 5, '#FF07DC82')
        Style.drawShape(tx - 4, ty - 12, 2, 24, 1, '#FF76FFC5')
        local valueX = cx + offset[1] * width * 0.187
        Style.drawText(Text.format('%.1f bar', drive.pressure[index], 0.1), valueX, ty - 2, 21, Style.color.text, offset[1] == -1 and 1 or 0, 0.5, true)
    end
    graphics2d.draw(self.images.top, cx, cy, self.topOptions)
end

function Panels:drawAssistants(card, drive)
    Style.drawCard(card, Style.energyPanel)
    local width = (card.width - 41) / 4
    local height = card.height - 27
    for index, tile in ipairs(tiles) do
        local x, y = card.x + 12 + (index - 1) * (width + 5), card.y + 13
        local cx, iconY = x + width * 0.5, y + height * 0.29
        local active = (index == 1 and drive.eco) or (index == 4 and drive.laneAssist)
        local engaged = active or (index == 2 and drive.tractionActive) or (index == 3 and drive.absActive)
        Style.drawShape(x, y, width, height, 19, active and '#D9062930' or '#DC0D2035', active and greenEdge or tileEdge)
        if engaged then
            Style.drawShape(cx - 44, iconY - 39, 88, 78, 0, '#9637B07A', Style.glow)
        end
        local color = engaged and index == 2 and Style.color.amber or tile.color
        if (index == 1 or index == 4) and not active then
            color = Style.color.faint
        end
        if tile.icon == 'abs' then
            graphics2d.drawArc(cx, iconY, 18, 2.1, 0, math.pi * 2, color)
            graphics2d.drawArc(cx, iconY, 24, 2.4, -0.84, 0.84, color)
            graphics2d.drawArc(cx, iconY, 24, 2.4, math.pi - 0.84, math.pi + 0.84, color)
            Style.drawText('ABS', cx, iconY, 13, color, 0.5, 0.5, true)
        else
            Style.drawIcon(self.icons[tile.icon], cx, iconY, 52, color)
        end
        if tile.second then
            Style.drawText(tile.first, cx, y + height * 0.675, 15, Style.color.text, 0.5, 0.5, true)
            Style.drawText(tile.second, cx, y + height * 0.835, 15, Style.color.text, 0.5, 0.5, true)
        else
            Style.drawText(tile.first, cx, y + height * 0.747, 15, Style.color.text, 0.5, 0.5, true)
        end
    end
end

return Panels
