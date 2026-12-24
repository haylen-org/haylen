-- Drag and drop: a market stall and a basket whose rows trade fruit, a crate whose slots take them too, a bin that takes every item and a stone that only the quarry accepts, moved with the mouse, a finger, the keyboard, a gamepad, a remote or a screen reader.
local haylen = require('haylen')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

local DragDrop = haylen.class('DragDrop', Test)

DragDrop.code = [[
ui.list{id = 'stall', draggable = true, minHeight = 160, items = fruit, onDrop = move}  -- Without an "item" the drop is at the end of the list.
ui.slotGrid{id = 'crate', columns = 3, slots = slots, onDrop = move}
ui.card{id = 'bin', accepts = {'item'}, style = {dropTarget = {background = 'dangerBackground'}},
    onDrop = function(event) remove(event.source, event.sourceItem) end}
ui.card{id = 'stone', draggable = true, dragType = 'rock', onDragEnd = function(event) tell(event.item, event.dropped) end}  -- Only the quarry accepts a rock.
ui.card{id = 'quarry', accepts = {'rock'}, onDragEnter = glow, onDragLeave = dim, onDrop = land}]]

DragDrop.names = {apple = 'Apple', fish = 'Fish', gem = 'Gem', star = 'Star', coin = 'Coin', key = 'Key'}
DragDrop.crateSize = 6

function DragDrop:init(entry)
    DragDrop.super.init(self, entry)
    self.lists = {stall = {'apple', 'fish', 'gem'}, basket = {'star'}}
    self.crate = {['crate-1'] = 'coin', ['crate-2'] = 'key'}
    self.stoneInQuarry = false
end

function DragDrop:items(name)
    local items = {}
    for index, icon in ipairs(self.lists[name]) do
        items[index] = {id = name .. '-' .. icon, text = DragDrop.names[icon], image = layout.icon(icon), iconColor = false}
    end
    return items
end

function DragDrop:slots()
    local slots = {}
    for index = 1, DragDrop.crateSize do
        local id = 'crate-' .. index
        local icon = self.crate[id]
        slots[index] = {id = id, accessibilityLabel = icon or 'Empty slot', image = icon and layout.icon(icon) or nil}
    end
    return slots
end

-- The row of a list that holds an item, by the id that names the item wherever its row moves.
function DragDrop:row(name, id)
    for index, icon in ipairs(self.lists[name]) do
        if name .. '-' .. icon == id then
            return index
        end
    end
    return nil
end

-- Takes the item out of the row or the slot it left and returns it.
function DragDrop:take(source, entry)
    if source == 'crate' then
        local icon = self.crate[entry]
        self.crate[entry] = nil
        return icon
    end
    local index = self:row(source, entry)
    return index and table.remove(self.lists[source], index)
end

function DragDrop:move(event)
    if event.source == event.id and event.sourceItem == event.item then
        return
    end
    local row = event.id ~= 'crate' and self:row(event.id, event.item) or nil
    local icon = self:take(event.source, event.sourceItem)
    if icon == nil then
        return
    end
    if event.id == 'crate' then
        local displaced = self.crate[event.item]
        self.crate[event.item] = icon
        if displaced then
            table.insert(self.lists.stall, displaced)
        end
    else
        -- A drop without a row lands at the end of the list.
        local list = self.lists[event.id]
        table.insert(list, math.min(row or #list + 1, #list + 1), icon)
    end
    self:refresh()
    self:status('Moved the ' .. DragDrop.names[icon]:lower() .. ' to the ' .. event.id .. '.')
end

function DragDrop:remove(event)
    local icon = self:take(event.source, event.sourceItem)
    if icon then
        self:refresh()
        self:status('Threw the ' .. DragDrop.names[icon]:lower() .. ' into the bin.')
    end
end

function DragDrop:refresh()
    self:set('stall', {items = self:items('stall')})
    self:set('basket', {items = self:items('basket')})
    self:set('crate', {slots = self:slots()})
end

function DragDrop:enter()
    local function move(event)
        self:move(event)
    end
    local function ended(event)
        if not event.dropped then
            self:status('Nothing took it, so it goes back to its place.')
        end
    end
    -- The lists keep room for four rows, so an item also drops under the last row, and into a list that lost every row.
    local listHeight = ui.themeMetric('listRowHeight') * 4
    self:frame{
        hint = 'Drag fruit between the stall, the basket and the crate, or into the bin. The stone only drops in the quarry. With keys, a gamepad or a remote, Enter or the south button picks up and drops. Escape puts back what you carry or drag.',
        code = DragDrop.code,
        focus = 'stall',
        content = {layout.columns{
            justify = 'center',
            layout.section('Stall', {width = layout.grown(280), ui.list{id = 'stall', draggable = true, minHeight = listHeight, items = self:items('stall'), onDrop = move, onDragEnd = ended}}),
            layout.section('Basket', {width = layout.grown(280), ui.list{id = 'basket', draggable = true, minHeight = listHeight, items = self:items('basket'), onDrop = move, onDragEnd = ended}}),
            layout.section('Crate', {ui.slotGrid{id = 'crate', columns = 3, slots = self:slots(), onDrop = move, onDragEnd = ended}}),
            layout.section('Yard', {ui.column{gap = 16,
                ui.card{id = 'bin', width = layout.grown(200), minHeight = layout.grown(96), accepts = {'item'}, accessibilityLabel = 'Bin', style = {dropTarget = {background = 'dangerBackground'}}, onDrop = function(event)
                    self:remove(event)
                end, ui.label{text = 'Bin', font = 'button'}, ui.label{text = 'Takes every item.', color = 'textMuted'}},
                ui.card{id = 'stone', width = layout.grown(150), minHeight = layout.grown(72), draggable = true, dragType = 'rock', accessibilityLabel = 'Stone', onDragEnd = ended, ui.label{text = 'Stone', font = 'button'}},
                ui.card{id = 'quarry', width = layout.grown(200), minHeight = layout.grown(96), accepts = {'rock'}, accessibilityLabel = 'Quarry', style = {dropTarget = {background = 'successBackground'}},
                    onDragEnter = function() self:status('The quarry is ready for the stone.') end,
                    onDragLeave = function() self:status('The stone left the quarry.') end,
                    onDrop = function()
                        self.stoneInQuarry = not self.stoneInQuarry
                        self:set('quarry-state', {text = self.stoneInQuarry and 'Holds the stone.' or 'Empty.'})
                        self:status('The stone landed in the quarry.')
                    end,
                    ui.label{text = 'Quarry', font = 'button'}, ui.label{id = 'quarry-state', text = 'Empty.', color = 'textMuted'}},
            }}),
        }},
    }
    self:status('Drag an item or the stone, or carry it with Enter.')
end

return DragDrop
