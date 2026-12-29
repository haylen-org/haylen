-- Boxes of the 2D renderer, each card one side of them: a box that the panel shapes property by property, with its corners, border, background, shadow and outline, beside a grid of boxes that each show one feature, corners of two radii, a color for each side, dashes and dots, cut, superellipse and continuous corners, the three gradients, a gradient border, outer and inner shadows and an outline.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local ui = require('haylen.ui')

local Panels = require('categories.sprites.panels')
local SpriteTest = require('categories.sprites.sprite-test')

local Boxes = haylen.class('Boxes', SpriteTest)

Boxes.corners = {{id = 'round', text = 'Round'}, {id = 'cut', text = 'Cut'}, {id = 'superellipse', text = 'Super'}, {id = 'continuous', text = 'Smooth'}}
Boxes.styles = {{id = 'solid', text = 'Solid'}, {id = 'dashed', text = 'Dashed'}, {id = 'dotted', text = 'Dotted'}}
Boxes.aligns = {{id = 'inside', text = 'Inside'}, {id = 'center', text = 'Center'}, {id = 'outside', text = 'Outside'}}
Boxes.backgrounds = {{id = 'color', text = 'Color'}, {id = 'linear', text = 'Linear'}, {id = 'radial', text = 'Radial'}, {id = 'conic', text = 'Conic'}}
Boxes.paints = {
    color = '#FF4FA3E0',
    linear = {kind = 'linear', colors = {'#FF4FA3E0', '#FF7BC67B'}, angle = 0.6},
    radial = {kind = 'radial', colors = {'#FFF1FAEE', '#FF457B9D'}},
    conic = {kind = 'conic', colors = {'#FFE63946', '#FFFFB703', '#FF2A9D8F', '#FF457B9D', '#FFE63946'}},
}

-- The light field that the boxes lie on, under them, where their shadows show, and the ink of the captions over it.
Boxes.field = '#FFE3E8F0'
Boxes.ink = '#FF1B2A41'
Boxes.captionSize = 22

-- One box for each feature, with the caption under it.
Boxes.features = {
    {caption = 'Round', options = {background = '#FF4FA3E0', radius = 24}},
    {caption = 'Two radii', options = {background = '#FFB07CC6', radius = {40, 16}}},
    {caption = 'Sides', options = {background = '#FFFFFFFF', radius = 12, border = {width = 4, color = '#FF1B2A41', top = {width = 10, color = '#FFE63946'}, bottom = {width = 2, color = '#FF2A9D8F'}}}},
    {caption = 'Dashed', options = {background = '#FFF1FAEE', radius = 18, border = {width = 4, color = '#FF457B9D', style = 'dashed'}}},
    {caption = 'Dotted', options = {radius = 30, border = {width = 6, color = '#FFE76F51', style = 'dotted'}}},
    {caption = 'Cut', options = {background = '#FFFFB703', radius = 22, cornerShape = 'cut'}},
    {caption = 'Superellipse', options = {background = '#FF2A9D8F', radius = 34, cornerShape = 'superellipse'}},
    {caption = 'Continuous', options = {background = '#FF457B9D', radius = 26, cornerShape = 'continuous'}},
    {caption = 'Linear', options = {background = {kind = 'linear', colors = {'#FFE63946', '#FFFFB703'}, angle = 0.6}, radius = 16}},
    {caption = 'Radial', options = {background = {kind = 'radial', colors = {'#FFF1FAEE', '#FF457B9D'}}, radius = 40}},
    {caption = 'Conic', options = {background = {kind = 'conic', colors = {'#FFE63946', '#FFFFB703', '#FF2A9D8F', '#FF457B9D', '#FFE63946'}}, radius = 60}},
    {caption = 'Gradient border', options = {background = '#FFFFFFFF', radius = 20, border = {width = 6, color = {kind = 'linear', colors = {'#FFE63946', '#FF457B9D'}}}}},
    {caption = 'Shadow', options = {background = '#FFFFFFFF', radius = 16, shadows = {{y = 8, blur = 24, color = '#60000000'}, {y = 1, blur = 3, color = '#40000000'}}}},
    {caption = 'Inner shadow', options = {background = '#FFE9EDF3', radius = 20, border = {width = 1, color = '#FFB0BAC8'}, shadows = {{y = 4, blur = 10, color = '#70000000', inset = true}}}},
    {caption = 'Outline', options = {background = '#FF2A9D8F', radius = 14, outline = {width = 3, color = '#FFE76F51', offset = 4}}},
}
Boxes.columns = 5

-- The cards of each layout in world units around the center of the view, which the camera fits into the play area.
Boxes.layouts = {
    landscape = {view = {1700, 800}, cards = {shaped = {-830, -380, 820, 760}, features = {10, -380, 820, 760}}},
    portrait = {view = {900, 1700}, cards = {shaped = {-430, -830, 860, 800}, features = {-430, 10, 860, 820}}},
}

Boxes.code = [[
graphics2d.drawBox({x, y, 320, 180}, {
    background = {kind = 'linear', colors = {'#FF4FA3E0', '#FF7BC67B'}},
    radius = {{48, 24}, 48, 12, 12}, cornerShape = 'continuous',
    border = {width = 4, color = '#FFFFFFFF', style = 'dashed', align = 'center'},
    shadows = {{y = 12, blur = 30, color = '#50000000'}, {blur = 8, inset = true}},
    outline = {width = 2, color = '#FF3080FF', offset = 3},
})]]

function Boxes:enter()
    self.corner, self.radiusX, self.radiusY, self.exponent = 'continuous', 48, 48, 4
    self.borderWidth, self.borderStyle, self.borderAlign = 6, 'solid', 'inside'
    self.background = 'linear'
    self.blur, self.shadowY, self.spread, self.inset = 30, 12, 0, false
    self.outlineWidth = 0
    self.layout = Boxes.layouts.landscape
    self:rebuild()
    self:frame{
        code = Boxes.code,
        view = self.layout.view,
        hint = 'Shape the box on the left with the panel, and compare each feature in the grid.',
        controls = {
            ui.formField{label = 'Corners', ui.segmentedControl{id = 'corner', items = Boxes.corners, selected = self.corner, onChange = function(event) self:change('corner', event.selected) end}},
            ui.formField{label = 'Horizontal radius', ui.slider{id = 'radiusX', min = 0, max = 160, value = self.radiusX, step = 1, showValue = true, onChange = function(event) self:change('radiusX', event.value) end}},
            ui.formField{label = 'Vertical radius', ui.slider{id = 'radiusY', min = 0, max = 160, value = self.radiusY, step = 1, showValue = true, onChange = function(event) self:change('radiusY', event.value) end}},
            ui.formField{label = 'Superellipse exponent', ui.slider{id = 'exponent', min = 1, max = 12, value = self.exponent, step = 0.5, showValue = true, onChange = function(event) self:change('exponent', event.value) end}},
            ui.formField{label = 'Background', ui.segmentedControl{id = 'background', items = Boxes.backgrounds, selected = self.background, onChange = function(event) self:change('background', event.selected) end}},
            ui.formField{label = 'Border width', ui.slider{id = 'borderWidth', min = 0, max = 24, value = self.borderWidth, step = 1, showValue = true, onChange = function(event) self:change('borderWidth', event.value) end}},
            ui.formField{label = 'Border style', ui.segmentedControl{id = 'borderStyle', items = Boxes.styles, selected = self.borderStyle, onChange = function(event) self:change('borderStyle', event.selected) end}},
            ui.formField{label = 'Border alignment', ui.segmentedControl{id = 'borderAlign', items = Boxes.aligns, selected = self.borderAlign, onChange = function(event) self:change('borderAlign', event.selected) end}},
            ui.formField{label = 'Shadow blur', ui.slider{id = 'blur', min = 0, max = 80, value = self.blur, step = 1, showValue = true, onChange = function(event) self:change('blur', event.value) end}},
            ui.formField{label = 'Shadow offset', ui.slider{id = 'shadowY', min = -40, max = 40, value = self.shadowY, step = 1, showValue = true, onChange = function(event) self:change('shadowY', event.value) end}},
            ui.formField{label = 'Shadow spread', ui.slider{id = 'spread', min = -20, max = 20, value = self.spread, step = 1, showValue = true, onChange = function(event) self:change('spread', event.value) end}},
            ui.toggle{id = 'inset', text = 'Inner shadow', checked = self.inset, onChange = function(event) self:change('inset', event.checked) end},
            ui.formField{label = 'Outline width', ui.slider{id = 'outlineWidth', min = 0, max = 12, value = self.outlineWidth, step = 1, showValue = true, onChange = function(event) self:change('outlineWidth', event.value) end}},
        },
        focus = 'corner',
    }
end

-- Keeps the value of a control and builds the options of the box again, so the frames between changes draw the same table.
function Boxes:change(key, value)
    self[key] = value
    self:rebuild()
end

function Boxes:rebuild()
    local cornerShape = self.corner == 'superellipse' and self.exponent or self.corner
    self.shaped = {
        background = Boxes.paints[self.background],
        radius = {self.radiusX, self.radiusY},
        cornerShape = cornerShape,
        border = {width = self.borderWidth, color = '#FFFFFFFF', style = self.borderStyle, align = self.borderAlign},
        shadows = {{y = self.shadowY, blur = self.blur, spread = self.spread, color = self.inset and '#90000000' or '#60000000', inset = self.inset}},
        outline = {width = self.outlineWidth, color = '#FF3080FF', offset = 4},
    }
end

-- Picks the layout that draws the cards larger in the play area.
function Boxes:resize(area)
    self.layout = Panels.layout(Boxes.layouts, area)
    self.view = self.layout.view
end

function Boxes:update(dt)
    Boxes.super.update(self, dt)
    self:status(string.format('A %s box with corners of %d by %d, a %s border of %d and a shadow blurred by %d.', self.corner, self.radiusX, self.radiusY, self.borderStyle, self.borderWidth, self.blur))
end

-- The box of the panel in the middle of a light field, whose room leaves space for its shadow and outline.
function Boxes:drawShaped(rect)
    local inner = Panels.card(rect, 'Your box')
    graphics2d.drawBox(inner, {background = Boxes.field, radius = 14, layer = -5})
    local width, height = inner[3] * 0.6, inner[4] * 0.5
    graphics2d.drawBox({inner[1] + (inner[3] - width) / 2, inner[2] + (inner[4] - height) / 2, width, height}, self.shaped)
end

-- The boxes of the features in a grid on a light field, each over its caption.
function Boxes:drawFeatures(rect)
    local inner = Panels.card(rect, 'One feature each')
    graphics2d.drawBox(inner, {background = Boxes.field, radius = 14, layer = -5})
    local rows = math.ceil(#Boxes.features / Boxes.columns)
    local cellWidth, cellHeight = inner[3] / Boxes.columns, inner[4] / rows
    local margin = math.min(cellWidth, cellHeight) * 0.14
    for index, feature in ipairs(Boxes.features) do
        local column, row = (index - 1) % Boxes.columns, (index - 1) // Boxes.columns
        local x, y = inner[1] + column * cellWidth, inner[2] + row * cellHeight
        local boxHeight = cellHeight - margin * 2 - Boxes.captionSize * 1.4
        graphics2d.drawBox({x + margin, y + margin, cellWidth - margin * 2, boxHeight}, feature.options)
        Panels.caption(feature.caption, x + cellWidth / 2, y + margin + boxHeight + Boxes.captionSize * 0.3, {size = Boxes.captionSize, color = Boxes.ink})
    end
end

function Boxes:draw(area)
    local cards = self.layout.cards
    self:drawShaped(cards.shaped)
    self:drawFeatures(cards.features)
end

return Boxes
