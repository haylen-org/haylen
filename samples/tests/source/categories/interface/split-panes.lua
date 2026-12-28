-- Split panes: three panes whose grip handles the mouse, a finger, the arrow keys and the directional pad move, and a list and its detail whose splitter collapses on a narrow width, where the navigation moves the open message onto the list.
local haylen = require('haylen')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

local SplitPanes = haylen.class('SplitPanes', Test)

SplitPanes.code = [[
ui.splitter{sizes = {1, 2, 1}, minSizes = {140, 200, 140}, handle = 'grip',
    onResize = function(event) settings.panes = event.sizes end, files, editor, preview}
ui.splitter{collapse = 640, onCollapse = function(event) split.collapsed = event.collapsed end,
    ui.column{id = 'list'}, ui.column{id = 'detail'}}
split = ui.newNavigationSplit{primary = {gui = gui, id = 'list'}, detail = {gui = gui, id = 'detail'}, root = Inbox()}]]

SplitPanes.messages = {
    {id = 'tide', text = 'The tide table', caption = 'High water at noon'},
    {id = 'boat', text = 'The new boat', caption = 'Ready by Friday'},
    {id = 'map', text = 'A map of the cove', caption = 'Two caves to the north'},
}

-- The width of the list and its detail while the switch narrows them, below the collapse width of their splitter.
SplitPanes.narrowWidth = 480

-- The width of the design, which the region never reaches, so the list and its detail fill the card while the switch is off.
SplitPanes.wideWidth = 1920

-- The collapse width of the splitter of the list and its detail.
SplitPanes.collapseWidth = 640

-- The detail of one message, which shows beside the list or on top of it.
local Message = haylen.class('Message', ui.Screen)

function Message:init(message)
    self.message = message
end

function Message:build()
    return ui.column{gap = 8, padding = 16,
        ui.label{text = self.message.text, font = 'heading'},
        ui.label{text = self.message.caption .. '.', color = 'textMuted'},
    }
end

-- The detail area while no message is open.
local Pick = haylen.class('Pick', ui.Screen)

function Pick:build()
    return ui.column{padding = 16, ui.label{text = 'Pick a message.', color = 'textMuted'}}
end

-- The list of messages, which opens each one in the detail.
local Inbox = haylen.class('Inbox', ui.Screen)

function Inbox:init(test)
    self.test = test
end

function Inbox:build()
    return ui.column{gap = 8, padding = 16, onCancel = function() self.test:cancel() end,
        ui.label{text = 'Inbox', font = 'heading'},
        ui.list{id = 'messages', items = SplitPanes.messages, onSelect = function(event)
            for _, message in ipairs(SplitPanes.messages) do
                if message.id == event.item then
                    self.test.split:showDetail(Message(message))
                end
            end
        end},
    }
end

function SplitPanes:enter()
    self:frame{
        hint = 'Drag the grips between the panes with the mouse or a finger. The arrow keys and the directional pad move the grip with the focus, and the other arrows pick the next grip. Narrow the list and its detail to see them collapse into one stack.',
        code = SplitPanes.code,
        content = {self:panes()},
    }
    self.gui.sharedFocus = true
    self.split = ui.newNavigationSplit{primary = {gui = self.gui, id = 'list'}, detail = {gui = self.gui, id = 'detail'}, root = Inbox(self), placeholder = function() return Pick() end, owner = self}
end

function SplitPanes:panes()
    return ui.column{gap = 24, align = 'stretch',
        layout.section('Three panes', {
            ui.splitter{id = 'three', height = layout.grown(220), sizes = {1, 2, 1}, minSizes = {140, 200, 140}, handle = 'grip', onResize = function(event)
                local shares = {}
                for index, size in ipairs(event.sizes) do
                    shares[index] = string.format('%d%%', math.floor(size * 100 + 0.5))
                end
                self:status('The panes take ' .. table.concat(shares, ', ') .. ' of the splitter.')
            end,
                ui.column{gap = 8, padding = 12, ui.label{text = 'Files', font = 'button'}, ui.label{text = 'main.lua', color = 'textMuted'}, ui.label{text = 'island.lua', color = 'textMuted'}},
                ui.column{gap = 8, padding = 12, ui.label{text = 'Editor', font = 'button'}, ui.label{text = 'Each pane keeps its minimum size while the grips move.', color = 'textMuted'}},
                ui.column{gap = 8, padding = 12, ui.label{text = 'Preview', font = 'button'}, ui.label{text = 'The release reports the share of every pane.', color = 'textMuted'}},
            },
        }),
        layout.section('A list and its detail', {
            ui.row{gap = 12, alignItems = 'center',
                ui.toggle{id = 'narrow', text = 'Narrow', onChange = function(event) self:setNarrow(event.checked) end},
                ui.label{id = 'shape', text = 'Side by side', color = 'textMuted'},
            },
            ui.splitter{id = 'mail', height = layout.grown(240), maxWidth = SplitPanes.wideWidth, sizes = {2, 3}, collapse = SplitPanes.collapseWidth, onCollapse = function(event)
                self.split.collapsed = event.collapsed
                self:set('shape', {text = event.collapsed and 'One stack' or 'Side by side'})
                self:status(event.collapsed and 'The splitter collapsed, and the open message moved onto the list.' or 'The splitter expanded, and the open message moved back to the detail.')
            end,
                ui.column{id = 'list', align = 'stretch'},
                ui.column{id = 'detail', align = 'stretch'},
            },
        }),
    }
end

-- A narrow splitter is less wide than its collapse width, so it shows the list alone with the open message on top of it.
function SplitPanes:setNarrow(narrow)
    self:set('mail', {maxWidth = narrow and SplitPanes.narrowWidth or SplitPanes.wideWidth})
end

return SplitPanes
