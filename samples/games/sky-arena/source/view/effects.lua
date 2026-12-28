-- The smoke, sparks, splashes and explosions of a match, which are painted sprites that live for a moment.
local graphics2d = require('haylen.graphics2d')

local Art = require('view.art')

local Effects = {layer = 7, blastFrames = 8}
Effects.__index = Effects

function Effects.new()
    return setmetatable({pieces = {}, options = {}}, Effects)
end

function Effects:add(piece)
    piece.age, piece.vx, piece.vy, piece.spin = 0, piece.vx or 0, piece.vy or 0, piece.spin or 0
    piece.turn, piece.growth, piece.alpha = piece.turn or 0, piece.growth or 0, piece.alpha or 1
    self.pieces[#self.pieces + 1] = piece
end

-- A plane that falls apart: the fire, the torn wings and two rings of smoke.
function Effects:blast(x, y, vx, vy)
    self:add({kind = 'blast', x = x, y = y, vx = vx * 0.4, vy = vy * 0.4, scale = 1.05, life = 0.62, turn = math.random() * 6})
    self:add({kind = 'ring', x = x, y = y, scale = 30, growth = 620, life = 0.34})
    for index = 1, 6 do
        local angle, speed = index + math.random(), 190 + math.random() * 240
        self:add({name = 'scrap', x = x, y = y, vx = math.cos(angle) * speed + vx, vy = math.sin(angle) * speed + vy, scale = 0.42 + math.random() * 0.2, turn = angle, spin = 9 - math.random() * 18, life = 0.85, layer = 5})
    end
end

function Effects:spark(x, y)
    self:add({name = 'spark', x = x, y = y, scale = 0.34, growth = 1.6, life = 0.16, turn = math.random() * 1.5})
end

function Effects:flash(x, y, turn)
    self:add({name = 'flash', x = x, y = y, scale = 0.42, life = 0.05, turn = turn})
end

function Effects:puff(x, y, scale, alpha)
    self:add({name = 'puff', x = x, y = y, scale = scale, growth = scale * 1.2, alpha = alpha, life = 0.42, turn = math.random() * 6, layer = 4})
end

function Effects:smoke(x, y, scale)
    self:add({name = 'smoke', x = x + math.random(-8, 8), y = y + math.random(-8, 8), scale = scale, growth = 0.35, alpha = 0.85, life = 0.7, turn = math.random() * 6, spin = 1, layer = 5})
end

function Effects:splash(x, y)
    self:add({name = 'splash', x = x, y = y, scale = 0.35, growth = 1.1, life = 0.6, layer = 3})
    self:add({kind = 'ring', x = x, y = y, scale = 40, growth = 260, life = 0.8, layer = 3})
end

-- What a pilot gathers bursts into small stars that follow it.
function Effects:gather(x, y, star)
    for index = 1, star and 5 or 8 do
        local angle = index * 1.3
        self:add({name = star and 'star' or 'spark', x = x, y = y, vx = math.cos(angle) * 210, vy = math.sin(angle) * 210, scale = star and 0.16 or 0.24, growth = -0.2, life = 0.36, spin = 8})
    end
    self:add({kind = 'ring', x = x, y = y, scale = 20, growth = 300, life = 0.25})
end

function Effects:update(dt)
    for index = #self.pieces, 1, -1 do
        local piece = self.pieces[index]
        piece.age = piece.age + dt
        piece.x, piece.y = piece.x + piece.vx * dt, piece.y + piece.vy * dt
        piece.scale, piece.turn = math.max(0, piece.scale + piece.growth * dt), piece.turn + piece.spin * dt
        if piece.age >= piece.life then
            self.pieces[index] = self.pieces[#self.pieces]
            self.pieces[#self.pieces] = nil
        end
    end
end

function Effects:draw()
    local options = self.options
    for _, piece in ipairs(self.pieces) do
        local left = 1 - piece.age / piece.life
        local color = Art.tint('FFFFFF', 255 * piece.alpha * math.min(1, left * 2.2))
        options.rotation, options.layer, options.color = piece.turn, piece.layer or Effects.layer, color
        if piece.kind == 'ring' then
            graphics2d.drawRing(piece.x, piece.y, piece.scale, 16 * left + 1, color, {layer = options.layer})
        elseif piece.kind == 'blast' then
            local frame = math.min(Effects.blastFrames, 1 + math.floor((1 - left) * Effects.blastFrames))
            options.color = nil
            Art.draw('blast-' .. frame, piece.x, piece.y, piece.scale, options)
        else
            Art.draw(piece.name, piece.x, piece.y, piece.scale, options)
        end
    end
end

return Effects
