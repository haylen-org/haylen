-- The game on the screen of the arcade cabinet: stars fall over a hill at night, and a basket catches them. It draws with the 2D renderer alone, in a picture of 320 by 240 units with its origin at the top left, and plays itself until someone moves the basket.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')

local StarGame = haylen.class('StarGame')

StarGame.width = 320
StarGame.height = 240
StarGame.night = '#FF141B3C'

-- The basket: its half width, how high it stands and its speed in units per second.
StarGame.basketHalf = 26
StarGame.basketTop = 196
StarGame.basketSpeed = 210

-- The seconds between two stars, the speed of the first ones and how much each caught star adds to it, up to the fastest.
StarGame.pause = 0.9
StarGame.slowest = 70
StarGame.faster = 3
StarGame.fastest = 150

-- How long the basket rests after the last move of a person before the game plays itself again, in seconds.
StarGame.idle = 6

-- The small stars of the sky, each its place and its radius.
StarGame.sky = {{22, 34, 1.2}, {58, 82, 0.9}, {91, 27, 1.4}, {128, 66, 1}, {163, 38, 1.1}, {197, 88, 0.9}, {226, 24, 1.3}, {252, 70, 1}, {281, 40, 1.2}, {303, 96, 0.9}, {41, 128, 1}, {148, 112, 0.8}, {238, 126, 1}}

function StarGame:init()
    self.demo = true
    self:restart()
end

function StarGame:restart()
    self.random = m.random(7)
    self.x = StarGame.width / 2
    self.speed = 0
    self.stars = {}
    self.sparks = {}
    self.next = 0.2
    self.caught = 0
    self.missed = 0
    self.rested = 0
    self.time = 0
end

-- How hard the basket moves now, from -1 to the left to 1 to the right, which the lever of the cabinet follows.
function StarGame:steering()
    return m.clamp(self.speed / StarGame.basketSpeed, -1, 1)
end

-- Moves the game by the seconds, with the basket steered from -1 to 1 or sent to the place `pointed` across the picture, from 0 to 1.
function StarGame:update(dt, steer, pointed)
    self.time = self.time + dt
    local played = math.abs(steer) > 0.1 or pointed ~= nil
    self.rested = played and 0 or self.rested + dt
    if played then
        self.demo = false
    elseif self.rested > StarGame.idle then
        self.demo = true
    end

    local target = pointed and pointed * StarGame.width or self.demo and self:nextLanding()
    if target then
        steer = m.clamp((target - self.x) / 14, -1, 1)
    end
    self.speed = steer * StarGame.basketSpeed
    self.x = m.clamp(self.x + self.speed * dt, StarGame.basketHalf + 6, StarGame.width - StarGame.basketHalf - 6)

    self.next = self.next - dt
    if self.next <= 0 then
        self.next = StarGame.pause
        self.stars[#self.stars + 1] = {x = self.random:range(28, StarGame.width - 28), y = -10, turn = self.random:range(0, 2)}
    end
    self:dropStars(dt)
    self:fadeSparks(dt)
end

-- Where the lowest star lands, which the basket of the game that plays itself follows.
function StarGame:nextLanding()
    local lowest
    for _, star in ipairs(self.stars) do
        if star.y < StarGame.basketTop and (not lowest or star.y > lowest.y) then
            lowest = star
        end
    end
    return lowest and lowest.x or StarGame.width / 2
end

function StarGame:dropStars(dt)
    local fall = math.min(StarGame.slowest + self.caught * StarGame.faster, StarGame.fastest) * dt
    for index = #self.stars, 1, -1 do
        local star = self.stars[index]
        local before = star.y
        star.y = star.y + fall
        star.turn = star.turn + dt * 2
        if before < StarGame.basketTop and star.y >= StarGame.basketTop and math.abs(star.x - self.x) < StarGame.basketHalf then
            self.caught = self.caught + 1
            self.sparks[#self.sparks + 1] = {x = star.x, left = 0.5}
            table.remove(self.stars, index)
        elseif star.y > StarGame.height + 10 then
            self.missed = self.missed + 1
            table.remove(self.stars, index)
        end
    end
end

function StarGame:fadeSparks(dt)
    for index = #self.sparks, 1, -1 do
        local spark = self.sparks[index]
        spark.left = spark.left - dt
        if spark.left <= 0 then
            table.remove(self.sparks, index)
        end
    end
end

-- A star of five points around a place, turned by the angle.
function StarGame.drawStar(x, y, radius, turn, color, layer)
    local points = {}
    for index = 0, 9 do
        local reach = index % 2 == 0 and radius or radius * 0.48
        local angle = turn - math.pi / 2 + index * math.pi / 5
        points[index + 1] = {x + math.cos(angle) * reach, y + math.sin(angle) * reach}
    end
    graphics2d.drawPolygon(points, color, {layer = layer})
end

-- Draws the picture into the canvas that is open.
function StarGame:draw()
    for _, star in ipairs(StarGame.sky) do
        graphics2d.drawCircle(star[1], star[2], star[3], '#FF9FB2E8', {layer = 0})
    end
    graphics2d.drawCircle(268, 58, 20, '#FFFFF1C4', {layer = 0})
    graphics2d.drawCircle(276, 52, 17, StarGame.night, {layer = 1})
    graphics2d.drawEllipse(70, 262, 170, 62, '#FF243A66', {layer = 1})
    graphics2d.drawEllipse(260, 268, 180, 58, '#FF2F5A6E', {layer = 2})

    for _, star in ipairs(self.stars) do
        StarGame.drawStar(star.x, star.y, 11, star.turn, '#FFFFC93C', 4)
    end
    for _, spark in ipairs(self.sparks) do
        local share = 1 - spark.left / 0.5
        graphics2d.drawRing(spark.x, StarGame.basketTop, 8 + share * 22, 3, {r = 1, g = 0.86, b = 0.45, a = 1 - share}, {layer = 6})
    end
    self:drawBasket()

    graphics2d.drawText(nil, string.format('Stars %d', self.caught), 14, 10, {size = 20, color = '#FFFFFFFF', layer = 8})
    if self.demo and self.time % 1.2 < 0.8 then
        graphics2d.drawText(nil, 'Move to play', StarGame.width / 2, 112, {size = 22, color = '#FFFFC93C', anchor = {0.5, 0.5}, layer = 8})
    end
end

function StarGame:drawBasket()
    local half, top = StarGame.basketHalf, StarGame.basketTop
    graphics2d.drawPolygon({{self.x - half, top}, {self.x + half, top}, {self.x + half * 0.72, top + 26}, {self.x - half * 0.72, top + 26}}, '#FFB07A45', {layer = 5})
    graphics2d.drawShape({self.x - half - 4, top - 5, half * 2 + 8, 9}, {kind = 'rectangle', radius = 4.5, color = '#FFD9A066', layer = 6})
end

-- Draws the sign of the cabinet around the origin, in the size of its target.
function StarGame.drawSign(width, height)
    graphics2d.drawShape({-width / 2 + 8, -height / 2 + 8, width - 16, height - 16}, {kind = 'rectangle', radius = 26, color = '#FF3D2C82', borderWidth = 6, borderColor = '#FFFFC93C', layer = 1})
    StarGame.drawStar(-width / 2 + 78, 2, 40, 0, '#FFFFC93C', 2)
    StarGame.drawStar(width / 2 - 78, 2, 40, 0, '#FFFFC93C', 2)
    graphics2d.drawText(nil, 'Star Catch', 0, 0, {size = 64, color = '#FFFFFFFF', anchor = {0.5, 0.5}, wrap = false, layer = 3})
end

return StarGame
