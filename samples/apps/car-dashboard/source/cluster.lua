local graphics2d = require('haylen.graphics2d')

local Drive = require('drive')
local Style = require('style')
local Text = require('text')

local Cluster = {}
Cluster.__index = Cluster

local startAngle = math.rad(141)
local sweep = math.rad(258)
local spectrum = {
    {0, 0, 64, 202}, {0.17, 0, 165, 255}, {0.32, 8, 228, 255},
    {0.44, 102, 131, 252}, {0.54, 216, 76, 255}, {0.67, 148, 44, 241},
    {0.8, 254, 47, 160}, {0.93, 255, 109, 20}, {1, 255, 174, 34},
}

local ringLines = {{1.06, 0, 1}, {1.005, 0.38, 1.22}, {0.998, 1, 1.6}, {0.985, 1, 1.32}, {0.944, 0.99, 1.03}, {0.875, 0.84, 0.68}, {0.858, 0.23, 0.56}, {0.849, 0, 0.48}}
local sideLeft = {'#FFFF285B', '#FFEF2859', '#FFEE1478', '#FFD635C7', '#FF8E51E9', '#FF1CA2F4', '#FF00C9F5', '#FF04D1F7', '#FF02C3EC'}
local sideRight = {'#FF01E991', '#FF00ED80', '#FF08F378', '#FF1EF02E', '#FF6DF62E', '#FFE6FA17', '#FFF7E622', '#FFFBCC39', '#FFFFAD32'}
local gearEdge = {borderWidth = 1.5, borderColor = '#FF164668'}
local capGlow = {kind = 'ellipse', softness = 28}
local roadIndices = {1, 2, 3, 1, 3, 4}

function Cluster.gaugeAngle(fraction)
    -- The scale gives the lower speeds more of the dial.
    local middle = 100 / Drive.maxSpeed
    local progress = fraction <= middle and 0.5 * fraction / middle or 0.5 + 0.5 * (fraction - middle) / (1 - middle)
    return startAngle + sweep * progress
end

function Cluster.colorAt(position, alpha, brightness)
    local first, last = spectrum[1], spectrum[#spectrum]
    for index = 2, #spectrum do
        if position <= spectrum[index][1] then
            first, last = spectrum[index - 1], spectrum[index]
            break
        end
    end
    local t = (position - first[1]) / (last[1] - first[1])
    local function channel(index)
        return math.floor(math.min(255, (first[index] + (last[index] - first[index]) * t) * brightness))
    end
    return string.format('#%02X%02X%02X%02X', math.floor(alpha * 255), channel(2), channel(3), channel(4))
end

function Cluster.makeRing(x, y, radius, stopAngle, lit)
    local vertices, indices = {}, {}
    local stepCount = math.max(1, math.ceil((stopAngle - startAngle) / math.rad(3)))
    for step = 0, stepCount do
        local angle = startAngle + (stopAngle - startAngle) * step / stepCount
        local fraction = (angle - startAngle) / sweep
        local cosine, sine = math.cos(angle), math.sin(angle)
        for _, line in ipairs(ringLines) do
            local alpha = lit and line[2] or line[2] * (0.29 + 0.55 * fraction)
            local brightness = lit and line[3] or line[3] * 0.83
            local edge = radius * line[1]
            vertices[#vertices + 1] = {x = x + cosine * edge, y = y + sine * edge, color = Cluster.colorAt(fraction, alpha, brightness)}
        end
        if step > 0 then
            local first = (step - 1) * #ringLines
            for row = 1, #ringLines - 1 do
                local a, b = first + row, first + row + #ringLines
                local offset = #indices
                indices[offset + 1], indices[offset + 2], indices[offset + 3] = a, b, b + 1
                indices[offset + 4], indices[offset + 5], indices[offset + 6] = a, b + 1, a + 1
            end
        end
    end
    return graphics2d.newMesh(nil, vertices, indices)
end

function Cluster.new(images, icons)
    local self = setmetatable({images = images, icons = icons, ticks = {}}, Cluster)
    self.surface = {{x = 0, y = 0}, {x = 0, y = 0}, {x = 0, y = 0}, {x = 0, y = 0}}
    self.carOptions = {pivotX = 0.5, pivotY = 1}
    self.roadOrder = {fadeEdges = false}
    self.rail = {{x = 0, y = 0}, {x = 0, y = 0}, {x = 0, y = 0}, {x = 0, y = 0}}
    return self
end

function Cluster:layOut(gauge)
    local x, y, radius = gauge.x, gauge.y, gauge.radius
    self.track = Cluster.makeRing(x, y, radius, startAngle + sweep, false)
    self.litSpeed = nil
    for speed = 0, Drive.maxSpeed, 10 do
        local angle = Cluster.gaugeAngle(speed / Drive.maxSpeed)
        local major = speed % 20 == 0
        local outer, inner = radius * 0.882, radius * (major and 0.809 or 0.845)
        local labelRadius = radius * (speed >= 100 and 0.711 or 0.733)
        local cosine, sine = math.cos(angle), math.sin(angle)
        self.ticks[speed // 10 + 1] = {
            x1 = x + cosine * outer, y1 = y + sine * outer,
            x2 = x + cosine * inner, y2 = y + sine * inner,
            labelX = x + cosine * labelRadius, labelY = y + sine * labelRadius,
            color = Cluster.colorAt((angle - startAngle) / sweep, major and 0.88 or 0.52, 1),
            label = major and tostring(speed) or nil,
        }
    end
end

function Cluster:drawGauge(gauge, drive)
    local x, y, radius = gauge.x, gauge.y, gauge.radius
    local speed = math.min(Drive.maxSpeed, math.floor(drive.speed * 3.6 + 0.5))
    if self.litSpeed ~= speed then
        self.litSpeed = speed
        self.litAngle = Cluster.gaugeAngle(speed / Drive.maxSpeed)
        self.litRing = speed > 0 and Cluster.makeRing(x, y, radius, self.litAngle, true) or nil
    end

    local halo, face = radius * 1.28, radius * 0.864
    Style.drawShape(x - halo, y - halo, halo * 2, halo * 2, 0, '#A8798BF6', Style.glow)
    Style.drawShape(x - face, y - face, face * 2, face * 2, 0, '#FFFFFFFF', Style.face)
    graphics2d.drawArc(x, y, radius * 1.078, 1.7, startAngle + 0.08, startAngle + sweep - 0.08, '#763F57A3')
    Style.drawShape(x - radius * 1.17, y - radius * 0.91, radius * 0.71, radius * 1.14, 0, '#58FFFFFF', Style.glowCyan)
    Style.drawShape(x - radius * 0.38, y - radius * 1.32, radius * 1.15, radius * 0.59, 0, '#81FFFFFF', Style.glowMagenta)
    self.track:draw()
    if self.litRing then
        self.litRing:draw()
        local angle = self.litAngle
        local capX = x + math.cos(angle) * radius * 0.941
        local capY = y + math.sin(angle) * radius * 0.941
        local glow = angle < math.rad(238) and Style.glowCyan or Style.glowMagenta
        Style.drawShape(capX - 37, capY - 37, 74, 74, 0, '#BEFFFFFF', glow)
        graphics2d.drawLine(x + math.cos(angle) * radius * 0.888, y + math.sin(angle) * radius * 0.888, x + math.cos(angle) * radius * 0.997, y + math.sin(angle) * radius * 0.997, 4.5, '#FFF4F2FF')
    end

    for _, tick in ipairs(self.ticks) do
        graphics2d.drawLine(tick.x1, tick.y1, tick.x2, tick.y2, tick.label and 2.4 or 1.5, tick.color)
        if tick.label then
            Style.drawText(tick.label, tick.labelX, tick.labelY, radius * 0.084, Style.color.muted, 0.5, 0.5)
        end
    end
end

function Cluster:drawSpeed(gauge, drive)
    local x, y, radius = gauge.x, gauge.y, gauge.radius
    local pillY, pillWidth, pillHeight = y - radius * 0.5, radius * 0.36, radius * 0.185
    Style.drawShape(x - pillWidth * 0.5, pillY, pillWidth, pillHeight, pillHeight * 0.5, '#FF071423', gearEdge)
    Style.drawText(drive.arrived and 'P' or 'D', x, pillY + pillHeight * 0.5, radius * 0.12, Style.color.text, 0.5, 0.5, true)
    Style.drawText(Text.format('%d', drive.speed * 3.6, 1), x, y - radius * 0.076, radius * 0.46, Style.color.text, 0.5, 0.5, true)
    Style.drawText('km/h', x, y + radius * 0.192, radius * 0.099, Style.color.muted, 0.5, 0.5)
end

function Cluster:project(distance, lane)
    local scale = 18 / (distance + 18)
    local y = self.horizonY + (self.bottomY - self.horizonY) * scale
    return self.centerX + lane * self.laneWidth * scale, y, scale
end

function Cluster:drawLane(near, far, left, right, nearColor, farColor)
    local vertices = self.surface
    vertices[1].x, vertices[1].y = self:project(far, left)
    vertices[2].x, vertices[2].y = self:project(far, right)
    vertices[3].x, vertices[3].y = self:project(near, right)
    vertices[4].x, vertices[4].y = self:project(near, left)
    vertices[1].color, vertices[2].color = farColor, farColor
    vertices[3].color, vertices[4].color = nearColor, nearColor
    graphics2d.drawMesh(nil, vertices, roadIndices, self.roadOrder)
end

function Cluster:drawRoad(gauge, road, drive)
    self.centerX, self.horizonY = gauge.x, road.y
    self.bottomY, self.laneWidth = road.y + road.height, road.width * 0.305
    self:drawLane(0, 6, -1.64, 1.64, '#00072B56', '#BD073566')
    self:drawLane(6, 150, -1.64, 1.64, '#BD073566', '#00041C3A')
    if drive.laneAssist then
        self:drawLane(0, 3, -0.83, 0.83, '#0000514F', '#8400514F')
        self:drawLane(3, 150, -0.83, 0.83, '#8400514F', '#0000584F')
    end
    for side = -1, 1, 2 do
        local edge = 1.57 * side
        self:drawLane(0, 4, edge - 0.082, edge + 0.082, '#000A8DFF', '#3A0A8DFF')
        self:drawLane(4, 150, edge - 0.082, edge + 0.082, '#3A0A8DFF', '#000B9DFF')
        self:drawLane(0, 3, edge - 0.022, edge + 0.022, '#0014B8FF', '#FF14B8FF')
        self:drawLane(3, 150, edge - 0.022, edge + 0.022, '#FF14B8FF', '#000B9DFF')
        local lane = 0.83 * side
        if drive.laneAssist then
            self:drawLane(0, 4, lane - 0.055, lane + 0.055, '#0000E593', '#5C00E593')
            self:drawLane(4, 150, lane - 0.055, lane + 0.055, '#5C00E593', '#0000DE9A')
            self:drawLane(0, 3, lane - 0.015, lane + 0.015, '#0000F1A7', '#FF00F1A7')
            self:drawLane(3, 150, lane - 0.015, lane + 0.015, '#FF00F1A7', '#0000DE9A')
        end
        for index = 0, 11 do
            local distance = index * 10 - drive.travelled % 10
            if distance + 3 > 0 then
                self:drawLane(math.max(0, distance), distance + 3, lane - 0.008, lane + 0.008, '#C06DDEFF', '#1177B4E9')
            end
        end
    end

    local options = self.carOptions
    for _, car in ipairs(drive.traffic) do
        local x, y, scale = self:project(car.distance, car.lane * 1.38)
        local width = self.laneWidth * scale * 0.76
        options.width, options.height, options.color = width, width * 0.75, '#FF278CEE'
        graphics2d.draw(self.images.rear, x, y, options)
    end
    local x, y, scale = self:project(2.4, 0)
    local width = self.laneWidth * scale * 1.09
    options.width, options.height, options.color = width, width * 0.75, '#FFFFFFFF'
    graphics2d.draw(self.images.rear, x, y, options)

    if drive.acceleration < -0.6 then
        Style.drawShape(x - width * 0.42, y - width * 0.45, width * 0.84, width * 0.052, 4, '#C9FF305B', capGlow)
    end
    local lit, direction = drive:signal()
    if lit then
        Style.drawShape(x + width * (0.35 * direction - 0.04), y - width * 0.46, width * 0.085, width * 0.055, 4, '#F9FFB138', capGlow)
    end
end

function Cluster:drawStrip(strip, drive)
    local x, mid, width = strip.x, strip.y + strip.height * 0.5, strip.width
    Style.drawShape(x, strip.y, width, strip.height, strip.height * 0.5, '#FFFFFFFF', Style.panel)
    local icons = self.icons
    Style.drawIcon(icons.lane, x + width * 0.123, mid, 47, drive.laneAssist and '#FF67FF32' or Style.color.faint)
    Style.drawIcon(icons.cruise, x + width * 0.3, mid, 37, Style.color.green)
    Style.drawText(Text.format('%d ', drive.cruise, 1), x + width * 0.341, mid - 10, 24, '#FF70FF70', 0, 0.5, true)
    Style.drawText('km/h', x + width * 0.35, mid + 13, 15, Style.color.text, 0, 0.5)
    Style.drawIcon(icons.wheel, x + width * 0.55, mid, 41, Style.color.muted)
    Style.drawIcon(icons.car, x + width * 0.72, mid, 43, drive.tractionActive and Style.color.amber or Style.color.muted)
    local last = x + width * 0.885
    graphics2d.drawArc(last, mid, 16, 2.6, 0, math.pi * 2, Style.color.muted)
    Style.drawText('A', last, mid, 22, Style.color.muted, 0.5, 0.5, true)
end

function Cluster.railX(side, y, offset)
    local distance = (y - 419) / 252
    local inset = 12 + 60 * distance * distance + offset
    return side < 0 and inset or 1672 - inset
end

function Cluster:railSegment(side, y1, y2, offset, width, top, bottom)
    local vertices = self.rail
    vertices[1].x, vertices[1].y = Cluster.railX(side, y1, offset), y1
    vertices[2].x, vertices[2].y = Cluster.railX(side, y1, offset + width), y1
    vertices[3].x, vertices[3].y = Cluster.railX(side, y2, offset + width), y2
    vertices[4].x, vertices[4].y = Cluster.railX(side, y2, offset), y2
    vertices[1].color, vertices[2].color = top, top
    vertices[3].color, vertices[4].color = bottom, bottom
    graphics2d.drawMesh(nil, vertices, roadIndices, self.roadOrder)
end

local railStops = {
    '#007A8EBF', '#424D638E', '#E2A1B4DB', '#DAB9C4E7', '#CD627CB1', '#C051639C',
    '#C26782C0', '#DBA4B7E2', '#E6BAC7EA', '#795C6F9D', '#007A8EBF',
}

function Cluster:drawSideGauges(drive)
    for side = -1, 1, 2 do
        for index = 1, #railStops - 1 do
            local y = 169 + (index - 1) * 50
            self:railSegment(side, y, y + 50, 0, 4.3, railStops[index], railStops[index + 1])
        end

        local left = side < 0
        local colors = left and sideLeft or sideRight
        local power = drive.power
        local limit = power >= 0 and 5 + 4 * math.min(power / 85, 1) or 5 - 4 * math.min(-power / 52, 1)
        for index, color in ipairs(colors) do
            local y = 295 + (index - 1) * 27
            local active
            if left then
                active = (10 - index) / 9 <= drive.coolant
            else
                local reading = 10 - index
                active = reading >= math.min(limit, 5) and reading <= math.max(limit, 5)
            end
            local segment = active and color or '#C5' .. color:sub(4)
            self:railSegment(side, y, y + 23.5, 6.5, 14, segment, segment)
        end

        local x = left and 56 or 1615
        if left then
            Style.drawText('H', x, 270, 23, Style.color.text, 0.5, 0.5)
            Style.drawIcon(self.icons.coolant, x + 1, 432, 36, Style.color.text)
            Style.drawText('C', x, 554, 23, Style.color.text, 0.5, 0.5)
        else
            Style.drawIcon(self.icons.bolt, x, 245, 23, power >= 0 and '#FF57D9FF' or '#FF8BAECB')
            Style.drawText('Power', x, 271, 15, Style.color.text, 0.5, 0.5)
            Style.drawText('Regen', x, 554, 15, Style.color.text, 0.5, 0.5)
            Style.drawIcon(self.icons.bolt, x, 582, 23, power < 0 and '#FF58FFC5' or '#FF8BAECB')
        end
    end
end

return Cluster
