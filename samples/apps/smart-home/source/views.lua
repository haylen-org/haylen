local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local ui = require('haylen.ui')

local Style = require('style')

local Views = {}
Views.__index = Views

local dialSize = 640
local chartWidth, chartHeight = 1480, 400
local clear = {clear = '#00000000'}
local modeColors = {heat = Style.color.accent, cool = Style.color.sky, auto = Style.color.teal, off = '#FF779096'}
local center, radius = dialSize * 0.5, dialSize * 0.365

local function dialAngle(value)
    return math.rad(136 + 268 * math.max(0, math.min(1, (value - 10) / 20)))
end

local function target(name, width, height)
    local image = graphics.newRenderTarget(width, height, {filter = 'linear'})
    local camera = graphics2d.newCamera()
    camera.x, camera.y = width * 0.5, height * 0.5
    ui.setImage(name, image)
    return {camera = camera, image = image}
end

function Views.new()
    local self = setmetatable({}, Views)
    self.dial = target('@home-dial', dialSize, dialSize)
    self.chart = target('@home-power-chart', chartWidth, chartHeight)
    local face = graphics.newImage(256, 256)
    face:fillGradient({kind = 'radial', center = {0.38, 0.26}, stops = {{0, '#FF414D66'}, {0.6, '#FF2D374B'}, {1, '#FF171D2A'}}})
    self.face = {kind = 'ellipse', texture = graphics.newTexture(face, {filter = 'linear'}), borderWidth = 2, borderColor = '#FF46516A', softness = 3}
    self.ticks = {}
    for value = 10, 30 do
        local angle = dialAngle(value)
        local length = value % 5 == 0 and 19 or 12
        local distance = radius + 25 + length * 0.5
        local x, y = center + math.cos(angle) * distance, center + math.sin(angle) * distance
        self.ticks[#self.ticks + 1] = {
            rect = {x - length * 0.5, y - 1.5, length, 3},
            style = {rotation = angle, radius = 1.5, softness = 3, color = value % 5 == 0 and '#FF7E8DA9' or '#FF566682'},
        }
    end
    self.solar, self.indices, self.usage = {}, {}, {}
    for index = 1, 97 do
        self.solar[index * 2 - 1] = {x = 0, y = 0, color = '#8AF4C17B'}
        self.solar[index * 2] = {x = 0, y = 0, color = '#00F4C17B'}
        if index < 97 then
            local top = index * 2 - 1
            local offset = #self.indices
            self.indices[offset + 1], self.indices[offset + 2], self.indices[offset + 3] = top, top + 2, top + 1
            self.indices[offset + 4], self.indices[offset + 5], self.indices[offset + 6] = top + 2, top + 3, top + 1
        end
    end
    for index = 1, 192 do
        self.usage[index] = 0
    end
    self.usageStroke = {width = 6, color = Style.color.teal, join = 'round', cap = 'round', count = 2}
    return self
end

function Views:drawDial(climate)
    local target = self.dial
    graphics2d.beginTarget(target.image, target.camera, clear)
    local start, finish = dialAngle(10), dialAngle(30)
    local faceRadius = radius - 31
    graphics2d.drawShape({center - radius - 20, center - radius - 8, 2 * radius + 40, 2 * radius + 40},
        {kind = 'ellipse', color = '#960B0E17', softness = 32})
    graphics2d.drawEllipse(center, center, radius + 13, radius + 13, '#FF151A25')
    graphics2d.drawShape({center - faceRadius, center - faceRadius, 2 * faceRadius, 2 * faceRadius}, self.face)
    graphics2d.drawArc(center, center, radius, 14, start, finish, '#FF343E54')
    for _, tick in ipairs(self.ticks) do
        graphics2d.drawShape(tick.rect, tick.style)
    end
    local angle = dialAngle(climate.target)
    local color = modeColors[climate.mode]
    if climate.mode ~= 'off' and angle > start then
        graphics2d.drawArc(center, center, radius, 12, start, angle, color)
        graphics2d.drawEllipse(center + math.cos(start) * radius, center + math.sin(start) * radius, 6, 6, color)
        graphics2d.drawEllipse(center + math.cos(angle) * radius, center + math.sin(angle) * radius, 9, 9, color)
    end
    local current = dialAngle(climate.current)
    local x, y = center + math.cos(current) * (radius - 15), center + math.sin(current) * (radius - 15)
    graphics2d.drawEllipse(x, y, 8, 8, '#FF151A25')
    graphics2d.drawEllipse(x, y, 4.6, 4.6, Style.color.ink)
end

function Views:drawEnergy(home)
    local target = self.chart
    graphics2d.beginTarget(target.image, target.camera, clear)
    local left, right, top, bottom = 14, chartWidth - 14, 20, chartHeight - 20
    local peak = 6.5
    for index = 0, 4 do
        local x = left + (right - left) * index / 4
        local y = top + (bottom - top) * index / 4
        graphics2d.drawLine(left, y, right, y, 2, '#FF343D51')
        graphics2d.drawLine(x, top, x, bottom, 2, '#FF343D51')
    end

    for slot = 0, 96 do
        local x = left + (right - left) * slot / 96
        local y = bottom - (bottom - top) * home.solarCurve[math.min(slot + 1, 96)] / peak
        local upper, lower = self.solar[slot * 2 + 1], self.solar[slot * 2 + 2]
        upper.x, upper.y = x, y
        lower.x, lower.y = x, bottom
    end
    graphics2d.drawMesh(nil, self.solar, self.indices)

    local now = math.floor(home:dayShare() * 96) + 1
    for slot = 1, now do
        self.usage[slot * 2 - 1] = left + (right - left) * (slot - 0.5) / 96
        self.usage[slot * 2] = bottom - (bottom - top) * home.usage[slot] / peak
    end
    if now >= 2 then
        self.usageStroke.count = now
        graphics2d.drawStroke(self.usage, self.usageStroke)
    end
    local x = left + (right - left) * home:dayShare()
    graphics2d.drawLine(x, top, x, bottom, 3, '#FFCBD9D5')
    graphics2d.drawEllipse(x, top, 7, 7, Style.color.ink)
end

function Views:close()
    ui.removeImage('@home-dial')
    ui.removeImage('@home-power-chart')
end

return Views
