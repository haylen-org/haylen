-- The splashes, sparks and puffs of a match, drawn as circles and rings that live for a moment.
local graphics2d = require('haylen.graphics2d')

local Effects = {}
Effects.__index = Effects

function Effects.new()
    return setmetatable({pieces = {}}, Effects)
end

function Effects:add(piece)
    piece.age, piece.vx, piece.vy, piece.fall = 0, piece.vx or 0, piece.vy or 0, piece.fall or 0
    self.pieces[#self.pieces + 1] = piece
end

function Effects:splash(x, y)
    for index = 1, 3 do
        self:add({kind = 'ring', x = x, y = y, radius = 20, growth = 80 + index * 60, life = 0.5 + index * 0.18, color = 'FFFFFF', layer = 1})
    end
    for index = 1, 16 do
        local angle = index / 16 * math.pi * 2
        local speed = 120 + math.random() * 160
        self:add({x = x, y = y, vx = math.cos(angle) * speed, vy = math.sin(angle) * speed * 0.4 - 260 - math.random() * 160, fall = 1100, radius = 6 + math.random() * 8, life = 0.6 + math.random() * 0.25, color = index % 3 == 0 and '9BE8EE' or 'FFFFFF'})
    end
end

function Effects:bump(x, y)
    self:add({kind = 'ring', x = x, y = y, radius = 14, growth = 420, life = 0.22, color = 'FFFFFF'})
    for index = 1, 9 do
        local angle = index / 9 * math.pi * 2 + math.random() * 0.4
        self:add({x = x, y = y, vx = math.cos(angle) * 420, vy = math.sin(angle) * 420, radius = 9, life = 0.28, color = index % 2 == 0 and 'FFD23F' or 'FFFFFF'})
    end
end

function Effects:puff(x, y)
    self:add({x = x + math.random(-12, 12), y = y + math.random(-6, 4), vy = -30, radius = 13, life = 0.32, color = 'FFF3DC', layer = 2})
end

function Effects:sparkle(x, y)
    for index = 1, 10 do
        local angle = index / 10 * math.pi * 2
        self:add({x = x, y = y, vx = math.cos(angle) * 190, vy = math.sin(angle) * 190 - 60, fall = 260, radius = 7, life = 0.45, color = index % 2 == 0 and 'FFD23F' or 'FFFFFF'})
    end
end

function Effects:update(dt)
    for index = #self.pieces, 1, -1 do
        local piece = self.pieces[index]
        piece.age = piece.age + dt
        piece.vy = piece.vy + piece.fall * dt
        piece.x, piece.y = piece.x + piece.vx * dt, piece.y + piece.vy * dt
        if piece.age >= piece.life then
            self.pieces[index] = self.pieces[#self.pieces]
            self.pieces[#self.pieces] = nil
        end
    end
end

function Effects:draw()
    for _, piece in ipairs(self.pieces) do
        local left = 1 - piece.age / piece.life
        local color = string.format('#%02X%s', math.floor(255 * math.min(1, left * 1.6)), piece.color)
        local order = {layer = piece.layer or 4}
        if piece.kind == 'ring' then
            local radius = piece.radius + piece.growth * piece.age
            graphics2d.drawShape({piece.x - radius, piece.y - radius * 0.5, radius * 2, radius}, {kind = 'ellipse', color = '#00FFFFFF', borderWidth = 7 * left, borderColor = color, layer = order.layer})
        else
            graphics2d.drawCircle(piece.x, piece.y, piece.radius * (0.4 + left * 0.6), color, order)
        end
    end
end

return Effects
