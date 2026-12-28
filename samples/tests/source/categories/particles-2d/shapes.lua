-- Emitter shapes: where new particles appear, shown as the light frames of the night festival, whose lamps are born inside a sparkler, a glass ball, a hoop, a framed window and a horn. Circles and rings use the x of `shapeSize` as their radius, rectangles use half their width and height, and cones fill the sector of the direction and spread.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local particles2d = require('haylen.particles2d')
local ui = require('haylen.ui')

local Festival = require('categories.particles-2d.festival')
local ParticleTest = require('categories.particles-2d.particle-test')

local Shapes = haylen.class('Shapes', ParticleTest)

Shapes.code = [[
-- Circles and rings take a radius.
particles2d.newEmitter({texture = dot, shape = 'circle', shapeSize = {110, 0}})
-- Rectangles take half their width and height.
particles2d.newEmitter({texture = dot, shape = 'rectangle', shapeSize = {110, 70}})
-- Cones fill the sector of the direction and the spread.
particles2d.newEmitter({texture = dot, shape = 'cone', shapeSize = {140, 0}, spread = 1.2})]]

-- The middle of the row of shapes and the edge of the square that their posts stand on, with the captions under it.
Shapes.row, Shapes.ground = -90, 250
Shapes.glass = '#D0100F26'
Shapes.gold, Shapes.shine = '#FFD99A3C', '#FFFFE3A0'
Shapes.list = {
    {name = 'point', title = 'Point', size = {0, 0}, color = '#FFE28A'},
    {name = 'circle', title = 'Circle', size = {110, 0}, color = '#7FE3FF'},
    {name = 'ring', title = 'Ring', size = {110, 0}, color = '#FF9AD0'},
    {name = 'rectangle', title = 'Rectangle', size = {110, 70}, color = '#9CF08A'},
    {name = 'cone', title = 'Cone', size = {140, 0}, color = '#FFB36A'},
}

function Shapes:init(entry)
    Shapes.super.init(self, entry)
    self.speed = 10
    self.festival = Festival()
    self.emitters = {}
    for index, shape in ipairs(Shapes.list) do
        local emitter = particles2d.newEmitter(ParticleTest.look('soft-dot', {rate = 90, lifetime = {1.5, 2}, speed = {self.speed, self.speed * 1.5}, spread = shape.name == 'cone' and 1.2 or 6.2832, startSize = 24, endSize = 8, colors = {shape.color, shape.color, '#00' .. shape.color:sub(2)}, colorTimes = {0, 0.6, 1}, shape = shape.name, shapeSize = shape.size, blend = 'additive', layer = 2, seed = 30 + index}))
        self.emitters[index] = emitter
    end
    self.scale = 1
end

-- Spreads the five shapes over the width of the canvas, which changes with the play area, and grows them with the room each one gets, so they fill the view in landscape and in portrait.
function Shapes:fit()
    local area = self.camera:visibleBounds()
    if area.width == self.width then
        return
    end
    self.width = area.width
    local spacing = math.min(520, (area.width - 120) / #Shapes.list)
    self.scale = spacing / 340
    for index, emitter in ipairs(self.emitters) do
        local shape = Shapes.list[index]
        local x = area.x + area.width / 2 + (index - 3) * spacing
        local y = shape.name == 'cone' and Shapes.row + shape.size[1] * self.scale / 2 or Shapes.row
        emitter.position = {x, y}
        emitter:configure({shapeSize = {shape.size[1] * self.scale, shape.size[2] * self.scale}, startSize = 24 * self.scale})
    end
end

function Shapes:enter()
    self:frame{
        hint = 'Slow particles show where each shape spawns them. Raise the speed to see them leave the shape.',
        code = Shapes.code,
        controls = {ui.formField{label = 'Speed', ui.slider{id = 'speed', min = 0, max = 200, value = self.speed, showValue = true, decimals = 0, onChange = function(event)
            self.speed = event.value
            for _, emitter in ipairs(self.emitters) do
                emitter:configure({speed = {event.value, event.value * 1.5}})
            end
        end}}},
        focus = 'speed',
    }
end

function Shapes:update(dt)
    Shapes.super.update(self, dt)
    if not self.stage then
        return
    end
    self:fit()
    self.festival:update(dt)
    for _, emitter in ipairs(self.emitters) do
        emitter:update(dt)
    end
    self:report('New particles leave their shapes at %.0f to %.0f units per second.', self.speed, self.speed * 1.5)
end

-- Draws the light frame of an emitter, whose golden rim runs along the spawn area, so the particles can be compared with it.
function Shapes.drawFrame(emitter, shape, scale)
    local x, y, layer = emitter.x, emitter.y, {layer = 1}
    local width, height = shape.size[1] * scale, shape.size[2] * scale
    if shape.name == 'circle' or shape.name == 'ring' then
        graphics2d.drawCircle(x, y, width, Shapes.glass, layer)
        graphics2d.drawRing(x, y, width, 16, Festival.outline, layer)
        graphics2d.drawRing(x, y, width, 8, Shapes.gold, layer)
    elseif shape.name == 'rectangle' then
        local rect = {x - width, y - height, width * 2, height * 2}
        graphics2d.drawShape(rect, {radius = 6, color = Shapes.glass, borderWidth = 14, borderColor = Festival.outline, layer = 1})
        graphics2d.drawShape(rect, {radius = 6, color = '#00000000', borderWidth = 8, borderColor = Shapes.gold, layer = 1})
    elseif shape.name == 'cone' then
        local half, points = 0.6, {{x, y}}
        for step = 0, 16 do
            local angle = -math.pi / 2 - half + half * 2 * step / 16
            points[#points + 1] = {x + math.cos(angle) * width, y + math.sin(angle) * width}
        end
        graphics2d.drawPolygon(points, Shapes.glass, layer)
        graphics2d.drawPolyline(points, 16, Festival.outline, true, layer)
        graphics2d.drawPolyline(points, 8, Shapes.gold, true, layer)
    else
        graphics2d.drawCircle(x, y, 14, Festival.outline, layer)
        graphics2d.drawCircle(x, y, 9, Shapes.shine, layer)
    end
end

function Shapes:draw(area)
    self.festival:draw(Shapes.ground)
    self.festival:strings(graphics2d.canvasBounds().y + 6, 70, -3)
    for index, emitter in ipairs(self.emitters) do
        local shape = Shapes.list[index]
        local bottom = shape.name == 'point' and emitter.y or shape.name == 'cone' and emitter.y - 6 or emitter.y + math.max(shape.size[2], shape.name == 'rectangle' and 0 or shape.size[1]) * self.scale
        Festival.post(emitter.x, bottom, Shapes.ground + 26, 24, 0)
        Shapes.drawFrame(emitter, shape, self.scale)
        emitter:draw()
        Festival.caption(shape.title, emitter.x, Shapes.ground + 60, string.format("shape = '%s'", shape.name))
    end
end

return Shapes
