-- The map of the city: the picture that `tools/write-city.py` writes, which the round map of the display and the full map both show with the marks of the moment on top.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')

local config = require('config')

local Chart = haylen.class('Chart')

-- The meters of the city that the picture shows, from its middle to both sides.
Chart.meters = 680

Chart.sea = '#FF4AA8CC'
Chart.edge = '#FF1E1B33'

function Chart:init(city)
    self.city = city
    self.picture = assets.vectorImage('images/city-map.svg')
end

-- Draws the part of the map around a point of the city into a rectangle, whose corners take `radius`. The number `scale` is the size of a meter.
function Chart:draw(rect, radius, center, scale)
    local x, y, width, height = table.unpack(rect)
    local middleX, middleY = x + width / 2, y + height / 2
    local side = Chart.meters * scale
    graphics2d.pushClip(rect, radius)
    graphics2d.drawRect(rect, Chart.sea)
    graphics2d.drawVector(self.picture, middleX, middleY, {width = side, height = side, pivotX = center.x / Chart.meters + 0.5, pivotY = center.z / Chart.meters + 0.5})
    self:drawMarks(rect, radius, center, scale)
    graphics2d.popClip()
    graphics2d.drawShape(rect, {radius = radius, color = '#00000000', borderWidth = 6, borderColor = Chart.edge})
end

function Chart:drawMarks(rect, radius, center, scale)
    local city = self.city
    local x, y, width, height = table.unpack(rect)
    local middleX, middleY = x + width / 2, y + height / 2
    local size = 34

    for _, district in ipairs(config.districts) do
        local relay = city.missions:mark(district.name, 'relay')
        local color = city.missions:isCalm(district.name) and '#FF5BE7D8' or '#FF8E97B8'
        Chart.drawIcon('relay', middleX + (relay.x - center.x) * scale, middleY + (relay.z - center.z) * scale, size, color)
    end
    for _, car in ipairs(city.cars) do
        if car ~= city.player.car then
            Chart.drawIcon('wheel', middleX + (car.position.x - center.x) * scale, middleY + (car.position.z - center.z) * scale, size * 0.8)
        end
    end
    for _, robot in ipairs(city.robots.robots) do
        if robot.alive then
            graphics2d.drawCircle(middleX + (robot.position.x - center.x) * scale, middleY + (robot.position.z - center.z) * scale, 9, Chart.edge)
            graphics2d.drawCircle(middleX + (robot.position.x - center.x) * scale, middleY + (robot.position.z - center.z) * scale, 6, robot:isAttacking() and '#FFFF4A3D' or '#FFFFA64A')
        end
    end

    local goal, icon = city.missions:goal()
    if goal then
        local dx, dy = (goal.x - center.x) * scale, (goal.z - center.z) * scale
        local over = math.max(math.abs(dx) / (width / 2 - 26), math.abs(dy) / (height / 2 - 26), radius >= width / 2 and math.sqrt(dx * dx + dy * dy) / (width / 2 - 26) or 0, 1)
        Chart.drawIcon(icon, middleX + dx / over, middleY + dy / over, size * 1.25, '#FFFFD76A')
    end
    self:drawPlayer(middleX + (city.player.position.x - center.x) * scale, middleY + (city.player.position.z - center.z) * scale)
end

-- The arrow of the mechanic, which points where the mechanic or the car looks.
function Chart:drawPlayer(x, y)
    local player = self.city.player
    local ahead = player.car and player.car:forward() or player:facing()
    graphics2d.drawVector(assets.vectorImage('ui/icons/person-arrow.svg'), x, y, {width = 34, height = 34, rotation = math.atan(ahead.x, -ahead.z)})
end

function Chart.drawIcon(name, x, y, size, color)
    graphics2d.drawVector(assets.vectorImage('ui/icons/' .. name .. '.svg'), x, y, {width = size, height = size, color = color})
end

return Chart
