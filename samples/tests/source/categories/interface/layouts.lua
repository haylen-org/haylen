-- Every way a container places its children: justify and alignItems, growing within size bounds, margins and padding, rows and columns that wrap with their lines capped and aligned, grids that fit their columns to the width, stacks and the aspect ratio, with a width you change.
local haylen = require('haylen')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

local Layouts = haylen.class('Layouts', Test)

Layouts.code = [[
ui.row{justify = 'spaceBetween', alignItems = 'center', padding = {12, 24}, gap = 8, children = boxes}
ui.card{grow = 1, minWidth = 160, maxWidth = 220, margin = {0, 40}}
ui.row{wrap = true, gap = 8, lineGap = 12, children = tags}
ui.column{wrap = true, height = 150, maxItemsPerLine = 3, alignLines = 'center', children = blocks}
ui.grid{minColumnWidth = 160, gap = 8, alignItems = 'stretch', children = cells}
ui.card{aspectRatio = 16 / 9, height = 100}]]

Layouts.justify = {'start', 'center', 'end', 'spaceBetween', 'spaceAround', 'spaceEvenly'}
Layouts.align = {'start', 'center', 'end', 'stretch'}
Layouts.lines = {'start', 'center', 'end', 'spaceBetween', 'spaceAround', 'stretch'}
-- The names the steppers show for the values of "justify" and "alignItems".
Layouts.names = {start = 'Start', center = 'Center', ['end'] = 'End', spaceBetween = 'Space between', spaceAround = 'Space around', spaceEvenly = 'Space evenly', stretch = 'Stretch'}
-- The captions of some cells of the grid, which make them taller, so the stretch shows on the cells beside them.
Layouts.captions = {[2] = 'Two lines', [4] = 'Three\nlines', [9] = 'Two lines'}
Layouts.tags = {'Wood', 'Stone', 'Rope', 'Iron ore', 'Fish', 'Coconut', 'Sail cloth', 'Gold', 'Clay', 'Shells', 'Torch', 'Map piece'}

function Layouts:init(entry)
    Layouts.super.init(self, entry)
    self.share = 0.85
    self.chosenJustify = Layouts.justify[4]
    self.chosenAlign = Layouts.align[2]
    self.chosenLines = Layouts.lines[2]
end

-- A box that shows where a node lands, with its name in its middle.
function Layouts.box(text, properties)
    local node = properties or {}
    node.padding = node.padding or 8
    node.justify = 'center'
    node[1] = ui.label{text = text, font = 'caption', textAlign = 'center', align = 'stretch'}
    return ui.card(node)
end

function Layouts.choices(names)
    local items = {}
    for index, name in ipairs(names) do
        items[index] = {id = name, text = Layouts.names[name]}
    end
    return items
end

function Layouts:enter()
    self:frame{
        hint = 'Change the width of the examples with the slider, the justify and alignItems of the first row and the alignLines of the wrapping column with the steppers. Every row, column, grid and stack follows at once.',
        code = Layouts.code,
        focus = 'width',
        content = {self:columns()},
    }
end

function Layouts:columns()
    local tags = {}
    for index, name in ipairs(Layouts.tags) do
        tags[index] = ui.chip{text = name, selected = index % 4 == 0}
    end
    local blocks = {}
    for index = 1, 7 do
        blocks[index] = Layouts.box('Item ' .. index, {width = layout.grown(90), height = layout.grown(36)})
    end
    local cells = {}
    for index = 1, 9 do
        local caption = Layouts.captions[index]
        cells[index] = Layouts.box(caption and 'Cell ' .. index .. '\n' .. caption or 'Cell ' .. index)
    end
    return layout.columns{
        ui.column{grow = 1, gap = 24,
            layout.section('Width, "justify" and "alignItems"', {
                ui.slider{id = 'width', accessibilityLabel = 'Width of the region', value = self.share, min = 0.3, max = 1, step = 0.05, showValue = true, align = 'stretch', onChange = function(event)
                    self.share = event.value
                    self:apply()
                end},
                ui.column{gap = 12, align = 'stretch',
                    ui.formField{label = 'Justify', ui.stepper{id = 'justify', items = Layouts.choices(Layouts.justify), selected = self.chosenJustify, onChange = function(event)
                        self.chosenJustify = event.selected
                        self:apply()
                    end}},
                    ui.formField{label = 'Align items', ui.stepper{id = 'align', items = Layouts.choices(Layouts.align), selected = self.chosenAlign, onChange = function(event)
                        self.chosenAlign = event.selected
                        self:apply()
                    end}},
                },
                ui.row{id = 'line', height = layout.grown(120), gap = 8, padding = 8, Layouts.box('Short', {width = layout.grown(110), height = layout.grown(44)}), Layouts.box('Tall', {width = layout.grown(110), height = layout.grown(100)}), Layouts.box('Own end', {width = layout.grown(110), height = layout.grown(44), align = 'end'})},
            }),
            layout.section('Growing within "minWidth" and "maxWidth"', {grow = 1,
                ui.row{id = 'fill', gap = 8, Layouts.box('At most 220', {grow = 1, maxWidth = 220}), Layouts.box('At least 160', {grow = 1, minWidth = 160}), Layouts.box('Grows twice', {grow = 2})},
            }),
        },
        ui.column{grow = 1, gap = 24,
            layout.section('Margins and padding', {
                ui.row{id = 'spaced', gap = 0, padding = {12, 24}, Layouts.box('Margin 0'), Layouts.box('Margin 24', {margin = 24}), Layouts.box('Margin 0, 40', {margin = {0, 40}})},
            }),
            layout.section('A row with "wrap"', {grow = 1, ui.row{id = 'tags', wrap = true, gap = 8, lineGap = 12, children = tags}}),
            layout.section('A column with "wrap", "maxItemsPerLine" and "alignLines"', {
                ui.formField{label = 'Align lines', ui.stepper{id = 'lines', items = Layouts.choices(Layouts.lines), selected = self.chosenLines, onChange = function(event)
                    self.chosenLines = event.selected
                    self:apply()
                end}},
                ui.column{id = 'stacked', wrap = true, height = layout.grown(150), gap = 8, lineGap = 12, maxItemsPerLine = 3, alignLines = self.chosenLines, children = blocks},
            }),
        },
        ui.column{grow = 1, gap = 24,
            layout.section('A grid with "minColumnWidth" of 160', {ui.grid{id = 'cells', minColumnWidth = 160, gap = 8, alignItems = 'stretch', children = cells}}),
            layout.section('A stack and "aspectRatio"', {grow = 1,
                ui.row{id = 'shapes', wrap = true, gap = 12, align = 'start',
                    ui.stack{width = layout.grown(180), height = layout.grown(130), alignItems = 'center',
                        Layouts.box('Stretched', {align = 'stretch'}),
                        Layouts.box('Center', {width = 90}),
                        Layouts.box('End', {align = 'end', width = 64}),
                    },
                    Layouts.box('16 by 9', {aspectRatio = 16 / 9, height = layout.grown(100)}),
                    Layouts.box('Square', {aspectRatio = 1, height = layout.grown(100)}),
                },
            }),
        },
    }
end

-- The examples take a share of the width of the cards, which the slider sets, and follow the cards when the window changes.
function Layouts:update(dt)
    Layouts.super.update(self, dt)
    local slider = self.gui:bounds('width')
    if slider and slider.width ~= self.room then
        self.room = slider.width
        self:apply()
    end
end

-- Applies the width and the choices to the examples and reports what they are.
function Layouts:apply()
    if not self.room then
        return
    end
    local width = math.floor(self.room * self.share)
    self:set('line', {width = width, justify = self.chosenJustify, alignItems = self.chosenAlign})
    for _, id in ipairs({'fill', 'spaced', 'tags', 'cells'}) do
        self:set(id, {width = width})
    end
    self:set('stacked', {width = width, alignLines = self.chosenLines})
    self:set('status', {text = string.format('The examples are %d units wide, the first row has justify "%s" and alignItems "%s", and the wrapping column has alignLines "%s".', width, self.chosenJustify, self.chosenAlign, self.chosenLines)})
end

return Layouts
