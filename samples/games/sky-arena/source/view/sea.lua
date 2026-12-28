-- Everything below the planes and the clouds between them: the moving water, the land, the boats, the shadows of the clouds and the storm around the sky.
local graphics2d = require('haylen.graphics2d')

local Art = require('view.art')
local Chart = require('view.chart')
local Water = require('view.water')

local Sea = {layers = {floats = 1, land = 2, shade = 3, clouds = 5, storm = 5}, clouds = 5, cloudSpace = 1500}
Sea.__index = Sea

function Sea.new(mode)
    local self = setmetatable({chart = Chart.new(mode), water = Water.new(), time = 0, pictures = {}, sky = {}}, Sea)
    for _, piece in ipairs(self.chart.pieces) do
        self.pictures[piece.name] = self.pictures[piece.name] or not Sea.isIslet(piece.name) and Art.picture(piece.name) or nil
    end
    for index = 1, Sea.clouds do
        self.sky[index] = Art.picture('cloud-' .. index)
    end
    return self
end

function Sea.isIslet(name)
    for _, islet in ipairs(Chart.islets) do
        if islet == name then
            return true
        end
    end
    return false
end

function Sea:update(dt)
    self.time = self.time + dt
    self.water:update(dt)
end

-- Draws what lies inside `view`, the rectangle of the map that the screen shows.
function Sea:draw(view)
    self.water:draw(view)
    for _, float in ipairs(self.chart.floats) do
        if Sea.shows(view, float.x, float.y, 480) then
            self:drawFloat(float)
        end
    end

    for _, piece in ipairs(self.chart.pieces) do
        if Sea.shows(view, piece.x, piece.y, piece.room + 60) then
            self:drawPiece(piece)
        end
    end
    self:drawClouds(view)
end

function Sea.shows(view, x, y, room)
    return x + room > view.x and x - room < view.x + view.width and y + room > view.y and y - room < view.y + view.height
end

function Sea:drawPiece(piece)
    local breath = piece.scale * (1 + math.sin(self.time * 0.9 + piece.turn) * 0.004)
    if Sea.isIslet(piece.name) then
        Art.draw(piece.name, piece.x, piece.y, breath, {layer = Sea.layers.land})
    else
        graphics2d.draw(self.pictures[piece.name], piece.x, piece.y, {scaleX = piece.scale, scaleY = piece.scale, layer = Sea.layers.land})
    end
end

-- A boat sails on a small circle and leaves a wake, and an animal swims below the surface, where the water tints it.
function Sea:drawFloat(float)
    local swims = float.name == 'whale' or float.name == 'ray'
    local reach, pace = 110, (swims and 0.24 or 0.16) * (float.turn > math.pi and 1 or -1)
    local angle = float.turn + self.time * pace
    local x, y = float.x + math.cos(angle) * reach, float.y + math.sin(angle) * reach
    local heading = angle + (pace > 0 and math.pi / 2 or -math.pi / 2)
    if swims then
        Art.draw(float.name, x, y, 0.62 + math.sin(self.time * 1.7) * 0.012, {rotation = heading, color = '#6E9FE4F2', layer = Sea.layers.floats})
        return
    end

    self:drawWake(float, angle, reach, pace)
    Art.draw(float.name, x + 9, y + 12, 0.72, {rotation = heading, color = '#40000A28', layer = Sea.layers.floats})
    Art.draw(float.name, x, y, 0.72, {rotation = heading, layer = Sea.layers.floats})
end

function Sea:drawWake(float, angle, reach, pace)
    local length = Art.region(float.name).width * 0.36
    for side = -1, 1, 2 do
        local points, widths, colors = {}, {}, {}
        for index = 0, 6 do
            local behind = angle - (index * 0.24 - length / reach * 0.5) * (pace > 0 and 1 or -1)
            local out = reach + side * (10 + index * 7)
            points[#points + 1], points[#points + 2] = float.x + math.cos(behind) * out, float.y + math.sin(behind) * out
            widths[#widths + 1], colors[#colors + 1] = 9 - index, string.format('#%02XFFFFFF', 150 - index * 25)
        end
        graphics2d.drawStroke(points, {widths = widths, colors = colors, join = 'round', cap = 'round', layer = Sea.layers.floats})
    end
end

-- The clouds hang between the sea and the planes in a grid of loose places, a little nearer to the eye than the sea, and drift with the wind. Their shadows lie on the sea.
function Sea:drawClouds(view)
    local space, drift = Sea.cloudSpace, self.time * 14
    local middleX, middleY = view.x + view.width / 2, view.y + view.height / 2
    for row = (view.y - 900) // space, (view.y + view.height + 900) // space do
        for column = (view.x - drift - 900) // space, (view.x - drift + view.width + 900) // space do
            local seed = (column * 73856093 ~ row * 19349663) & 0xFFFF
            if seed % 5 > 1 then
                local x = (column + 0.2 + seed % 61 / 100) * space + drift
                local y = (row + 0.2 + seed % 53 / 88) * space
                self:drawCloud(self.sky[seed % Sea.clouds + 1], x, y, x + (x - middleX) * 0.14, y + (y - middleY) * 0.14, 1.15 + seed % 7 * 0.1)
            end
        end
    end
end

function Sea:drawCloud(picture, x, y, nearX, nearY, scale)
    graphics2d.draw(picture, x + 190, y + 240, {scaleX = scale * 0.9, scaleY = scale * 0.9, color = '#2B001A3C', layer = Sea.layers.shade})
    graphics2d.draw(picture, nearX, nearY, {scaleX = scale, scaleY = scale, color = '#E6FFFFFF', layer = Sea.layers.clouds})
end

-- The storm stands around the sky as a wall of dark clouds that turns slowly. It lies under the planes, so a pilot who strays into it still sees its own.
function Sea:drawStorm(view, radius)
    local middleX, middleY = view.x + view.width / 2, view.y + view.height / 2
    if math.sqrt(middleX * middleX + middleY * middleY) + math.max(view.width, view.height) * 0.6 < radius then
        return
    end

    graphics2d.drawRing(0, 0, radius + 1500, 2800, '#8C16203F', {layer = Sea.layers.storm})
    for ring = 0, 3 do
        local out = radius + 170 + ring * 330
        local count = math.floor(out * math.pi * 2 / 420)
        local turn = self.time * (0.016 + ring * 0.004) * (ring % 2 == 0 and 1 or -1)
        for index = 1, count do
            local angle = index * math.pi * 2 / count + turn
            local x, y = math.cos(angle) * out, math.sin(angle) * out + math.sin(index * 2.4) * 40
            if Sea.shows(view, x, y, 520) then
                local shade = index % 3 == 0 and '#F25A6A94' or '#F2495780'
                graphics2d.draw(self.sky[(index * 3 + ring) % Sea.clouds + 1], x, y, {scaleX = 1.35, scaleY = 1.35, color = shade, layer = Sea.layers.storm})
            end
        end
    end
end

return Sea
