-- Long presses and double clicks: a button, the rows of a list, the slots of a grid and a map that lifts, each of which reports a press that rests on it and counts its quick clicks, with the last event of all of them on screen.
local haylen = require('haylen')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

local LongPress = haylen.class('LongPress', Test)

LongPress.code = [[
ui.button{text = 'Save', onLongPress = function(event) saveAs(event.x, event.y) end,  -- A long press is no click.
    onClick = function(event) if event.clicks == 2 then saveAndClose() else save() end end}
ui.list{items = files, onSelect = function(event) if event.clicks == 2 then open(event.item) end end,
    onLongPress = function(event) showOptions(event.item) end}]]

LongPress.files = {{id = 'map', text = 'Map'}, {id = 'letter', text = 'Letter'}, {id = 'route', text = 'Route'}, {id = 'cargo', text = 'Cargo'}}
LongPress.pockets = {{id = 'coin', icon = 'coin'}, {id = 'key', icon = 'key'}, {id = 'gem', icon = 'gem'}}
-- The words for the count of a click.
LongPress.counts = {'Click', 'Double click', 'Triple click'}

function LongPress:init(entry)
    LongPress.super.init(self, entry)
    self.totals = {longPress = 0, double = 0}
end

function LongPress:enter()
    self:frame{
        hint = 'Hold each thing with a finger or the mouse, or click it twice. With the keyboard, a gamepad or a remote, hold accept on what has the focus, or press the menu key. The card on the right shows the last event.',
        code = LongPress.code,
        focus = 'save',
        content = {layout.columns{
            ui.column{grow = 1, gap = 24, align = 'stretch',
                layout.section('A button', {
                    ui.button{id = 'save', text = 'Save', onClick = function(event) self:click(event, 'the button') end, onLongPress = function(event) self:rest(event, 'the button') end},
                }),
                layout.section('The rows of a list', {align = 'stretch',
                    ui.list{id = 'files', items = LongPress.files, onSelect = function(event) self:click(event, 'the row "' .. event.item .. '"') end, onLongPress = function(event) self:rest(event, 'the row "' .. event.item .. '"') end},
                }),
            },
            ui.column{grow = 1, gap = 24, align = 'stretch',
                layout.section('The slots of a grid', {
                    ui.slotGrid{id = 'pockets', columns = 3, slotSize = layout.grown(90), draggable = false, slots = self:slots(),
                        onSelect = function(event) self:click(event, 'the slot "' .. event.item .. '"') end, onLongPress = function(event) self:rest(event, 'the slot "' .. event.item .. '"') end},
                }),
                layout.section('A card that lifts', {
                    ui.card{id = 'chart', draggable = true, dragType = 'chart', padding = 20, gap = 8, alignItems = 'center', accessibilityLabel = 'Chart',
                        onPress = function(event) self:press(event, 'the card') end, onLongPress = function(event) self:rest(event, 'the card') end,
                        ui.icon{image = 'interface/icons/grip.svg', size = 32, color = 'textMuted'},
                        ui.label{text = 'Hold to lift, twice to open'},
                    },
                }),
            },
            layout.section('The last event', {grow = 1, align = 'stretch',
                ui.label{id = 'event', text = 'Nothing yet', font = 'heading'},
                ui.label{id = 'place', text = 'Hold or click one of the things.', color = 'textMuted'},
                ui.row{wrap = true, gap = 12,
                    ui.badge{id = 'rests', text = 'Long presses 0', tone = 'accent'},
                    ui.badge{id = 'doubles', text = 'Double clicks 0', tone = 'success'},
                },
            }),
        }},
    }
end

function LongPress:slots()
    local slots = {}
    for index, slot in ipairs(LongPress.pockets) do
        slots[index] = {id = slot.id, image = layout.icon(slot.icon), accessibilityLabel = slot.id}
    end
    return slots
end

function LongPress:click(event, thing)
    if event.clicks == 2 then
        self.totals.double = self.totals.double + 1
        self:set('doubles', {text = 'Double clicks ' .. self.totals.double})
    end
    self:set('event', {text = LongPress.counts[event.clicks] or (event.clicks .. ' quick clicks')})
    self:set('place', {text = 'On ' .. thing .. '.'})
end

-- A card reports no click, so its presses tell the second one of a double click.
function LongPress:press(event, thing)
    if event.clicks > 1 then
        self:click(event, thing)
    end
end

-- A long press of the keyboard, a gamepad, a remote or a screen reader names no device.
function LongPress:rest(event, thing)
    self.totals.longPress = self.totals.longPress + 1
    self:set('rests', {text = 'Long presses ' .. self.totals.longPress})
    self:set('event', {text = 'Long press'})
    self:set('place', {text = string.format('On %s at %.0f, %.0f, from %s.', thing, event.x, event.y, event.device or 'the focus')})
end

return LongPress
