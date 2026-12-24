-- Texture filters: one knight of pixel art drawn with each filter, at a scale that is no whole number and turning slowly. The filter "nearest" makes some art pixels wider than others and leaves steps on their borders, "linear" blurs all of them, and "pixelArt" keeps every art pixel flat and of one size with smooth borders.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local ui = require('haylen.ui')

local Plate = require('categories.sprites.plate')
local SpriteTest = require('categories.sprites.sprite-test')

local TextureFilters = haylen.class('TextureFilters', SpriteTest)

TextureFilters.code = [[
local knight = assets.texture('camera-2d/knight.png', {filter = 'pixelArt'})
graphics2d.draw(knight, x, y, {source = {0, 0, 16, 16}, width = 16 * scale, height = 16 * scale, rotation = turn})]]

TextureFilters.filters = {'nearest', 'linear', 'pixelArt'}
TextureFilters.names = {nearest = 'Nearest', linear = 'Linear', pixelArt = 'Pixel art'}
TextureFilters.artSize = 16
TextureFilters.turnSpeed = 0.15

function TextureFilters:enter()
    self.knights = {}
    for index, filter in ipairs(TextureFilters.filters) do
        self.knights[index] = assets.texture('camera-2d/knight.png', {filter = filter})
    end
    self.scale = 13.4
    self.turning = true
    self.turn = 0
    self:frame{
        code = TextureFilters.code,
        hint = 'Change the scale, or stop the turn, and compare the squares of the three knights.',
        controls = {
            ui.formField{label = 'Pixels of the design for each art pixel', ui.slider{id = 'scale', min = 1, max = 24, value = self.scale, decimals = 1, showValue = true, onChange = function(event) self.scale = event.value end}},
            ui.toggle{id = 'turning', text = 'Turn the knights', checked = true, onChange = function(event) self:setTurning(event.checked) end},
        },
        focus = 'scale',
    }
end

-- A knight that stops stands upright, where only the scale changes its squares.
function TextureFilters:setTurning(turning)
    self.turning = turning
    self.turn = 0
end

function TextureFilters:update(dt)
    TextureFilters.super.update(self, dt)
    if self.turning then
        self.turn = self.turn + TextureFilters.turnSpeed * dt
    end
    self:status(string.format('Each art pixel covers %.1f units, %s.', self.shown or self.scale, self.turning and 'and the knights turn' or 'and the knights stand upright'))
end

-- Each knight fits its column at any turn, in a narrow window too.
function TextureFilters:draw(area)
    local column = area.width / #self.knights
    local size = math.min(TextureFilters.artSize * self.scale, column * 0.68, area.height * 0.6)
    self.shown = size / TextureFilters.artSize
    for index, knight in ipairs(self.knights) do
        local x = column * (index - 0.5)
        graphics2d.draw(knight, x, area.height * 0.45, {source = {0, 0, TextureFilters.artSize, TextureFilters.artSize}, width = size, height = size, rotation = self.turn})
        Plate.draw(TextureFilters.names[TextureFilters.filters[index]], x, area.height * 0.9)
    end
end

return TextureFilters
