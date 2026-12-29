-- The built-in dark and light themes and the fantasy theme of the tests, whose nine-slice surfaces cut one painted atlas into panels, buttons, fields, tracks, tabs, chips and slots.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

local Themes = haylen.class('Themes', Test)

Themes.code = [[
ui.loadTheme('interface/themes/fantasy/theme.json')  -- Adds the theme "fantasy", which starts from "dark".
ui.setTheme('fantasy')  -- Every GUI restyles at once.
local height, body = ui.themeMetric('controlHeight'), ui.themeFont('body')
local painted = ui.themeSurface('button') ~= nil]]

Themes.names = {'dark', 'light', 'fantasy'}
Themes.backgrounds = {dark = '#FF101418', light = '#FFDDE2EC', fantasy = '#FF262A45'}

function Themes:enter()
    ui.loadTheme('interface/themes/fantasy/theme.json', {owner = self})
    self:frame{
        hint = 'Switch the theme with the segmented control, or with left and right while it has the focus. Every GUI restyles at once, the frame of the test included, and leaving the test goes back to the dark theme.',
        code = Themes.code,
        focus = 'theme',
        content = self:nodes(),
    }
    self:describe()
end

function Themes:exit()
    ui.setTheme('dark')
    Themes.super.exit(self)
end

function Themes:describe()
    local body = ui.themeFont('body')
    local surface = ui.themeSurface('button')
    self:set('status', {text = string.format('The %s theme draws its buttons %s, %.0f units tall, and its body text in the font "%s" at %.0f.', ui.theme(), surface and 'from a nine-slice' or 'with flat colors', ui.themeMetric('controlHeight'), body.font, body.size)})
end

function Themes:nodes()
    local themes = {}
    for index, name in ipairs(Themes.names) do
        themes[index] = {id = name, text = name:sub(1, 1):upper() .. name:sub(2)}
    end
    local slots = {{id = 'a', accessibilityLabel = 'Sword', image = 'interface/icons/sword.png'}, {id = 'b', accessibilityLabel = 'Apple', image = 'interface/icons/apple.png', count = 3}, {id = 'c', accessibilityLabel = 'Empty slot'}, {id = 'd', accessibilityLabel = 'Gem', image = 'interface/themes/fantasy/icons/gem.png'}}
    return {
        ui.row{wrap = true, gap = 24, ui.label{text = 'Theme', font = 'heading'}, ui.segmentedControl{id = 'theme', accessibilityLabel = 'Theme', width = 720, items = themes, selected = ui.theme(), onChange = function(event)
            ui.setTheme(event.selected)
            self:describe()
        end}},
        layout.columns{
            ui.panel{grow = 1, gap = 16, align = 'stretch',
                ui.pageHeader{title = 'Harbor', caption = 'A banner header', banner = true},
                ui.row{wrap = true, gap = 12, ui.button{text = 'Default'}, ui.button{text = 'Primary', variant = 'primary'}, ui.button{text = 'Delete', variant = 'destructive'}},
                ui.row{wrap = true, gap = 24, ui.checkbox{text = 'Check', checked = true}, ui.checkbox{text = 'Box'}},
                ui.toggle{text = 'Toggle', checked = true},
                ui.row{wrap = true, gap = 12, ui.chip{text = 'Chip', selected = true}, ui.chip{text = 'Another'}, ui.badge{text = 'Badge', tone = 'accent'}, ui.badge{text = '3', tone = 'danger', solid = true}},
            },
            ui.card{grow = 1, gap = 16, align = 'stretch',
                ui.textField{placeholder = 'A text field'},
                ui.combo{accessibilityLabel = 'A combo', items = {{id = 'one', text = 'A combo'}, {id = 'two', text = 'Second item'}}, selected = 'one'},
                ui.slider{value = 0.6, accessibilityLabel = 'A slider', showValue = true},
                ui.progress{value = 0.7, tone = 'success', text = 'Health'},
                ui.stepper{accessibilityLabel = 'A stepper', items = {{id = 'easy', text = 'Easy'}, {id = 'hard', text = 'Hard'}}, selected = 'easy'},
            },
            ui.card{grow = 1, gap = 16, align = 'stretch',
                ui.tabs{items = {{id = 'bag', text = 'Bag'}, {id = 'map', text = 'Map'}}, selected = 'bag',
                    ui.slotGrid{columns = 4, slotSize = 80, slots = slots, selected = 'a'},
                    ui.label{text = 'The map tab'},
                },
                ui.segmentedControl{accessibilityLabel = 'Time of day', items = {{id = 'day', text = 'Day'}, {id = 'night', text = 'Night'}}, selected = 'day'},
                ui.row{wrap = true, gap = 12,
                    ui.button{text = 'Alert', onClick = function() ui.presentAlert{title = 'Set sail?', message = 'Alerts take the dialog surface of the theme.', actions = {{id = 'stay', text = 'Stay', role = 'cancel'}, {id = 'sail', text = 'Sail'}}, owner = self} end},
                    ui.button{text = 'Toast', onClick = function() ui.showMessage{text = 'A toast on its own surface', tone = 'success', owner = self} end},
                    ui.button{text = 'Tooltip', tooltip = 'Tooltips take the tooltip surface'},
                },
            },
        },
    }
end

-- The screen behind the GUIs takes the background of the theme.
function Themes:render()
    graphics2d.beginScreen()
    graphics2d.drawRect(viewport.visibleRect(), Themes.backgrounds[ui.theme()])
end

return Themes
