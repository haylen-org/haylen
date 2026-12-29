-- Progressive blur: the `blur` of a glass, of a group and of a presentation. A region over the landscape blurs by a radius that changes along a line, out from its center or by the waves of a render target, a card holds a picture that softens toward its bottom without reading past its edges, and a sheet of the interface shows the landscape blurred through its surface.
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local ui = require('haylen.ui')

local ParticleTest = require('categories.particles-2d.particle-test')
local Scenery = require('categories.effects.scenery')

local ProgressiveBlur = haylen.class('ProgressiveBlur', ParticleTest)

ProgressiveBlur.code = [[
-- Sharp in the middle of the region and soft toward its edge.
graphics2d.drawGlass(region, {blur = {kind = 'radial', stops = {{0.3, 0}, {1, 40}}}})
-- A picture that softens toward its bottom and never reads past its edges.
graphics2d.beginGroup({filter = {{blur = {edge = 'bounded', area = card, stops = {{0.4, 0}, {1, 24}}}}}})
ui.present(Sheet, {opacity = 0.6, blur = 24})]]

ProgressiveBlur.kinds = {
    {id = 'linear', text = 'Linear, from top to bottom'},
    {id = 'radial', text = 'Radial, out from the center'},
    {id = 'map', text = 'Map, by the waves of an image'},
}
ProgressiveBlur.glass = {width = 900, height = 520, radius = 40}
ProgressiveBlur.card = {-880, -360, 360, 440}
ProgressiveBlur.mapSize = 256
ProgressiveBlur.waves = 4

-- The screen of the sheet that shows the landscape through its surface.
ProgressiveBlur.sheet = {
    build = function()
        return ui.column{
            padding = 32,
            gap = 16,
            ui.label{text = 'Frosted sheet', font = 'heading'},
            ui.label{text = 'The surface covers 60 percent of the landscape and blurs what shows through it. Drag it down to close it.'},
        }
    end,
}

function ProgressiveBlur:init(entry)
    ProgressiveBlur.super.init(self, entry)
    self.scenery = Scenery()
    self.knight = assets.texture('sprites/images/hero.png', {filter = 'linear'})
    self.map = graphics.newRenderTarget(ProgressiveBlur.mapSize, ProgressiveBlur.mapSize, {filter = 'nearest'})
    self.mapCamera = graphics2d.newCamera()
    self.kind = 'radial'
    self.blur, self.sharp = 40, 0.3
    self.bounded, self.pinned = true, false
    self.x, self.y = 0, 0
end

function ProgressiveBlur:enter()
    self:frame{
        hint = 'The region follows the cursor. A click, a tap, Enter, Space or the south button pins it in place or lets it follow again.',
        code = ProgressiveBlur.code,
        cursor = true,
        controls = {
            ui.formField{label = 'Radius from', ui.combo{id = 'kind', items = ProgressiveBlur.kinds, selected = self.kind, onChange = function(event) self.kind = event.selected end}},
            ui.formField{label = 'Largest radius', ui.slider{id = 'blur', min = 0, max = 120, value = self.blur, showValue = true, decimals = 0, onChange = function(event) self.blur = event.value end}},
            ui.formField{label = 'Sharp until', ui.slider{id = 'sharp', min = 0, max = 0.9, value = self.sharp, showValue = true, onChange = function(event) self.sharp = event.value end}},
            ui.toggle{id = 'bounded', text = 'Keep the card within its edges', checked = self.bounded, onChange = function(event) self.bounded = event.checked end},
            ui.button{id = 'sheet', text = 'Show a frosted sheet', onClick = function() ui.present(ProgressiveBlur.sheet, {opacity = 0.6, blur = 24, detents = {'medium'}, owner = self}) end},
        },
    }
end

function ProgressiveBlur:update(dt)
    ProgressiveBlur.super.update(self, dt)
    self.scenery:update(dt)
    if self.stage and self:pressed() then
        self.pinned = not self.pinned
    end
    if not self.pinned then
        self.x, self.y = self.cursorX, self.cursorY
    end
    local stats = graphics2d.stats()
    self:report('The region blurs over 0 to %.0f units, and the frame takes %d passes and %d draw calls.', self.blur, stats.passes, stats.drawCalls)
end

-- The map draws before the canvas that reads it: soft bars that travel across it, whose red is the position of the blur.
function ProgressiveBlur:render()
    if self.kind == 'map' then
        local size = ProgressiveBlur.mapSize
        local step = size / ProgressiveBlur.waves
        local shift = (self.scenery.time * 30) % step
        graphics2d.beginTarget(self.map, self.mapCamera, {clear = '#FF000000'})
        for index = -1, ProgressiveBlur.waves do
            graphics2d.drawShape({index * step + shift - size / 2 + step * 0.25, -size, step * 0.5, size * 2}, {color = '#FFFF0000', softness = step * 0.5})
        end
    end
    ProgressiveBlur.super.render(self)
end

-- The table that the option `blur` of the region takes.
function ProgressiveBlur:regionBlur()
    return {kind = self.kind, image = self.kind == 'map' and self.map.texture or nil, stops = {{self.sharp, 0}, {1, self.blur}}}
end

-- The card draws its picture over a frame of gold, whose color bleeds into an unbounded blur and never into a bounded one.
function ProgressiveBlur:drawCard()
    local x, y, width, height = table.unpack(ProgressiveBlur.card)
    graphics2d.beginGroup({filter = {{blur = {edge = self.bounded and 'bounded' or 'unbounded', area = ProgressiveBlur.card, stops = {{0.4, 0}, {1, 24}}}}}, layer = 5})
    graphics2d.drawRect({x - 24, y - 24, width + 48, height + 48}, '#FFFFC93C')
    graphics2d.drawRect({x, y, width, height}, '#FF2F86F6', {layer = 1})
    graphics2d.draw(self.knight, x + width / 2, y + height - 20, {width = 320, height = 320, pivotY = 1, layer = 2})
    graphics2d.endGroup()
end

function ProgressiveBlur:draw(area)
    self.scenery:draw()
    for index = 0, 4 do
        graphics2d.drawCircle(-300 + index * 260, -120 + math.sin(self.scenery.time * 1.5 + index) * 120, 70, index % 2 == 0 and '#FFFFC93C' or '#FF2F86F6', {layer = 2})
    end
    self:drawCard()
    local region = ProgressiveBlur.glass
    graphics2d.drawGlass({self.x - region.width / 2, self.y - region.height / 2, region.width, region.height}, {blur = self:regionBlur(), radius = region.radius, borderWidth = 2, borderColor = '#80FFFFFF', layer = 10})
end

return ProgressiveBlur
