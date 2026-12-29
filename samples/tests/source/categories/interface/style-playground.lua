-- The style model of the UI live: a button, a card, a toggle and a slider whose sides, corners, corner shape, borders, shadows, outline and gradient a panel changes, keys that show each state, and a card that prints the style the controls take.
local haylen = require('haylen')
local input = require('haylen.input')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

local StylePlayground = haylen.class('StylePlayground', Test)

StylePlayground.code = [[
ui.button{text = 'Styled', style = {
    radius = 12, cornerShape = 'superellipse', border = {width = 2, color = 'accent'},
    shadows = {{y = 4, blur = 12, color = 'shadow'}},
    background = {gradient = 'linear', angle = math.pi / 2, stops = {'accent', 'accentStrong'}},
    hovered = {background = 'accentHover'}, focusVisible = {outline = {width = 3, offset = 2}},
    compact = {padding = 8}, dark = {color = 'onAccent'},
}}
ui.toggle{style = {track = {radius = 4}, knob = {radius = 2}}}
gui:setStyle('card', {elevation = 2, padding = {16, 24}})]]

-- The states the keys show, each with the key that shows it.
StylePlayground.states = {
    {id = 'rest', text = 'Rest', key = 'digit1'},
    {id = 'hovered', text = 'Hover', key = 'digit2'},
    {id = 'pressed', text = 'Press', key = 'digit3'},
    {id = 'focusVisible', text = 'Focus', key = 'digit4'},
    {id = 'checked', text = 'Selected', key = 'digit5'},
    {id = 'disabled', text = 'Disabled', key = 'digit6'},
}
StylePlayground.shapes = {{id = 'round', text = 'Round'}, {id = 'cut', text = 'Cut'}, {id = 'superellipse', text = 'Squircle'}}
StylePlayground.borderStyles = {{id = 'solid', text = 'Solid'}, {id = 'dashed', text = 'Dashed'}, {id = 'dotted', text = 'Dotted'}}
StylePlayground.sides = {{id = 'all', text = 'All'}, {id = 'top', text = 'Top'}, {id = 'start', text = 'Start'}, {id = 'bottom', text = 'Bottom'}}

-- The blocks of the states, which the controls show when the person moves over them or when a key shows the state.
StylePlayground.blocks = {
    hovered = {background = 'accentHover'},
    pressed = {background = 'accentStrong'},
    focusVisible = {outline = {width = 3, color = 'focus', offset = 2}},
    checked = {background = 'success'},
    disabled = {opacity = 0.5},
}

function StylePlayground:init(entry)
    StylePlayground.super.init(self, entry)
    self.values = {radius = 12, shape = 'round', border = 2, borderStyle = 'solid', side = 'all', blur = 12, elevation = 0, outline = 0, gradient = true}
    self.state = 'rest'
end

function StylePlayground:enter()
    self:frame{
        hint = 'The panel restyles the controls at once. Keys 1 to 6 show the controls at rest, hovered, pressed, focused, selected and disabled, and the card on the right prints the style they take.',
        code = StylePlayground.code,
        focus = 'radius',
        content = {self:columns()},
        controls = self:controls(),
    }
    self:apply()
end

function StylePlayground:columns()
    return layout.columns{
        layout.section('Styled controls', {grow = 1, align = 'stretch', gap = 24,
            ui.row{gap = 16, wrap = true, lineGap = 16, ui.button{id = 'button', text = 'Button'}, ui.toggle{id = 'toggle', text = 'Toggle'}},
            ui.slider{id = 'slider', accessibilityLabel = 'A slider', value = 0.4, align = 'stretch'},
            ui.card{id = 'card', gap = 8, ui.label{text = 'A card', font = 'heading'}, ui.label{text = 'Its corners, border and shadow follow the panel.', color = 'textMuted'}},
        }),
        layout.section('The style table', {grow = 1, align = 'stretch', ui.label{id = 'table', font = 'monospace', text = ''}}),
    }
end

function StylePlayground:controls()
    local values = self.values
    local function slider(id, label, minimum, maximum, step)
        return ui.formField{label = label, ui.slider{id = id, value = values[id], min = minimum, max = maximum, step = step, showValue = true, decimals = 0, onChange = function(event)
            values[id] = event.value
            self:apply()
        end}}
    end
    local function choice(id, label, items)
        return ui.formField{label = label, ui.segmentedControl{id = id, items = items, selected = values[id], onChange = function(event)
            values[id] = event.selected
            self:apply()
        end}}
    end
    local states = {}
    for index, state in ipairs(StylePlayground.states) do
        states[index] = {id = state.id, text = state.text}
    end
    return {
        ui.formField{label = 'State', ui.segmentedControl{id = 'state', items = states, selected = self.state, onChange = function(event)
            self:show(event.selected)
        end}},
        slider('radius', 'Corner radius', 0, 30, 1),
        choice('shape', 'Corner shape', StylePlayground.shapes),
        slider('border', 'Border width', 0, 6, 1),
        choice('borderStyle', 'Border style', StylePlayground.borderStyles),
        choice('side', 'Border sides', StylePlayground.sides),
        slider('blur', 'Shadow blur', 0, 24, 1),
        slider('elevation', 'Elevation', 0, 5, 1),
        slider('outline', 'Outline width', 0, 4, 1),
        ui.toggle{id = 'gradient', text = 'Gradient background', checked = values.gradient, onChange = function(event)
            values.gradient = event.checked
            self:apply()
        end},
    }
end

function StylePlayground:update(dt)
    StylePlayground.super.update(self, dt)
    for _, state in ipairs(StylePlayground.states) do
        if input.keyPressed(state.key) then
            self:show(state.id)
        end
    end
end

-- Shows the controls in a state: its block joins the values of the style, and the selected and disabled states also check and disable the controls.
function StylePlayground:show(state)
    self.state = state
    self:set('state', {selected = state})
    self:apply()
end

-- The values that the panel sets, with the block of the state that the keys show joined into them.
function StylePlayground:makeStyle()
    local values = self.values
    local border = {width = values.border, color = 'accent', style = values.borderStyle}
    if values.side ~= 'all' then
        border = {style = values.borderStyle, [values.side] = {width = values.border, color = 'accent'}}
    end
    local style = {
        radius = values.radius,
        cornerShape = values.shape,
        border = border,
        shadows = {{y = math.floor(values.blur / 3), blur = values.blur, color = 'shadow'}},
        elevation = values.elevation,
        outline = {width = values.outline, color = 'focus', offset = 2},
        background = values.gradient and {gradient = 'linear', angle = math.pi / 2, stops = {'accent', 'accentStrong'}} or 'raised',
        color = values.gradient and 'onAccent' or 'text',
    }
    for state, block in pairs(StylePlayground.blocks) do
        style[state] = block
    end
    local shown = StylePlayground.blocks[self.state]
    for key, value in pairs(shown or {}) do
        style[key] = value
    end
    return style
end

function StylePlayground:apply()
    local style = self:makeStyle()
    local disabled = self.state == 'disabled'
    local checked = self.state == 'checked'
    self.gui:setStyle('button', style)
    self:set('button', {enabled = not disabled, checked = checked, variant = checked and 'toolbar' or 'default'})
    self.gui:setStyle('card', {radius = style.radius, cornerShape = style.cornerShape, border = style.border, shadows = style.shadows, elevation = style.elevation, outline = style.outline})
    self.gui:setStyle('toggle', {track = {radius = style.radius, cornerShape = style.cornerShape, border = style.border, outline = style.outline}, knob = {radius = style.radius, shadows = style.shadows}})
    self:set('toggle', {enabled = not disabled, checked = checked})
    self.gui:setStyle('slider', {track = {radius = style.radius, border = style.border}, fill = {radius = style.radius, background = style.background}, knob = {radius = style.radius, cornerShape = style.cornerShape, shadows = style.shadows, outline = style.outline}})
    self:set('slider', {enabled = not disabled})
    self:set('table', {text = StylePlayground.describe(style, '')})
    self:status(string.format('The controls show the state "%s" with corners of %d units.', self.state, self.values.radius))
end

-- Writes a value as Lua, with the keys of a table in order so the text stays put while the values change.
function StylePlayground.describe(value, indent)
    if type(value) == 'string' then
        return string.format('%q', value)
    end
    if type(value) ~= 'table' then
        return tostring(value)
    end
    if #value > 0 then
        local items = {}
        for index, item in ipairs(value) do
            items[index] = StylePlayground.describe(item, indent)
        end
        return '{' .. table.concat(items, ', ') .. '}'
    end
    local keys = {}
    for key in pairs(value) do
        keys[#keys + 1] = key
    end
    table.sort(keys)
    local lines = {}
    for index, key in ipairs(keys) do
        lines[index] = indent .. '  ' .. key .. ' = ' .. StylePlayground.describe(value[key], indent .. '  ') .. ','
    end
    return '{\n' .. table.concat(lines, '\n') .. '\n' .. indent .. '}'
end

return StylePlayground
