-- An inventory, a hotbar mounted as another GUI and a draggable chest list that trade items. The grids only report moves, so the test keeps the items and sets the new slots after every drop.
local haylen = require('haylen')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

local SlotGrid = haylen.class('SlotGrid', Test)

SlotGrid.code = [[
ui.slotGrid{id = 'bag', columns = 4, slots = {{id = 'bag-1', image = 'interface/themes/fantasy/icons/potion.png', count = 3}, {id = 'bag-2'}},
    onDrop = function(event) move(event.source, event.sourceItem, event.id, event.item) end}  -- The grid only reports the move.
gui:set('bag', {slots = slots})  -- The app sets the new slots after the drop.
local hotbar = ui.mount(ui.panel{anchor = 'bottom', padding = 12, ui.slotGrid{id = 'hotbar', columns = 6, slotSize = 88, slots = slots, onDrop = onDrop}}, {owner = self})
ui.list{id = 'chest', draggable = true, items = items, onDrop = onDrop}]]

SlotGrid.bagSize = 12
SlotGrid.places = {bag = 'inventory', hotbar = 'hotbar', chest = 'chest'}
SlotGrid.hotbarSize = 6

function SlotGrid:init(entry)
    SlotGrid.super.init(self, entry)
    self.bag = {['bag-1'] = {icon = 'sword'}, ['bag-2'] = {icon = 'apple', count = 5}, ['bag-3'] = {icon = 'coin', count = 40}, ['bag-6'] = {icon = 'potion', count = 3}, ['bag-9'] = {icon = 'key'}}
    self.hotbar = {['hotbar-1'] = {icon = 'hammer'}, ['hotbar-2'] = {icon = 'fish', count = 2}}
    self.chest = {{icon = 'gem', count = 1}, {icon = 'shield'}, {icon = 'star', count = 3}}
end

function SlotGrid.slots(grid, prefix, size)
    local list = {}
    for index = 1, size do
        local id = prefix .. '-' .. index
        local item = grid[id]
        list[index] = {id = id, accessibilityLabel = item and item.icon or 'Empty slot', image = item and layout.icon(item.icon) or nil, count = item and item.count or nil}
    end
    return list
end

function SlotGrid:chestItems()
    local items = {}
    for index, item in ipairs(self.chest) do
        items[index] = {id = 'chest-' .. item.icon, text = item.icon:sub(1, 1):upper() .. item.icon:sub(2), caption = 'Count ' .. (item.count or 1), image = layout.icon(item.icon), iconColor = false}
    end
    return items
end

-- The row of the chest that holds an item, by the id that names the item wherever its row moves.
function SlotGrid:chestRow(id)
    for index, item in ipairs(self.chest) do
        if 'chest-' .. item.icon == id then
            return index
        end
    end
    return nil
end

-- Takes the item out of a slot or a chest row and returns it with where it was.
function SlotGrid:take(source, place)
    if source == 'chest' then
        local index = self:chestRow(place)
        return index and table.remove(self.chest, index), index
    end
    local item = self[source][place]
    self[source][place] = nil
    return item
end

function SlotGrid:drop(event)
    local source, target = event.source, event.id
    if source == target and event.sourceItem == event.item then
        return
    end
    local row = target == 'chest' and self:chestRow(event.item) or nil
    local item, chestIndex = self:take(source, event.sourceItem)
    if item == nil then
        return
    end
    if target == 'chest' then
        -- A drop without a row lands at the end of the chest.
        table.insert(self.chest, math.min(row or #self.chest + 1, #self.chest + 1), item)
    else
        local displaced = self[target][event.item]
        self[target][event.item] = item
        if displaced and source == 'chest' then
            table.insert(self.chest, chestIndex, displaced)
        elseif displaced then
            self[source][event.sourceItem] = displaced
        end
    end
    self:refresh()
    self:set('status', {text = string.format('Moved the %s from the %s to the %s.', item.icon, SlotGrid.places[source], SlotGrid.places[target])})
end

function SlotGrid:refresh()
    self.gui:set('bag', {slots = SlotGrid.slots(self.bag, 'bag', SlotGrid.bagSize)})
    self.gui:set('chest', {items = self:chestItems()})
    self.hotbarGui:set('hotbar', {slots = SlotGrid.slots(self.hotbar, 'hotbar', SlotGrid.hotbarSize)})
end

-- The hotbar is a GUI of its own above the hint line, and items still move between it and the frame.
function SlotGrid:enter()
    local function onDrop(event)
        self:drop(event)
    end
    self:frame{
        hint = 'Drag items between slots, the hotbar and the chest. With keys, a gamepad or a remote, Enter or the south button picks up and drops, and Escape puts back.',
        code = SlotGrid.code,
        focus = 'bag',
        content = {layout.columns{
            justify = 'center',
            layout.section('Inventory', {
                ui.slotGrid{id = 'bag', columns = 4, slotSize = layout.grown(ui.themeMetric('slotSize')), slots = SlotGrid.slots(self.bag, 'bag', SlotGrid.bagSize), onDrop = onDrop, onSelect = function(event)
                    local item = self.bag[event.item]
                    self:set('status', {text = item and 'Selected the ' .. item.icon .. ' in the inventory.' or 'Selected an empty slot of the inventory.'})
                end, onDragStart = function(event)
                    local item = self.bag[event.item]
                    self:set('status', {text = 'Picked up the ' .. (item and item.icon or 'item') .. '.'})
                end},
            }),
            layout.section('Chest', {width = layout.grown(460),
                ui.list{id = 'chest', draggable = true, minHeight = ui.themeMetric('listRowHeight') * 4, items = self:chestItems(), onDrop = onDrop},
            }),
        }},
    }
    self.hotbarGui = ui.mount(ui.panel{id = 'hotbar-panel', anchor = 'bottom', padding = 12, onCancel = function()
        self:cancel()
    end,
        ui.slotGrid{id = 'hotbar', columns = SlotGrid.hotbarSize, slotSize = layout.grown(88), slots = SlotGrid.slots(self.hotbar, 'hotbar', SlotGrid.hotbarSize), onDrop = onDrop},
    }, {owner = self})
    self:keepInRegion(self.hotbarGui, 'hotbar-panel', 24, true)
    self:set('status', {text = 'Drag an item to another slot, to the hotbar or into the chest.'})
end

return SlotGrid
