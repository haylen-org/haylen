-- Combo boxes, menus and tooltips at every edge and corner of the test, and a field that opens the on-screen keyboard, so each popup shows that it stays inside the safe area above the keyboard, flips to the side with room and scrolls a list taller than that room.
local haylen = require('haylen')
local ui = require('haylen.ui')
local layout = require('categories.interface.layout')

local Test = require('harness.test')

local PopupEdges = haylen.class('PopupEdges', Test)

PopupEdges.code = [[
ui.combo{items = harbors, selected = 'north'}  -- Hangs below, or above where only the room above fits it.
ui.menuButton{text = 'Crate', items = actions}  -- A press outside closes it and presses nothing under it.
ui.label{text = 'Tide', tooltip = 'High tide at noon.'}  -- Shows by the pointer, inside the safe area.
local placed = ui.placePopup(gui:bounds('topMenu'), {x = 320, y = 240}, ui.popupArea(), {side = 'top'})  -- The same placement for a popup of the app.]]

-- The harbors of the island, many more than a list shows at once near an edge.
function PopupEdges.harbors()
    local items = {}
    for index = 1, 40 do
        items[index] = {id = 'harbor' .. index, text = string.format('Harbor %d', index)}
    end
    return items
end

PopupEdges.actions = {{id = 'open', text = 'Open'}, {id = 'stack', text = 'Stack'}, {id = 'ship', text = 'Ship'}, {id = 'sell', text = 'Sell', enabled = false}}

-- A combo, a menu and a label with a tooltip lined up along one edge, from its start to its end.
function PopupEdges:edge(name)
    return ui.row{justify = 'spaceBetween', alignItems = 'center',
        ui.combo{id = name .. 'Start', accessibilityLabel = 'Harbor at the start', width = layout.grown(260), items = PopupEdges.harbors(), selected = 'harbor1', onChange = function(event) self:report(event.selected) end},
        ui.menuButton{id = name .. 'Menu', text = 'Crate', items = PopupEdges.actions, onSelect = function(event) self:report(event.item) end},
        ui.label{id = name .. 'Tip', text = 'Tide', tooltip = 'High tide at noon, low tide at dusk.'},
        ui.combo{id = name .. 'End', accessibilityLabel = 'Harbor at the end', width = layout.grown(260), items = PopupEdges.harbors(), selected = 'harbor40', onChange = function(event) self:report(event.selected) end},
    }
end

function PopupEdges:report(value)
    self.gui:set('picked', {text = string.format('Picked %s.', value)})
end

function PopupEdges:enter()
    self:frame{
        hint = 'Open each list and menu near the edges and corners, hover the tides for their tooltips, and tap the field to open the on-screen keyboard before opening the lists under it.',
        code = PopupEdges.code,
        fixed = true,
        content = {ui.column{grow = 1, justify = 'spaceBetween', alignItems = 'stretch',
            self:edge('top'),
            ui.row{wrap = true, justify = 'center', alignItems = 'center', gap = 24,
                ui.textField{id = 'note', width = layout.grown(360), placeholder = 'Note for the harbor master'},
                ui.label{id = 'picked', text = 'Picked nothing yet.', color = 'textMuted'},
            },
            self:edge('bottom'),
        }},
    }
end

return PopupEdges
