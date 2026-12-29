-- How rows, columns, grids, stacks, scrolls, cards, panels, spacers, dividers, tabs, form fields and splitters lay out their children.
local haylen = require('haylen')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

local Containers = haylen.class('Containers', Test)

Containers.code = [[
ui.row{gap = 16, ui.label{text = 'Start'}, ui.spacer{grow = 1}, ui.label{text = 'End'}}
ui.grid{columns = 4, gap = 12, children = cells}
ui.scroll{id = 'log', height = 260, ui.column{gap = 6, children = lines}}
gui:command('log', 'scrollTo', {node = 'day-25', align = 'center'})
ui.tabs{items = {{id = 'quests', text = 'Quests'}, {id = 'map', text = 'Map'}}, selected = 'quests', questsPage, mapPage}
ui.splitter{height = 200, sizes = {0.4, 0.6}, onResize = function(event) log.info(event.sizes[1]) end, list, details}]]

function Containers.cells()
    local list = {}
    for index = 1, 8 do
        list[index] = ui.panel{padding = 12, ui.label{text = tostring(index), font = 'heading', textAlign = 'center', align = 'stretch'}}
    end
    return list
end

function Containers.logLines()
    local list = {}
    for index = 1, 30 do
        local full = index % 7 == 0
        list[index] = ui.label{id = 'day-' .. index, text = string.format(full and 'Day %d: full moon, the tide rose %d cm' or 'Day %d: the tide rose %d cm', index, 20 + (index * 37) % 90), color = full and 'accentText' or 'text'}
    end
    return list
end

function Containers:enter()
    self:frame{
        hint = 'Scroll the log with the wheel or a finger, or with its buttons to day 25 and back to the top, pick tabs, type a name of at least three letters and drag the splitter handle. The arrow keys and the directional pad move between the controls.',
        code = Containers.code,
        focus = 'grow-one',
        content = {self:columns()},
    }
end

-- Four columns that fit the region: rows and the grid, the stack and the tabs, the scroll and a panel, and the form field and the splitter.
function Containers:columns()
    return layout.columns{
        ui.column{grow = 1, gap = 24,
            layout.section('Rows, spacers and dividers', {
                ui.row{ui.label{text = 'Start'}, ui.spacer{grow = 1}, ui.label{text = 'End'}},
                ui.divider{},
                ui.row{wrap = true, gap = 16, ui.label{text = 'Wood 12'}, ui.divider{vertical = true, height = 40, color = 'borderStrong'}, ui.label{text = 'Stone 4'}, ui.divider{vertical = true, height = 40}, ui.label{text = 'Rope 2'}},
                ui.row{wrap = true, gap = 12, ui.button{id = 'grow-one', text = 'Grow 1', grow = 1}, ui.button{text = 'Grow 2', grow = 2}},
            }),
            layout.section('Component "grid"', {ui.grid{columns = 4, gap = 12, children = Containers.cells()}}),
        },
        ui.column{grow = 1, gap = 24,
            layout.section('Component "stack"', {
                ui.stack{height = layout.grown(200),
                    ui.image{image = 'interface/images/landscape.png', fit = 'cover', align = 'stretch', radius = 12, tint = '#FFFFC8A0'},
                    ui.label{text = 'Over the picture', font = 'heading', anchor = 'bottomLeft', anchorTo = 'parent', margin = 16, color = 'onAccent', outline = '#B01E1B33', outlineWidth = 2},
                    ui.badge{text = 'Top right', tone = 'accent', solid = true, anchor = 'topRight', anchorTo = 'parent', margin = 12},
                },
            }),
            layout.section('Component "tabs"', {
                ui.tabs{id = 'journal', items = {{id = 'quests', text = 'Quests'}, {id = 'map', text = 'Map'}, {id = 'notes', text = 'Notes', enabled = false}}, selected = 'quests', onChange = function(event)
                    self:set('status', {text = 'The tabs picked "' .. event.selected .. '".'})
                end,
                    ui.label{text = 'Find the lighthouse before the third night.'},
                    ui.image{image = 'interface/images/landscape.png', height = 140, fit = 'contain'},
                    ui.label{text = 'Disabled tabs cannot be picked.'},
                },
            }),
        },
        ui.column{grow = 1, gap = 24,
            layout.section('Component "scroll"', {
                ui.scroll{id = 'log', height = layout.grown(250), ui.column{gap = 6, children = Containers.logLines()}},
                ui.row{wrap = true, gap = 12,
                    ui.button{text = 'Day 25', grow = 1, onClick = function(event) event.gui:command('log', 'scrollTo', {node = 'day-25', align = 'center'}) end},
                    ui.button{text = 'Top', grow = 1, onClick = function(event) event.gui:command('log', 'scrollTo', {offset = 0}) end},
                },
            }),
            ui.panel{gap = 8, ui.label{text = 'A panel', font = 'button'}, ui.label{text = 'Panels and cards keep the pointer from reaching the app behind them.', color = 'textMuted'}},
        },
        ui.column{grow = 1, gap = 24,
            layout.section('Component "formField"', {
                ui.formField{id = 'nameField', label = 'Captain', help = 'Shown on the leaderboard', required = true,
                    ui.textField{id = 'captain', placeholder = 'Your name', maxLength = 16, onChange = function(event)
                        event.gui:set('nameField', {error = #event.value < 3 and 'Use at least three letters' or ''})
                    end},
                },
            }),
            layout.section('Component "splitter"', {
                ui.splitter{id = 'split', height = layout.grown(200), sizes = {0.4, 0.6}, onResize = function(event)
                    self:set('status', {text = string.format('The list takes %d%% of the splitter.', math.floor(event.sizes[1] * 100 + 0.5))})
                end,
                    ui.list{items = {{id = 'north', text = 'North'}, {id = 'south', text = 'South'}, {id = 'east', text = 'East'}}},
                    ui.column{padding = {0, 12}, ui.label{text = 'The handle moves the share of each side.', color = 'textMuted'}},
                },
            }),
        },
    }
end

return Containers
