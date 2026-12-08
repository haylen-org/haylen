local graphics2d = require('haylen.graphics2d')

local Drive = require('drive')
local Style = require('style')

local Map = {}
Map.__index = Map

Map.zoomStep = 1.3

local blocks = {'#FF091C37', '#FF0B2343', '#FF0B1E39', '#FF0C2545', '#FF093229', '#FF082545'}
local markerStroke = {width = 9, join = 'round', cap = 'round'}
local mapSpan = 2400

function Map.new()
    local self = setmetatable({}, Map)
    self.zoom = 1
    self.northUp = false
    self.clip = {0, 0, 0, 0}
    self.route = {}
    self.marker = {{0, 0}, {0, 0}, {0, 0}, {0, 0}}
    self.block = {{0, 0}, {0, 0}, {0, 0}, {0, 0}}
    self.path = graphics2d.newPath()
    for index = 1, 6 do
        self.route[index] = {0, 0}
    end
    return self
end

function Map:changeZoom(delta)
    self.zoom = math.max(0.65, math.min(2.2, self.zoom * delta))
end

function Map:project(x, y)
    local px, py = x - self.worldX, y - self.worldY
    local rx = px * self.cosine - py * self.sine
    local ry = px * self.sine + py * self.cosine
    return self.centerX + (rx + ry * 0.055) * self.scale, self.centerY + (ry - rx * 0.37) * self.scale
end

function Map:street(x, y, endX, endY, width, color)
    local x1, y1 = self:project(x, y)
    local x2, y2 = self:project(endX, endY)
    graphics2d.drawLine(x1, y1, x2, y2, width, color)
end

function Map:drawBlock(x, y, width, height, color)
    local polygon = self.block
    polygon[1][1], polygon[1][2] = self:project(x, y)
    polygon[2][1], polygon[2][2] = self:project(x + width, y)
    polygon[3][1], polygon[3][2] = self:project(x + width, y + height)
    polygon[4][1], polygon[4][2] = self:project(x, y + height)
    graphics2d.drawPolygon(polygon, color)
end

function Map:drawCity(drive)
    local map = self.clip
    graphics2d.drawRect(map, '#FF07162D')
    local grid = Drive.block
    local reach = math.ceil(math.max(map[3], map[4]) / (grid * self.scale) * 0.8) + 1
    local cx, cy = math.floor(drive.x / grid), math.floor(drive.y / grid)
    local size = grid * self.scale
    for column = cx - reach, cx + reach do
        for row = cy - reach, cy + reach do
            local x, y = (column + 0.5) * grid, (row + 0.5) * grid
            local px, py = self:project(x, y)
            if px + size >= map[1] and px - size <= map[1] + map[3] and py + size >= map[2] and py - size <= map[2] + map[4] then
                local kind = (column * 7 + row * 3) % #blocks + 1
                self:drawBlock(x - grid * 0.41, y - grid * 0.41, grid * 0.82, grid * 0.82, blocks[kind])
                if kind ~= 5 then
                    for building = 1, 3 do
                        local offset = (building - 2) * grid * 0.2
                        local height = grid * (0.16 + ((column + row + building) % 3) * 0.045)
                        self:drawBlock(x + offset - grid * 0.07, y - grid * 0.22, grid * 0.14, height, '#FF102C4D')
                        self:drawBlock(x + offset - grid * 0.05, y + grid * 0.12, grid * 0.12, height * 0.64, '#FF0D2747')
                    end
                end
            end
        end
    end

    for offset = -reach, reach do
        local col, row = (cx + offset) * grid, (cy + offset) * grid
        self:street(col, (cy - reach) * grid, col, (cy + reach) * grid, offset % 3 == 0 and 7 or 4, '#FF102A4D')
        self:street((cx - reach) * grid, row, (cx + reach) * grid, row, offset % 3 == 0 and 7 or 4, '#FF102A4D')
    end
    local world = grid * reach * 2
    local avenue = math.floor((drive.x - drive.y * 0.45) / (grid * 3)) * grid * 3 - grid * 0.3
    self:street(avenue + (drive.y - world) * 0.45, drive.y - world, avenue + (drive.y + world) * 0.45, drive.y + world, 11, '#FF173D6B')
    local bypass = math.floor((drive.y + drive.x * 0.3) / (grid * 4)) * grid * 4 + grid * 0.5
    self:street(drive.x - world, bypass - (drive.x - world) * 0.3, drive.x + world, bypass - (drive.x + world) * 0.3, 12, '#FF134374')
end

function Map:drawRoute(drive)
    local route = self.route
    local x, y = drive.x, drive.y
    local hx, hy = drive.headingX, drive.headingY
    local behind = math.max(Drive.block, drive.segmentDistance)
    route[1][1], route[1][2] = self:project(x - hx * behind, y - hy * behind)
    local count = math.min(5, #drive.route.blocks - drive.segment + 1) + 1
    for index = 2, count do
        local segment = drive.segment + index - 2
        local length = index == 2 and drive:distanceToTurn() or drive:segmentLength(segment)
        x, y = x + hx * length, y + hy * length
        route[index][1], route[index][2] = self:project(x, y)
        local turn = drive.route.turns[segment]
        hx, hy = -hy * turn, hx * turn
    end

    local path = self.path
    path:clear()
    path:moveTo(route[1][1], route[1][2])
    for index = 2, count - 1 do
        local before, point, after = route[index - 1], route[index], route[index + 1]
        local dx, dy = point[1] - before[1], point[2] - before[2]
        local ex, ey = after[1] - point[1], after[2] - point[2]
        local inbound, outbound = math.sqrt(dx * dx + dy * dy), math.sqrt(ex * ex + ey * ey)
        local inset = math.min(26, inbound * 0.48, outbound * 0.48)
        path:lineTo(point[1] - dx / inbound * inset, point[2] - dy / inbound * inset)
        path:quadraticTo(point[1], point[2], point[1] + ex / outbound * inset, point[2] + ey / outbound * inset)
    end
    path:lineTo(route[count][1], route[count][2])
    markerStroke.width, markerStroke.color = 29, '#261299FF'
    path:stroke(0, 0, markerStroke)
    markerStroke.width, markerStroke.color = 19, '#6D037DFF'
    path:stroke(0, 0, markerStroke)
    markerStroke.width, markerStroke.color = 12, '#FF00CBFF'
    path:stroke(0, 0, markerStroke)
    markerStroke.width, markerStroke.color = 5, '#FF18DEFF'
    path:stroke(0, 0, markerStroke)
end

local arrow = {{0, -17}, {17, 12}, {0, 6}, {-17, 12}}

function Map:draw(x, y, width, height, drive)
    self.clip[1], self.clip[2], self.clip[3], self.clip[4] = x, y, width, height
    self.scale = math.min(width, 580) * self.zoom / mapSpan
    self.centerX, self.centerY = x + width * 0.43, y + height - 73
    self.worldX, self.worldY = drive.x, drive.y
    local heading = math.atan(drive.headingY, drive.headingX) + math.pi * 0.5
    local rotation = self.northUp and 0 or -heading
    self.cosine, self.sine = math.cos(rotation), math.sin(rotation)

    graphics2d.pushClip(self.clip)
    self:drawCity(drive)
    self:drawRoute(drive)
    local cx, cy = self.centerX, self.centerY
    Style.drawShape(cx - 39, cy - 30, 78, 60, 0, '#FFFFFFFF', Style.marker)
    local aheadX, aheadY = self:project(drive.x + drive.headingX, drive.y + drive.headingY)
    local angle = math.atan(aheadY - cy, aheadX - cx) + math.pi * 0.5
    local cosine, sine = math.cos(angle), math.sin(angle)
    for index, point in ipairs(arrow) do
        local vertex = self.marker[index]
        vertex[1], vertex[2] = cx + point[1] * cosine - point[2] * sine, cy + point[1] * sine + point[2] * cosine
    end
    graphics2d.drawPolygon(self.marker, Style.color.text)
    graphics2d.popClip()
end

return Map
