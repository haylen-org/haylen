-- One node in another look: a style that replaces colors, metrics, fonts and surfaces for a subtree, styles that nest, subtrees drawn with other themes in every state, and the mouse cursor of each node.
local haylen = require('haylen')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

local ThemeOverrides = haylen.class('ThemeOverrides', Test)

ThemeOverrides.code = [[
ui.row{style = {colors = {accent = '#FF2E9E62', accentHover = '#FF3DBE7A'}, metrics = {controlRadius = 36}}, ui.button{text = 'Styled', variant = 'primary'}}
ui.column{style = {fonts = {button = {size = 29, bold = true}}}, ui.row{style = {metrics = {controlHeight = 56}}, ui.button{text = 'Short and bold'}}}
ui.button{text = 'Painted', style = {surfaces = {button = {image = 'interface/themes/fantasy/atlas.png', source = {0, 392, 360, 120}, slice = {44, 56, 40, 56}, scale = 0.6}}}}
ui.card{theme = 'light', ui.button{text = 'Button'}}
ui.button{text = 'Resize', cursor = 'resizeHorizontal'}]]

ThemeOverrides.accents = {
    {id = 'green', text = 'Green', accent = '#FF2E9E62', hover = '#FF3DBE7A', strong = '#FF23804E'},
    {id = 'coral', text = 'Coral', accent = '#FFE0604A', hover = '#FFF07A64', strong = '#FFB84A38'},
    {id = 'violet', text = 'Violet', accent = '#FF8A5CE0', hover = '#FFA27AF0', strong = '#FF6E44C0'},
}
ThemeOverrides.cursors = {'pointingHand', 'iBeam', 'crosshair', 'resizeHorizontal', 'resizeAll', 'notAllowed'}
-- The short names the cursor buttons show.
ThemeOverrides.cursorNames = {pointingHand = 'Hand', iBeam = 'Text', crosshair = 'Crosshair', resizeHorizontal = 'Resize', resizeAll = 'Move', notAllowed = 'Blocked'}
-- The primary button of the fantasy atlas, which the painted button takes in place of the surfaces of its theme.
ThemeOverrides.painted = {image = 'interface/themes/fantasy/atlas.png', source = {0, 392, 360, 120}, slice = {44, 56, 40, 56}, scale = 0.6, filter = 'linear'}
ThemeOverrides.paintedHover = {image = 'interface/themes/fantasy/atlas.png', source = {0, 392, 360, 120}, slice = {44, 56, 40, 56}, scale = 0.6, filter = 'linear', tint = '#FFE4EEFF'}
ThemeOverrides.paintedPressed = {image = 'interface/themes/fantasy/atlas.png', source = {364, 392, 360, 120}, slice = {44, 56, 40, 56}, scale = 0.6, filter = 'linear'}

function ThemeOverrides:init(entry)
    ThemeOverrides.super.init(self, entry)
    self.radius = 36
    self.accent = ThemeOverrides.accents[1]
end

function ThemeOverrides:enter()
    ui.loadTheme('interface/themes/fantasy/theme.json', {owner = self})
    self:frame{
        hint = 'The radius slider and the accent control restyle the first group at once, while the buttons around it keep the theme. Hover the cursor buttons with a mouse to see their shapes.',
        code = ThemeOverrides.code,
        focus = 'radius',
        content = {self:columns()},
    }
    self:apply()
end

-- Three columns that fit the region: the styled row, the nested styles with the painted surfaces and the cursors, and the subtrees in other themes.
function ThemeOverrides:columns()
    local accents = {}
    for index, accent in ipairs(ThemeOverrides.accents) do
        accents[index] = {id = accent.id, text = accent.text}
    end
    local cursors = {}
    for index, name in ipairs(ThemeOverrides.cursors) do
        cursors[index] = ui.button{text = ThemeOverrides.cursorNames[name], cursor = name, grow = 1}
    end
    return layout.columns{
        layout.section('A style on a row', {grow = 1, align = 'stretch',
            ui.formField{label = 'Corner radius', ui.slider{id = 'radius', value = self.radius, min = 0, max = 40, step = 2, showValue = true, decimals = 0, onChange = function(event)
                self.radius = event.value
                self:apply()
            end}},
            ui.formField{label = 'Accent', ui.segmentedControl{id = 'accent', items = accents, selected = self.accent.id, onChange = function(event)
                for _, accent in ipairs(ThemeOverrides.accents) do
                    if accent.id == event.selected then
                        self.accent = accent
                    end
                end
                self:apply()
            end}},
            ui.row{wrap = true, gap = 12, ui.label{text = 'Theme', width = layout.grown(90), color = 'textMuted'}, ui.button{text = 'Default'}, ui.button{text = 'Primary', variant = 'primary'}},
            ui.row{id = 'styled', gap = 12, wrap = true, lineGap = 12,
                ui.label{text = 'Style', width = layout.grown(90), color = 'textMuted'},
                ui.button{text = 'Default'},
                ui.button{text = 'Primary', variant = 'primary'},
                ui.toggle{text = 'On', checked = true},
                ui.checkbox{text = 'Checked', checked = true},
                ui.button{text = 'Disabled', enabled = false},
            },
        }),
        ui.column{grow = 1, gap = 24, align = 'stretch',
            layout.section('Styles that nest, and surfaces', {
                ui.column{gap = 12, style = {fonts = {button = {size = 29, bold = true}}, metrics = {controlHeight = 80}},
                    ui.row{gap = 12, ui.button{text = 'Large and bold'}, ui.progress{value = 0.6, grow = 1, tone = 'success'}},
                    ui.row{wrap = true, gap = 12, style = {colors = {success = '#FFF2B23A'}, metrics = {controlHeight = 56, progressHeight = 24}},
                        ui.button{text = 'Short and bold'},
                        ui.progress{value = 0.6, grow = 1, tone = 'success'},
                    },
                },
                ui.row{wrap = true, gap = 12,
                    ui.button{text = 'Painted', style = {surfaces = {button = ThemeOverrides.painted, buttonHover = ThemeOverrides.paintedHover, buttonPressed = ThemeOverrides.paintedPressed}}},
                    ui.card{theme = 'fantasy', grow = 1, padding = {12, 16}, style = {surfaces = {card = false}}, ui.label{text = 'Fantasy with a flat card'}},
                },
            }),
            layout.section('The cursor of each node', {grow = 1, ui.grid{columns = 3, gap = 12, children = cursors}}),
        },
        ui.column{grow = 1, gap = 24, align = 'stretch',
            layout.section('A subtree in the light theme', {grow = 1, self:sampler('light')}),
            layout.section('A subtree in the fantasy theme', {grow = 1, self:sampler('fantasy')}),
        },
    }
end

-- A card in another theme with controls in their normal, selected and disabled states.
function ThemeOverrides:sampler(theme)
    return ui.card{theme = theme, gap = 12, padding = 20,
        ui.row{wrap = true, gap = 12, ui.button{text = 'Button'}, ui.button{text = 'Primary', variant = 'primary'}, ui.button{text = 'Off', enabled = false}, ui.chip{text = 'Chip', selected = true}, ui.badge{text = '7', tone = 'danger', solid = true}},
        ui.row{wrap = true, gap = 24, ui.checkbox{text = 'Check', checked = true}, ui.toggle{text = 'Toggle', checked = true}, ui.toggle{text = 'Off', enabled = false}},
    }
end

-- Applies the radius and the accent to the styled row and reports them.
function ThemeOverrides:apply()
    local accent = self.accent
    local colors = {accent = accent.accent, accentHover = accent.hover, accentStrong = accent.strong}
    self:set('styled', {style = {
        colors = colors,
        metrics = {controlRadius = self.radius, checkRadius = math.min(self.radius, 20), toggleHeight = 44},
    }})
    -- The control that picks the accent shows it too.
    self:set('accent', {style = {colors = colors}})
    self:set('status', {text = string.format('The style rounds the corners of the row by %d units and paints its accent %s.', self.radius, accent.text:lower())})
end

return ThemeOverrides
