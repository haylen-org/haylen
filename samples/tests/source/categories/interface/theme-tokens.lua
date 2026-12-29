-- The tokens of a theme live: a panel picks the palette, the density, the scale of elevation and the look, dark, light, high contrast or forced colors, switches through an animated transition, and a card prints the part of the theme file that the panel changed.
local accessibility = require('haylen.accessibility')
local haylen = require('haylen')
local ui = require('haylen.ui')
local window = require('haylen.window')

local Results = require('harness.results')
local Test = require('harness.test')
local layout = require('categories.interface.layout')
local StylePlayground = require('categories.interface.style-playground')

local ThemeTokens = haylen.class('ThemeTokens', Test)

ThemeTokens.code = [[
ui.addTheme({name = 'tokens', palette = {brand = '#FF2F6FDE'},
    colors = {accent = 'palette.brand'},
    tokens = {density = 'compact', space = {medium = 12}, elevation = {['2'] = {key = {y = 6, blur = 14, opacity = 0.4}, tint = 0.08}}}})
ui.setTheme('tokens', {transition = {duration = 'motion.medium', easing = 'motion.emphasized'}})
ui.card{style = {background = 'palette.brand', padding = 'space.medium', radius = 'radius.large', elevation = 'elevation.2'}}
ui.label{text = 'Title', style = {font = 'type.titleLarge'}, maxTextScale = 1.5}]]

ThemeTokens.palettes = {
    {id = 'ocean', text = 'Ocean', brand = '#FF2F6FDE', soft = '#FF1B3A6B'},
    {id = 'forest', text = 'Forest', brand = '#FF2E9E5B', soft = '#FF1C4D33'},
    {id = 'sunset', text = 'Sunset', brand = '#FFE0643A', soft = '#FF6B2E1F'},
}
ThemeTokens.densities = {{id = 'compact', text = 'Compact'}, {id = 'standard', text = 'Standard'}, {id = 'comfortable', text = 'Comfortable'}}
ThemeTokens.looks = {{id = 'dark', text = 'Dark'}, {id = 'light', text = 'Light'}, {id = 'contrast', text = 'High contrast'}, {id = 'forced', text = 'Forced colors'}}

-- The shadows of each scale of elevation for the levels 1 to 3, with the tint of a surface at each level.
ThemeTokens.elevations = {
    {id = 'flat', text = 'Flat', levels = {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}}, tint = 0},
    {id = 'soft', text = 'Soft', levels = {{1, 3, 0.25}, {3, 8, 0.3}, {6, 16, 0.35}}, tint = 0.04},
    {id = 'deep', text = 'Deep', levels = {{2, 6, 0.4}, {6, 16, 0.5}, {12, 32, 0.6}}, tint = 0.1},
}

-- The labels that measure the text of three families of the type scale, which the UI scales by the curve of the text size of the system.
ThemeTokens.samples = {{role = 'body', name = 'Body', node = 'size-body'}, {role = 'title', name = 'title', node = 'size-title'}, {role = 'caption', name = 'caption', node = 'size-caption'}}

-- How far the size that a label draws at may lie from the size of the system, as a share of that size, besides the size that one pixel of its line stands for, since a line takes whole pixels.
ThemeTokens.sizeTolerance = 0.01

-- The colors that a contrast theme of a system forces, which the look "Forced colors" gives the UI as the system would.
ThemeTokens.forcedColors = {canvas = '#000000', canvasText = '#FFFFFF', linkText = '#FFFF00', grayText = '#3FF23F', highlight = '#1AEBFF', highlightText = '#000000', buttonFace = '#000000', buttonText = '#FFFFFF'}

function ThemeTokens:init(entry)
    ThemeTokens.super.init(self, entry)
    self.values = {palette = 'ocean', density = 'standard', elevation = 'soft', look = 'dark', animated = true}
    self.serial = 0
end

function ThemeTokens:enter()
    self.results = Results(self.entry.code)
    self.textSizes = nil
    self:frame{
        hint = 'The panel builds a theme from tokens and switches to it, through a transition of the duration and the easing of the theme while "Animate" is on. The card on the right prints the part of the theme file that the panel changed.',
        code = ThemeTokens.code,
        focus = 'palette',
        content = {self:columns()},
        controls = self:controls(),
    }
    self.results:show(self.gui)
    self:apply()
end

function ThemeTokens:update(dt)
    ThemeTokens.super.update(self, dt)
    self:checkTextSizes()
end

-- Measures the size that each sample label draws its text at, from the height of its line and the line of its font role at the size of the theme, in points of the screen, and checks it against the size that the system gives text of that size. The UI tests compare the line with the sizes of the system itself.
function ThemeTokens:checkTextSizes()
    local scaling = ui.scaling()
    local scale, points = scaling.units, scaling.points
    local parts = {}
    local follows = true
    for index, sample in ipairs(ThemeTokens.samples) do
        local bounds = self.gui:bounds(sample.node)
        if bounds == nil then
            return
        end
        local font = ui.themeFont(sample.role)
        local size = font.size * points
        local drawn = font.size * bounds.height / scale / font.lineHeight * points
        local pixel = font.size / font.lineHeight / window.pixelDensity()
        local system = accessibility.scaleText(size, sample.role)
        follows = follows and math.abs(drawn - system) <= system * ThemeTokens.sizeTolerance + pixel
        parts[index] = string.format('%s of %.2f points draws at %.2f points within %.2f points', sample.name, size, drawn, pixel)
    end
    local detail = table.concat(parts, ', ') .. '.'
    if detail == self.textSizes then
        return
    end
    self.textSizes = detail
    self.results:set('text', follows and 'pass' or 'fail', 'The text follows the text size of the system', detail)
end

function ThemeTokens:exit()
    ui.setForcedColors('system')
    ui.setTheme('dark')
    ThemeTokens.super.exit(self)
end

function ThemeTokens:columns()
    local cards = {}
    for level = 1, 3 do
        cards[level] = ui.card{grow = 1, gap = 8, style = {elevation = 'elevation.' .. level, padding = 'space.medium'},
            ui.label{text = 'Level ' .. level, style = {font = 'type.titleSmall'}},
            ui.label{text = 'Its shadow comes from the elevation of the theme.', color = 'textMuted', wrap = true},
        }
    end
    return layout.columns{
        layout.section('Tokens on screen', {grow = 1, align = 'stretch', gap = 16,
            ui.row{gap = 16, lineGap = 16, wrap = true, align = 'stretch', children = cards},
            ui.row{id = 'brand', wrap = true, gap = 12, style = {background = 'palette.brand', padding = 'space.medium', radius = 'radius.large'},
                ui.label{text = 'Brand', style = {font = 'type.headlineSmall', color = 'onAccent'}, maxTextScale = 1.5},
                ui.badge{text = 'palette.brand', tone = 'accent'},
            },
            ui.row{gap = 12, wrap = true, ui.button{text = 'Default'}, ui.button{text = 'Primary', variant = 'primary'}, ui.toggle{text = 'Toggle', checked = true}},
            ui.slider{value = 0.6, align = 'stretch'},
            ui.row{wrap = true, gap = 16, alignItems = 'end', ui.label{id = 'size-body', text = 'Body', font = 'body'}, ui.label{id = 'size-title', text = 'Title', font = 'title'}, ui.label{id = 'size-caption', text = 'Caption', font = 'caption'}},
        }),
        ui.column{grow = 1, align = 'stretch', gap = 24,
            self.results:view('Text size'),
            layout.section('The theme file', {align = 'stretch', ui.scroll{maxHeight = 240, ui.label{id = 'file', font = 'monospace', text = ''}}}),
        },
    }
end

function ThemeTokens:controls()
    local values = self.values
    local function choice(id, label, items)
        local shown = {}
        for index, item in ipairs(items) do
            shown[index] = {id = item.id, text = item.text}
        end

        -- Large text leaves the segments of a narrow column too little width, so a combo box offers the same choices.
        local picker = layout.stacks() and ui.combo or ui.segmentedControl
        return ui.formField{label = label, picker{id = id, items = shown, selected = values[id], onChange = function(event)
            values[id] = event.value
            self:apply()
        end}}
    end
    return {
        choice('palette', 'Palette', ThemeTokens.palettes),
        choice('density', 'Density', ThemeTokens.densities),
        choice('elevation', 'Elevation', ThemeTokens.elevations),
        choice('look', 'Look', ThemeTokens.looks),
        ui.toggle{id = 'animated', text = 'Animate', checked = values.animated, onChange = function(event)
            values.animated = event.checked
        end},
    }
end

function ThemeTokens.find(items, id)
    for _, item in ipairs(items) do
        if item.id == id then
            return item
        end
    end
end

-- The part of the theme file that the panel sets: the palette, the accent that names it, the density and the levels of elevation. Each change takes the other of two names, since a theme added again under the name on screen takes its place at once, and the switch between the two moves through the transition.
function ThemeTokens:makeDefinition()
    local values = self.values
    local palette = ThemeTokens.find(ThemeTokens.palettes, values.palette)
    local scale = ThemeTokens.find(ThemeTokens.elevations, values.elevation)
    local levels = {}
    for level, cast in ipairs(scale.levels) do
        levels[tostring(level)] = {key = {y = cast[1], blur = cast[2], opacity = cast[3]}, tint = scale.tint * level}
    end
    return {
        name = self.serial % 2 == 0 and 'tokens' or 'tokensNext',
        palette = {brand = palette.brand, brandSoft = palette.soft},
        colors = {accent = 'palette.brand', accentBackground = 'palette.brandSoft'},
        tokens = {density = values.density, elevation = levels},
    }
end

function ThemeTokens:apply()
    local values = self.values
    self.serial = self.serial + 1
    local definition = self:makeDefinition()
    local base = values.look == 'light' and 'light' or 'dark'
    if values.look == 'contrast' then
        base = 'darkHighContrast'
    end
    ui.addTheme(definition, {base = base, owner = self})
    ui.setForcedColors(values.look == 'forced' and ThemeTokens.forcedColors or 'system')
    ui.setTheme(definition.name, {transition = values.animated and {duration = 'motion.medium', easing = 'motion.emphasized'} or 'none'})
    self:set('file', {text = StylePlayground.describe(definition, '')})
    self:status(string.format('The theme "' .. definition.name .. '" starts from "%s" with the %s palette, a %s density and the %s elevation.', base, values.palette, values.density, values.elevation))
end

return ThemeTokens
