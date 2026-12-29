-- A list of mixed item types under sticky section headers that keeps the cells it scrolled past within a view behind it, a grid with full width headers and multiple selection that turns into a staggered grid, and a horizontal shelf that snaps to its tiles, all built from a few recycled cells, with buttons that insert, remove, move, shuffle and scroll to an item.
local debug = require('haylen.debug')
local haylen = require('haylen')
local timer = require('haylen.timer')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

local RecycledLists = haylen.class('RecycledLists', Test)

RecycledLists.code = [[
ui.collection{id = 'list', reorderable = true, refreshable = true, cacheAhead = 0.5, cacheBehind = 1, types = {
    header = {template = ui.sectionTitle{part = 'title', bind = {text = 'title'}}, sticky = true, interactive = false},
    note = {template = ui.label{part = 'title', bind = {text = 'title'}}},
}, onReorder = function(event) event.gui:collection('list'):move(event.from, event.to) end,
    onRefresh = function() self:refresh() end}  -- Ends once the app sets "refreshing" back to false.
local list = gui:collection('list')
list:setItems(rows)  list:insert(1, {{id = 'new-1', type = 'note', title = 'New note'}})  list:scrollTo(150, {align = 'center'})]]

RecycledLists.sections = {'Harbor', 'Forest', 'Cliffs', 'Village', 'Caves', 'Lighthouse'}
RecycledLists.rowsPerSection = 40
RecycledLists.tiles = 600
RecycledLists.shelf = 40
RecycledLists.refreshSeconds = 1.5

-- Notes of one to four lines, so the tiles of the staggered grid take lengths of their own.
RecycledLists.notes = {
    'Rope and nails.',
    'Lamp oil for the lighthouse, two barrels of it, sealed with wax against the rain.',
    'Dried fish.',
    'Maps of the caves, a compass and chalk.',
    'Sailcloth, needles and thread for the nets of the harbor, which the storm tore last week, and pitch for the hulls.',
    'Seeds.',
}

function RecycledLists:init(entry)
    RecycledLists.super.init(self, entry)
    self.added = 0
    self.last = ''
end

-- Every section starts with a sticky header, and its rows alternate between notes, entries with a caption and switches that remember their state in the item.
function RecycledLists:buildRows()
    local rows = {}
    for section, title in ipairs(RecycledLists.sections) do
        rows[#rows + 1] = {id = 'section-' .. section, type = 'header', title = title}
        for row = 1, RecycledLists.rowsPerSection do
            local id = title:lower() .. '-' .. row
            if row % 5 == 0 then
                rows[#rows + 1] = {id = id, type = 'switch', title = title .. ' lantern ' .. row, on = row % 10 == 0}
            elseif row % 2 == 0 then
                rows[#rows + 1] = {id = id, type = 'entry', title = title .. ' trail ' .. row, caption = (row * 37 % 90 + 10) .. ' steps from camp'}
            else
                rows[#rows + 1] = {id = id, type = 'note', title = title .. ' note ' .. row}
            end
        end
    end
    return rows
end

function RecycledLists:buildTiles()
    local tiles = {}
    for index = 1, RecycledLists.tiles do
        if index % 25 == 1 then
            tiles[#tiles + 1] = {id = 'group-' .. index, type = 'header', title = 'Crates ' .. index .. ' to ' .. math.min(index + 24, RecycledLists.tiles)}
        end
        local notes = RecycledLists.notes[index * 7 % #RecycledLists.notes + 1]
        tiles[#tiles + 1] = {id = 'crate-' .. index, type = 'tile', title = 'Crate ' .. index, weight = (index * 13 % 40 + 5) .. ' kg', notes = notes}
    end
    return tiles
end

function RecycledLists:buildShelf()
    local shelf = {}
    for index = 1, RecycledLists.shelf do
        shelf[index] = {id = 'shell-' .. index, title = 'Shell ' .. index}
    end
    return shelf
end

function RecycledLists:enter()
    self:frame{
        hint = 'Scroll with the wheel or a finger, which flings the lists. Arrows, the directional pad and remotes move between items, Page Up, Page Down, Home, End and the shoulder buttons page, and Enter or the south button selects tiles. Drag a row, or press it twice with Enter or the south button, to move it. The "More" link of a shell opens its menu.',
        code = RecycledLists.code,
        focus = 'list',
        content = {self:columns()},
        fixed = not layout.scrolls(),
    }
    self.rows = self:buildRows()
    self.tileItems = self:buildTiles()
    self.list = self.gui:collection('list')
    self.list:setItems(self.rows)
    -- The badge of an entry shows the row its recycled cell draws right now, which follows every insert, removal and move.
    self.list:setBinder('entry', function(cell, item, index)
        cell:set('index', {text = 'Row ' .. index})
    end)
    self.gui:collection('tiles'):setItems(self.tileItems)
    self.gui:collection('shelf'):setItems(self:buildShelf())
end

function RecycledLists:columns()
    return layout.columns{
        layout.section('Mixed list with sticky sections', {grow = 4, align = 'stretch',
            ui.row{wrap = true, gap = 12,
                ui.button{id = 'insert', text = 'Insert above', onClick = function() self:insertAbove() end},
                ui.button{id = 'remove', text = 'Remove', onClick = function() self:removeFocused() end},
                ui.button{id = 'move', text = 'Move', onClick = function() self:moveFirst() end},
                ui.button{id = 'shuffle', text = 'Shuffle', onClick = function() self:shuffle() end},
                ui.button{id = 'jump', text = 'Go to item 150', onClick = function() self.list:scrollTo(150, {align = 'center'}) end},
            },
            ui.collection{id = 'list', grow = 1, height = layout.room(420), gap = 8, focusAlign = 'nearest', reorderable = true, refreshable = true, cacheAhead = 0.5, cacheBehind = 1, types = {
                header = {template = ui.sectionTitle{part = 'title', bind = {text = 'title'}}, sticky = true, interactive = false},
                note = {template = ui.panel{padding = {12, 16},
                    ui.row{gap = 16, ui.stack{width = layout.grown(104), ui.icon{image = 'sprites/vector/leaf.svg', size = 36, align = 'center'}}, ui.label{part = 'title', bind = {text = 'title'}, grow = 1}},
                }},
                entry = {template = ui.panel{padding = {12, 16},
                    ui.row{gap = 16,
                        ui.badge{part = 'index', text = '', tone = 'accent', width = layout.grown(104)},
                        ui.column{grow = 1, ui.label{part = 'title', bind = {text = 'title'}}, ui.label{part = 'caption', bind = {text = 'caption'}, font = 'caption', color = 'textMuted'}},
                    },
                }},
                switch = {template = ui.settingsRow{part = 'row', bind = {label = 'title'}, ui.toggle{part = 'on', bind = {checked = 'on'}}}},
            },
                onSelect = function(event) self.last = ' Pressed "' .. event.item .. '".' end,
                onRefresh = function() self:refresh() end,
                onReorder = function(event)
                    self.list:move(event.from, event.to)
                    self.last = string.format(' Dragged "%s" from place %d to place %d.', event.item, event.from, event.to)
                end,
                onChange = function(event) self.last = string.format(' The switch of "%s" is %s in its item.', event.cell.item, self.rows[event.cell.index].on and 'on' or 'off') end,
            },
        }),
        ui.column{grow = 6, gap = 24, align = 'stretch',
            layout.section('Grid and staggered grid with full width headers', {grow = 1,
                ui.segmentedControl{id = 'tileLayout', accessibilityLabel = 'Layout of the tiles', items = {{id = 'staggered', text = 'Staggered'}, {id = 'grid', text = 'Grid'}}, selected = 'staggered', onChange = function(event)
                    self.gui:set('tiles', {layout = event.selected})
                    self.last = event.selected == 'grid' and ' The tiles line up, each line as tall as its tallest tile.' or ' Each tile joins the column that ends first.'
                end},
                ui.collection{id = 'tiles', grow = 1, height = layout.room(420), layout = 'staggered', minCellSize = layout.grown(190), gap = 10, selection = 'multiple', types = {
                    header = {template = ui.label{part = 'title', bind = {text = 'title'}, font = 'heading'}, span = 'full', sticky = true, interactive = false},
                    tile = {template = ui.card{gap = 4, padding = {12, 16},
                        ui.label{part = 'title', bind = {text = 'title'}},
                        ui.label{part = 'notes', bind = {text = 'notes'}, font = 'caption'},
                        ui.row{gap = 8, ui.label{part = 'weight', bind = {text = 'weight'}, font = 'caption', color = 'textMuted', grow = 1}, ui.badge{part = 'chosen', text = 'Chosen', tone = 'accent', bind = {visible = '$selected'}}},
                    }},
                }, onSelect = function(event)
                    self.last = string.format(' The tile "%s" is %s.', event.item, event.selected and 'chosen' or 'not chosen')
                end},
            }),
            layout.section('Horizontal shelf', {
                ui.collection{id = 'shelf', axis = 'horizontal', height = layout.grown(88), gap = 12, snap = 'item', rememberFocus = true, types = {
                    shell = {template = ui.card{width = layout.stacks() and 250 or layout.grown(200), padding = {12, 16},
                        ui.row{gap = 12, alignItems = 'center', wrap = layout.stacks(),
                            ui.label{part = 'title', bind = {text = 'title'}, grow = 1},
                            ui.contextMenu{part = 'menu', items = {{id = 'polish', text = 'Polish'}, {id = 'sell', text = 'Sell'}}, ui.button{part = 'more', text = 'More', variant = 'link'}},
                        },
                    }},
                }, onClick = function(event)
                    self.gui:collection('shelf'):cellOf(event.cell.item):command('menu', 'open')
                end, onSelect = function(event)
                    self.last = string.format(' The menu of "%s" picked "%s".', event.cell.item, event.item)
                end},
            }),
        },
    }
end

function RecycledLists:insertNotes(place)
    local added = {}
    for index = 1, 3 do
        self.added = self.added + 1
        added[index] = {id = 'new-' .. self.added, type = 'note', title = 'New note ' .. self.added}
    end
    self.list:insert(place, added)
end

function RecycledLists:insertAbove()
    self:insertNotes(self.list:visibleRange() or 1)
    self.last = ' Inserted three notes above the first row in view, which stays where it was.'
end

-- A pull with a finger brings new notes after a while, as an answer of a server would.
function RecycledLists:refresh()
    self.last = ' The list refreshes.'
    timer.after(RecycledLists.refreshSeconds, function()
        self:insertNotes(1)
        self.gui:set('list', {refreshing = false})
        self.last = ' The refresh brought three notes to the top of the list.'
    end, {owner = self})
end

function RecycledLists:removeFocused()
    local id = self.list.focusedItem
    local index = id and self.list:indexOf(id) or (self.list:visibleRange() or 1) + 1
    if index > self.list.count then
        return
    end
    local removed = self.rows[index].id
    self.list:remove(index)
    self.last = ' Removed "' .. removed .. '".'
end

function RecycledLists:moveFirst()
    local first = self.list:visibleRange() or 1
    local target = math.min(first + 3, self.list.count)
    local moved = self.rows[first].id
    self.list:move(first, target)
    self.last = string.format(' Moved "%s" to place %d.', moved, target)
end

-- A shuffled copy of the list compares with the list shown by id, so every row keeps its cell, its focus and its switch.
function RecycledLists:shuffle()
    local shuffled = {}
    for index, row in ipairs(self.rows) do
        shuffled[index] = row
    end
    for index = #shuffled, 2, -1 do
        local other = math.random(index)
        shuffled[index], shuffled[other] = shuffled[other], shuffled[index]
    end
    self.rows = shuffled
    self.list:setItems(shuffled)
    self.last = ' Shuffled the rows.'
end

-- Shows how many cells exist for every item and where the focus is.
function RecycledLists:update(dt)
    RecycledLists.super.update(self, dt)
    local cells = debug.stats().objects.UiCell or {alive = 0, created = 0}
    local focus = ui.focused() or {}
    local first, last = self.list:visibleRange()
    local view = first and string.format('shows rows %d to %d', first, last) or 'shows no row yet'
    local focused = focus.item and string.format(' The focus is on "%s".', focus.item) or ''
    self:status(string.format('The list holds %d rows and %s, and every list draws with %d recycled cells.%s%s', self.list.count, view, cells.alive, focused, self.last))
end

return RecycledLists
