-- How the GUIs share the pointer: the hit test of the display list names the node under the pointer, a node with "pointer" set to "none" lets it through, and the gesture arena of each press decides between a tap, a scroll in either axis and a touch control that claims its finger, with the decisions of the last presses in a readout.
local haylen = require('haylen')
local input = require('haylen.input')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

local Gestures = haylen.class('Gestures', Test)

Gestures.code = [[
ui.panel{pointer = 'none', ui.label{text = 'A decoration that lets the pointer through.'}}
local node = gui:hitTest(input.mousePosition())  -- The id and kind of the topmost node, or nil.
for _, decision in ipairs(ui.gestureDecisions()) do
    print(decision.device, decision.gesture or 'nothing', decision.reason, decision.id)
end]]

Gestures.actions = {actions = {
    {name = 'steer', type = 'vector', bindings = {'virtualStick:steer'}},
    {name = 'boost', type = 'button', bindings = {'virtual:boost'}},
}}

-- The decisions the readout shows, the newest first.
Gestures.shownDecisions = 6

function Gestures:init(entry)
    Gestures.super.init(self, entry)
    self.presses = 0
end

function Gestures:enter()
    self:loadActions(Gestures.actions)
    self:frame{
        hint = 'Tap a row, drag the list up and down or the strip sideways, start a drag on a button and see the scroll win, flick the list and stop it with a finger, and hold the stick while another finger taps a row. Point at the panel over the button and tap it: the hit test and the tap reach the button under it.',
        code = Gestures.code,
        content = {self:columns()},
    }
end

function Gestures:columns()
    local rows = {}
    for index = 1, 30 do
        rows[index] = ui.button{id = 'row-' .. index, text = 'Row ' .. index, align = 'stretch', onClick = function()
            self.presses = self.presses + 1
            self:status('Row ' .. index .. ' took a tap, the press number ' .. self.presses .. '.')
        end}
    end
    local tiles = {}
    for index = 1, 16 do
        tiles[index] = ui.button{id = 'tile-' .. index, text = 'Tile ' .. index, width = 150, height = 90}
    end
    return layout.columns{
        ui.column{grow = 1, gap = 24, align = 'stretch',
            layout.section('A list that scrolls under taps', {grow = 1,
                ui.scroll{id = 'list', grow = 1, height = 0, ui.column{gap = 8, children = rows}},
            }),
        },
        ui.column{grow = 1, gap = 24,
            layout.section('A strip that scrolls sideways', {
                ui.scroll{id = 'strip', axis = 'horizontal', align = 'stretch', height = 100, ui.row{gap = 12, children = tiles}},
            }),
            layout.section('A node with "pointer" set to "none"', {
                ui.stack{height = 130, align = 'stretch',
                    ui.button{id = 'under', text = 'The button under the panel', align = 'center', onClick = function()
                        self:status('The button under the panel took the tap through it.')
                    end},
                    ui.panel{id = 'glass', pointer = 'none', align = 'stretch', height = 130, style = {background = '#2E8FB0FF', border = {width = 1, color = '#668FB0FF'}},
                        ui.label{text = 'Pointer passes through', font = 'caption'},
                    },
                },
            }),
            layout.section('Touch controls that claim their finger', {
                ui.row{gap = 32, alignItems = 'center',
                    ui.touchStick{id = 'stick', action = 'steer', radius = 80},
                    ui.touchButton{id = 'boost', action = 'boost', size = 110, accessibilityLabel = 'Boost'},
                },
            }),
        },
        ui.column{grow = 1, gap = 24,
            layout.section('The node under the pointer', {
                ui.label{id = 'hit', text = '', wrap = false, minScale = 0.6},
            }),
            layout.section('The last decisions of the arena', {grow = 1,
                ui.column{id = 'decisions', gap = 8, width = 380, overflow = 'clip',
                    ui.label{id = 'decision-1', text = 'No pointer went down yet.', wrap = false, minScale = 0.6},
                    ui.label{id = 'decision-2', text = '', wrap = false, minScale = 0.6},
                    ui.label{id = 'decision-3', text = '', wrap = false, minScale = 0.6},
                    ui.label{id = 'decision-4', text = '', wrap = false, minScale = 0.6},
                    ui.label{id = 'decision-5', text = '', wrap = false, minScale = 0.6},
                    ui.label{id = 'decision-6', text = '', wrap = false, minScale = 0.6},
                },
            }),
        },
    }
end

function Gestures:update(dt)
    Gestures.super.update(self, dt)
    if not self.gui then
        return
    end
    self:showHit()
    self:showDecisions()
end

-- Names the topmost node under the mouse or the last finger, as the GUI drew it in its last frame.
function Gestures:showHit()
    local node = self.gui:hitTest(input.mousePosition())
    if not node then
        self:set('hit', {text = 'Nothing takes the pointer here.'})
        return
    end
    self:set('hit', {text = 'Over "' .. (node.id ~= '' and node.id or 'a node without an id') .. '", a ' .. node.kind .. '.'})
end

function Gestures:showDecisions()
    local decisions = ui.gestureDecisions()
    if #decisions == 0 then
        return
    end
    for line = 1, Gestures.shownDecisions do
        local decision = decisions[#decisions - line + 1]
        self:set('decision-' .. line, {text = decision and Gestures.describe(decision) or ''})
    end
end

-- One line for a decision, such as "Touch 1: scrollVertical of list (slop)".
function Gestures.describe(decision)
    local device = decision.device:sub(1, 1):upper() .. decision.device:sub(2)
    local winner = decision.gesture and (decision.gesture .. (decision.id and (' of ' .. decision.id) or '')) or 'Nothing'
    return string.format('%s %d: %s (%s)', device, decision.pointer, winner, decision.reason)
end

return Gestures
