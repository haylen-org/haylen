local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local ui = require('haylen.ui')

local Home = require('home')
local Style = require('style')

local Views = {}
Views.__index = Views

local dialSize = 768
local chartWidth, chartHeight = 1480, 400
local weekWidth, weekHeight = 960, 470
local sunWidth, sunHeight = 720, 230
local clear = {clear = '#00000000'}
local center, radius = dialSize * 0.5, dialSize * 0.355
local firstAngle, sweep = math.rad(140), math.rad(260)
local dayPaint = {
    {'#FFFFB75A', '#FFEB7842', '#3DFDA25A'},
    {'#FFFF5989', '#FFED2864', '#3DFF5388'},
    {'#FFBC71FF', '#FF6F32E7', '#3DB272FF'},
    {'#FF56DEFF', '#FF0795E9', '#3D43D1FF'},
    {'#FFBAFF71', '#FF57D456', '#3DA1FF6B'},
}

function Views.dialAngle(value)
    return firstAngle + sweep * math.max(0, math.min(1, (value - 10) / 20))
end

function Views.newTarget(name, width, height)
    local image = graphics.newRenderTarget(width, height, {filter = 'linear'})
    local camera = graphics2d.newCamera()
    camera.x, camera.y = width * 0.5, height * 0.5
    ui.setImage(name, image)
    return {id = name, camera = camera, image = image}
end

function Views.disc(x, y, radius)
    return {x - radius, y - radius, 2 * radius, 2 * radius}
end

function Views.dialLayer(colors, center, radius)
    return {kind = 'ellipse', softness = 4, texture = Style.texture({kind = 'radial', center = center, radius = radius, colors = colors}, 256, 256)}
end

function Views.new()
    local self = setmetatable({}, Views)
    self.dial = Views.newTarget('@home-dial', dialSize, dialSize)
    self.chart = Views.newTarget('@home-power-chart', chartWidth, chartHeight)
    self.week = Views.newTarget('@home-week', weekWidth, weekHeight)
    self.sun = Views.newTarget('@home-solar-path', sunWidth, sunHeight)

    self.dialCase = Views.dialLayer({'#FF465170', '#FF1F2739', '#FF101420'}, {0.38, 0.37}, 0.66)
    self.dialFace = Views.dialLayer({'#FF46506B', '#FF2C3448', '#FF1A202D'}, {0.42, 0.27}, 0.62)
    self.dialFace.borderWidth, self.dialFace.borderColor = 3, '#FF3B465E'
    self.dialSweep = {kind = 'ellipse', softness = 4,
        texture = Style.texture({kind = 'conic', angle = firstAngle, stops = {
            {0, '#FF43ECCA'}, {0.30, '#FF15ACFF'}, {0.36, '#FF178EFF'}, {0.42, '#FFFF569F'}, {0.57, '#FFFF477C'}, {1, '#FFFF87A6'},
        }}, 512, 512),
    }
    self.ticks = {}
    for degree = 10, 30 do
        local angle = Views.dialAngle(degree)
        local length = degree % 5 == 0 and 22 or 13
        local distance = radius + 40 + length * 0.5
        local x, y = center + math.cos(angle) * distance, center + math.sin(angle) * distance
        self.ticks[#self.ticks + 1] = {
            rect = {x - length * 0.5, y - 1.5, length, 3},
            style = {rotation = angle, radius = 1.5, softness = 3, color = degree % 5 == 0 and '#FF8996AE' or '#FF56627B'},
        }
    end
    self.bars = {}
    for index, paint in ipairs(dayPaint) do
        self.bars[index] = {
            style = {radius = 17, softness = 3, texture = Style.texture({angle = math.pi * 0.5, colors = {paint[1], paint[2]}}, 4, 128)},
            glow = {radius = 22, softness = 42, color = paint[3]},
        }
    end
    self.sunCore = Views.dialLayer({'#FFFFEA86', '#FFFFBD3E', '#FFF9713E'}, {0.4, 0.28}, 0.68)
    self.solar, self.indices, self.usage, self.solarPath = {}, {}, {}, {}
    for index = 1, 97 do
        self.solar[index * 2 - 1] = {x = 0, y = 0, color = '#A4FFB259'}
        self.solar[index * 2] = {x = 0, y = 0, color = '#00FFB259'}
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
    self.sunStroke = {width = 4, color = '#FF57647D', join = 'round', cap = 'round'}
    self.daylightStroke = {width = 5, color = '#FFD5DFF1', join = 'round', cap = 'round'}
    return self
end

function Views:drawDial(climate)
    local target = self.dial
    graphics2d.beginTarget(target.image, target.camera, clear)
    graphics2d.drawShape(Views.disc(center, center + 15, radius + 28), {kind = 'ellipse', color = '#C70B0D15', softness = 58})
    graphics2d.drawShape(Views.disc(center, center, radius + 25), self.dialCase)
    graphics2d.drawRing(center, center, radius + 5, 24, '#FF111620')
    graphics2d.drawArc(center, center, radius - 2, 15, firstAngle, firstAngle + sweep, '#FF323B51')
    local targetAngle = Views.dialAngle(climate.target)
    if climate.mode ~= 'off' then
        local lower, middle, higher = Views.dialAngle(19.7), Views.dialAngle(21.5), Views.dialAngle(26)
        local rim = Views.disc(center, center, radius + 7)
        self.dialSweep.startAngle, self.dialSweep.sweep = firstAngle, lower - firstAngle
        graphics2d.drawShape(rim, self.dialSweep)
        self.dialSweep.startAngle, self.dialSweep.sweep = middle, higher - middle
        graphics2d.drawShape(rim, self.dialSweep)
    end
    graphics2d.drawShape(Views.disc(center, center, radius - 12), self.dialFace)
    for _, tick in ipairs(self.ticks) do
        graphics2d.drawShape(tick.rect, tick.style)
    end
    local current = Views.dialAngle(climate.current)
    local dotRadius = radius - 2
    local x, y = center + math.cos(current) * dotRadius, center + math.sin(current) * dotRadius
    graphics2d.drawShape(Views.disc(x, y, 17), {kind = 'ellipse', color = '#FF1A2131', borderWidth = 3, borderColor = '#FF4E5B75', softness = 3})
    graphics2d.drawEllipse(x, y, 5, 5, Style.color.sky)
    x, y = center + math.cos(targetAngle) * dotRadius, center + math.sin(targetAngle) * dotRadius
    graphics2d.drawEllipse(x, y, 10, 10, Style.color.ink)
end

function Views:drawWeek(home, selected)
    local target = self.week
    graphics2d.beginTarget(target.image, target.camera, clear)
    local left, right, top, bottom = 4, weekWidth - 4, 18, weekHeight - 14
    local peak = 0
    for _, energy in ipairs(home.dailyEnergy) do
        peak = math.max(peak, energy)
    end
    local scale = math.max(10, math.ceil(peak / 10) * 10)
    for level = 0, 6 do
        local y = top + (bottom - top) * level / 6
        graphics2d.drawLine(left, y, right, y, level == 6 and 3 or 1.8, '#FF3C4557')
    end
    for index = 0, Home.daysShown do
        local x = left + (right - left) * index / Home.daysShown
        graphics2d.drawLine(x, top, x, bottom, 1.8, '#FF333D50')
    end
    for index, energy in ipairs(home.dailyEnergy) do
        local x = left + (right - left) * (index - 0.5) / Home.daysShown
        local height = math.max(1, (bottom - top) * energy / scale)
        local bar = self.bars[index]
        if index == selected then
            graphics2d.drawShape({x - 47, bottom - height, 94, height}, bar.glow)
        end
        graphics2d.drawShape({x - 25, bottom - height, 50, height}, bar.style)
    end
end

function Views.sunPoint(share)
    return 28 + (sunWidth - 56) * share, sunHeight - 29 - (sunHeight - 59) * math.sin(share * math.pi)
end

function Views:drawSun(minute)
    local target = self.sun
    graphics2d.beginTarget(target.image, target.camera, clear)
    local through = math.max(0, math.min(1, (minute % Home.minutesPerDay - Home.sunrise) / (Home.sunset - Home.sunrise)))
    local live = math.floor(through * 48)
    for step = 0, 48 do
        local x, y = Views.sunPoint(step / 48)
        self.solarPath[step * 2 + 1], self.solarPath[step * 2 + 2] = x, y
    end
    graphics2d.drawStroke(self.solarPath, self.sunStroke)
    if live >= 1 then
        self.daylightStroke.count = live + 1
        graphics2d.drawStroke(self.solarPath, self.daylightStroke)
    end
    local x, y = Views.sunPoint(through)
    graphics2d.drawShape(Views.disc(x, y, 32), {kind = 'ellipse', color = '#53FFB146', softness = 42})
    graphics2d.drawShape(Views.disc(x, y, 21), self.sunCore)
end

function Views:drawEnergy(home)
    local target = self.chart
    graphics2d.beginTarget(target.image, target.camera, clear)
    local left, right, top, bottom = 14, chartWidth - 14, 20, chartHeight - 20
    local peak = 6.5
    for index = 0, 4 do
        local x = left + (right - left) * index / 4
        local y = top + (bottom - top) * index / 4
        graphics2d.drawLine(left, y, right, y, 2, '#FF3C4559')
        graphics2d.drawLine(x, top, x, bottom, 2, '#FF3C4559')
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
    graphics2d.drawLine(x, top, x, bottom, 3, '#FFCBD9E5')
    graphics2d.drawEllipse(x, top, 7, 7, Style.color.ink)
end

function Views:close()
    for _, target in ipairs({self.dial, self.chart, self.week, self.sun}) do
        ui.removeImage(target.id)
    end
end

return Views
