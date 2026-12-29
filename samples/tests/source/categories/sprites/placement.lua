-- Draws placed by the stacks of the canvas, each card one of them: badges that a pushed transform turns and scales around a center, nested transforms that compose, a group colored and faded by the tint picked, stripes and a moving ball cut by a clip whose corners the slider rounds, and a text laid out once and drawn every frame at several places.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')
local text = require('haylen.text')
local ui = require('haylen.ui')

local Panels = require('categories.sprites.panels')
local SpriteTest = require('categories.sprites.sprite-test')

local Placement = haylen.class('Placement', SpriteTest)

Placement.tints = {{id = 'none', text = 'None'}, {id = 'warm', text = 'Warm'}, {id = 'cool', text = 'Cool'}, {id = 'faded', text = 'Faded'}}
Placement.tintColors = {none = '#FFFFFFFF', warm = '#FFFFB070', cool = '#FF80C8FF', faded = '#60FFFFFF'}
Placement.stripes = {'#FFE63946', '#FFF1FAEE', '#FF457B9D', '#FFFFB703', '#FF2A9D8F', '#FFE76F51'}
Placement.badges = 6
-- The dots of the tinted cards, which stand apart from the light cards they lie on.
Placement.dots = {'#FFE63946', '#FF457B9D', '#FFFFB703', '#FF2A9D8F'}
Placement.copies = 4

-- The cards of each layout in world units around the center of the view, which the camera fits into the play area.
Placement.layouts = {
    landscape = {view = {1700, 800}, cards = {transforms = {-830, -380, 820, 380}, tints = {10, -380, 820, 380}, clips = {-830, 20, 820, 360}, text = {10, 20, 820, 360}}},
    portrait = {view = {900, 1700}, cards = {transforms = {-430, -830, 860, 400}, tints = {-430, -410, 860, 400}, clips = {-430, 10, 860, 400}, text = {-430, 430, 860, 400}}},
}

Placement.code = [[
graphics2d.pushTransform(m.transform2d({x, y}, angle, {scale, scale}))
graphics2d.drawShape({-60, -24, 120, 48}, {radius = 24, color = '#FF2A9D8F'})
graphics2d.popTransform()
graphics2d.pushTint('#60FFFFFF')  -- Every draw until popTint fades.
graphics2d.pushClip({x, y, width, height}, radius)  -- Rounded corners.
local laid = text.layout(nil, 'Laid out once', {size = 40})
graphics2d.drawText(laid, x, y, {color = '#FFFFFFFF'})  -- No shaping again.]]

function Placement:enter()
    self.tint, self.radius, self.turning = 'warm', 48, true
    self.time = 0
    self.laid = text.layout(nil, 'Laid out once', {size = 40})
    self.layout = Placement.layouts.landscape
    self:frame{
        code = Placement.code,
        view = self.layout.view,
        hint = 'Pick the tint of the second card, round the corners of the clip and stop the turning.',
        controls = {
            ui.formField{label = 'Tint', ui.segmentedControl{id = 'tint', items = Placement.tints, selected = self.tint, onChange = function(event) self.tint = event.selected end}},
            ui.formField{label = 'Clip corners', ui.slider{id = 'radius', min = 0, max = 120, value = self.radius, step = 1, showValue = true, onChange = function(event) self.radius = event.value end}},
            ui.toggle{id = 'turning', text = 'Turn', checked = self.turning, onChange = function(event) self.turning = event.checked end},
        },
        focus = 'tint',
    }
end

-- Picks the layout that draws the cards larger in the play area.
function Placement:resize(area)
    self.layout = Panels.layout(Placement.layouts, area)
    self.view = self.layout.view
end

function Placement:update(dt)
    Placement.super.update(self, dt)
    if self.turning then
        self.time = self.time + dt
    end
    self:status(string.format('The tint "%s" colors the second card, and the text drawn %d times was laid out once.', self.tint, Placement.copies))
end

-- Draws a pill with a short label around the origin of the transform that places it.
function Placement:drawBadge(color, label, labelColor)
    graphics2d.drawShape({-60, -24, 120, 48}, {radius = 24, color = color, layer = 1})
    graphics2d.drawText(nil, label, 0, 0, {size = 26, color = labelColor or '#FFFFFFFF', anchor = {0.5, 0.5}, layer = 2})
end

-- Badges turn around the center of the card under one transform each, and the middle badge nests a spin inside a scale.
function Placement:drawTransforms(rect)
    local inner = Panels.card(rect, 'Transforms')
    local x, y = inner[1] + inner[3] / 2, inner[2] + inner[4] / 2
    local orbit = math.min(inner[3], inner[4]) * 0.38
    for index = 1, Placement.badges do
        local angle = self.time * 0.5 + (index - 1) * 2 * math.pi / Placement.badges
        local scale = 0.7 + 0.3 * math.sin(self.time * 1.5 + index)
        graphics2d.pushTransform(m.transform2d({x + math.cos(angle) * orbit * 1.6, y + math.sin(angle) * orbit}, angle, {scale, scale}))
        local color = Placement.stripes[index]
        self:drawBadge(color, tostring(index), color == '#FFF1FAEE' and '#FF1B2A41' or nil)
        graphics2d.popTransform()
    end

    graphics2d.pushTransform(m.transform2d({x, y}, 0, {1.3, 1.3}))
    graphics2d.pushTransform(m.transform2d({0, 0}, -self.time, {1, 1}))
    self:drawBadge('#FF3A4766', 'Nested')
    graphics2d.popTransform()
    graphics2d.popTransform()
end

-- One tint colors every draw of the group, shapes, a path of circles and text alike.
function Placement:drawTints(rect)
    local inner = Panels.card(rect, 'Tints')
    local y = inner[2] + inner[4] / 2 - 10
    graphics2d.pushTint(Placement.tintColors[self.tint])
    for index = 1, 4 do
        local x = inner[1] + inner[3] * (index - 0.5) / 4
        graphics2d.drawShape({x - 70, y - 70, 140, 140}, {radius = 28, color = '#FFF1FAEE', layer = 1})
        graphics2d.drawCircle(x, y, 44, Placement.dots[index], {layer = 2})
    end
    graphics2d.drawText(nil, 'Tinted together', inner[1] + inner[3] / 2, inner[2] + inner[4] - Panels.captionSize - 2, {size = Panels.captionSize, color = '#FFFFFFFF', anchor = {0.5, 0}, layer = 3})
    graphics2d.popTint()
end

-- Stripes and a ball that crosses them, cut by a clip with the corners of the slider, beside a clip that a transform turns.
function Placement:drawClips(rect)
    local inner = Panels.card(rect, 'Rounded clips')
    local width = inner[3] * 0.55
    local area = {inner[1], inner[2], width, inner[4]}
    graphics2d.pushClip(area, math.min(self.radius, area[3] / 2, area[4] / 2))
    local band = area[4] / #Placement.stripes
    for index, color in ipairs(Placement.stripes) do
        graphics2d.drawRect({area[1], area[2] + (index - 1) * band, area[3], band + 1}, color, {layer = 1})
    end
    graphics2d.drawCircle(area[1] + area[3] * (0.5 + 0.5 * math.sin(self.time * 1.2)), area[2] + area[4] / 2, area[4] * 0.3, '#FF1E1B33', {layer = 2})
    graphics2d.popClip()

    local side = math.min(inner[3] - width - 40, inner[4]) * 0.7
    local x, y = inner[1] + width + (inner[3] - width) / 2, inner[2] + inner[4] / 2
    graphics2d.pushTransform(m.transform2d({x, y}, self.time * 0.4, {1, 1}))
    graphics2d.pushClip({-side / 2, -side / 2, side, side}, side * 0.2)
    for index, color in ipairs(Placement.stripes) do
        graphics2d.drawRect({-side, -side + (index - 1) * side / 3, side * 2, side / 3 + 1}, color, {layer = 1})
    end
    graphics2d.popClip()
    graphics2d.popTransform()
end

-- One layout of the text, drawn at a different place, angle and size each frame without shaping it again.
function Placement:drawText(rect)
    local inner = Panels.card(rect, 'Text laid out once')
    local step = inner[4] / Placement.copies
    for index = 1, Placement.copies do
        local angle = math.sin(self.time + index) * 0.12
        local scale = 0.7 + 0.15 * index
        graphics2d.pushTransform(m.transform2d({inner[1] + 20 + (index - 1) * 40, inner[2] + (index - 0.5) * step}, angle, {scale, scale}))
        graphics2d.drawText(self.laid, 0, 0, {color = Placement.stripes[index], anchor = {0, 0.5}, layer = 1})
        graphics2d.popTransform()
    end
end

function Placement:draw(area)
    local cards = self.layout.cards
    self:drawTransforms(cards.transforms)
    self:drawTints(cards.tints)
    self:drawClips(cards.clips)
    self:drawText(cards.text)
end

return Placement
