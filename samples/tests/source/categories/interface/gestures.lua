-- How the GUIs share the pointer: the hit test of the display list names the node under the pointer, a node with "pointer" set to "none" lets it through, and the gesture arena of each press decides between a tap, a scroll in either axis of shelves inside a list, a long press that opens a menu, and a slider and touch controls that claim their finger, with the decisions of the last presses in a readout.
local haylen = require('haylen')
local input = require('haylen.input')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

local Gestures = haylen.class('Gestures', Test)

Gestures.code = [[
ui.scroll{ui.column{ui.scroll{axis = 'horizontal', ui.row{tiles}}, ui.slider{}, ui.touchStick{action = 'steer'}}}
ui.contextMenu{items = {{id = 'share', text = 'Share'}}, ui.button{text = 'Hold me'}}
ui.panel{pointer = 'none', ui.label{text = 'A decoration that lets the pointer through.'}}
local node = gui:hitTest(input.mousePosition())  -- The id and kind of the topmost node, or nil.
for _, decision in ipairs(ui.gestureDecisions()) do
    print(decision.device, decision.gesture or 'nothing', decision.reason, decision.id)
end]]

Gestures.actions = {actions = {
    {name = 'steer', type = 'vector', bindings = {'stick:right', 'virtualStick:steer'}},
    {name = 'boost', type = 'button', bindings = {'axis:rightTrigger+', 'virtual:boost'}},
}}

-- The decisions the readout shows, the newest first.
Gestures.shownDecisions = 6

function Gestures:enter()
    self:loadActions(Gestures.actions)
    self:frame{
        hint = 'Drag the list up and down and a shelf sideways, start a drag on a button and see the scroll win, flick the list and stop it with a finger, hold the card for its menu, and drag the slider or the stick in the list while it stays. Point at the panel over the button and tap it: the hit test and the tap reach the button under it.',
        code = Gestures.code,
        content = {self:columns()},
    }
end

-- The shelves of the list, each a strip of buttons that scrolls sideways inside the list that scrolls up and down.
Gestures.shelves = {'Recent', 'Favorites', 'Shared', 'Archived'}

function Gestures:columns()
    return layout.columns{
        ui.column{grow = 1, gap = 24, align = 'stretch',
            layout.section('Shelves, a menu, a slider and a stick in a list', {grow = 1,
                ui.scroll{id = 'list', grow = 1, height = layout.room(500), ui.column{gap = 16, align = 'stretch', children = self:listContent()}},
            }),
        },
        ui.column{grow = 1, gap = 24,
            layout.section('A node with "pointer" set to "none"', {
                ui.stack{height = layout.grown(130), align = 'stretch',
                    ui.button{id = 'under', text = 'The button under the panel', align = 'center', onClick = function()
                        self:status('The button under the panel took the tap through it.')
                    end},
                    ui.panel{id = 'glass', pointer = 'none', align = 'stretch', height = layout.grown(130), style = {background = '#2E8FB0FF', border = {width = 1, color = '#668FB0FF'}},
                        ui.label{text = 'Pointer passes through', font = 'caption'},
                    },
                },
            }),
            layout.section('Touch controls that claim their finger', {
                ui.row{wrap = true, gap = 32, alignItems = 'center',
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

-- The content of the list: a shelf of buttons for each name, a card that opens a menu after a long press, a slider and a touch stick, which each keep their finger while the list around them scrolls under every other drag.
function Gestures:listContent()
    local content = {}
    for shelf, name in ipairs(Gestures.shelves) do
        local tiles = {}
        for index = 1, 10 do
            local text = name .. ' ' .. index
            tiles[index] = ui.button{id = 'tile-' .. shelf .. '-' .. index, text = text, width = layout.grown(180), height = layout.grown(80), onClick = function()
                self:status(text .. ' took a tap.')
            end}
        end
        content[#content + 1] = ui.label{text = name, font = 'heading'}
        content[#content + 1] = ui.scroll{id = 'shelf-' .. shelf, axis = 'horizontal', align = 'stretch', height = layout.grown(90), ui.row{gap = 12, children = tiles}}
    end
    content[#content + 1] = ui.contextMenu{id = 'menu', items = {{id = 'rename', text = 'Rename'}, {id = 'share', text = 'Share'}, {id = 'delete', text = 'Delete'}}, onSelect = function(event)
        self:status('The menu that the long press opened picked "' .. event.item .. '".')
    end,
        ui.button{id = 'held', text = 'Hold this card for its menu', align = 'stretch', height = layout.grown(80)},
    }
    content[#content + 1] = ui.formField{label = 'A slider that keeps its finger', ui.slider{id = 'volume', value = 0.5, onChange = function(event)
        self:status(string.format('The slider moved to %.2f while the list stayed.', event.value))
    end}}
    content[#content + 1] = ui.row{gap = 24, alignItems = 'center',
        ui.touchStick{id = 'listStick', action = 'steer', radius = 60},
        ui.label{text = 'A stick in the list claims its finger, so the list never scrolls under it.', grow = 1},
    }
    return content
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
