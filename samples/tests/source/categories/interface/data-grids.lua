-- Data grids and charts: a grid of ten thousand voyages that the app sorts by the column whose title the person presses, a tree table of the stores of the island whose folders open and close, and a chart of the fish caught each day with the line of the goal.
local haylen = require('haylen')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

local DataGrids = haylen.class('DataGrids', Test)

DataGrids.code = [[
ui.dataGrid{id = 'voyages', columns = {{key = 'captain', text = 'Captain'}, {key = 'days', text = 'Days', width = 90, align = 'end'}}, onSort = function(event)
    sortVoyages(event.column, event.descending) gui:collection('voyages'):setItems(voyages)
    gui:set('voyages', {sortColumn = event.column, sortDescending = event.descending}) end}
ui.treeTable{columns = {{key = 'name', text = 'Store'}, {key = 'count', text = 'Count', width = 90}}, expanded = {'tools'}, items = {{id = 'tools', name = 'Tools', count = 4, children = {{id = 'hammer', name = 'Hammer', count = 1}}}}}
ui.chart{series = {{id = 'caught', type = 'bar', values = {24, 31, 18}}, {id = 'goal', values = {25, 25, 25}}}}]]

DataGrids.captains = {'Ana', 'Leo', 'Bia', 'Rui', 'Kai', 'Lia', 'Teo', 'Mar'}
DataGrids.voyageCount = 10000

DataGrids.stores = {
    {id = 'tools', name = 'Tools', count = 4, weight = 9, children = {
        {id = 'hammer', name = 'Hammer', count = 1, weight = 2},
        {id = 'axes', name = 'Axes', count = 3, weight = 7, children = {
            {id = 'stone-axe', name = 'Stone axe', count = 2, weight = 4},
            {id = 'iron-axe', name = 'Iron axe', count = 1, weight = 3},
        }},
    }},
    {id = 'food', name = 'Food', count = 14, weight = 6, children = {
        {id = 'apples', name = 'Apples', count = 9, weight = 3},
        {id = 'fish', name = 'Fish', count = 5, weight = 3},
    }},
    {id = 'treasure', name = 'Treasure', count = 31, weight = 1, children = {
        {id = 'gold', name = 'Gold coins', count = 20, weight = 0.6},
        {id = 'silver', name = 'Silver coins', count = 11, weight = 0.4},
    }},
}

function DataGrids:init(entry)
    DataGrids.super.init(self, entry)
    self.voyages = {}
    for index = 1, DataGrids.voyageCount do
        local captain = DataGrids.captains[(index - 1) % #DataGrids.captains + 1]
        self.voyages[index] = {id = 'v' .. index, voyage = index, captain = captain, days = (index * 37) % 90 + 1, fish = (index * 7919) % 500}
    end
    self.week = 1
end

function DataGrids:enter()
    self:frame{
        hint = 'Press a title of the grid to sort the voyages, and again to turn the order around. Open and close the stores with their arrows, or with the right and left arrows on a row. Show the catch of the next week on the chart.',
        code = DataGrids.code,
        focus = 'voyages',
        content = {self:columns()},
    }
    self.gui:collection('voyages'):setItems(self.voyages)
end

-- The app orders its own list, and voyages with the same value keep the order of their numbers, so every order is the same each time.
function DataGrids:sort(event)
    local key = event.column
    table.sort(self.voyages, function(a, b)
        if a[key] == b[key] then
            return a.voyage < b.voyage
        end
        if event.descending then
            return a[key] > b[key]
        end
        return a[key] < b[key]
    end)

    local voyages = event.gui:collection('voyages')
    voyages:setItems(self.voyages)
    voyages:scrollTo(1, {animated = false})
    event.gui:set('voyages', {sortColumn = key, sortDescending = event.descending})
    self:status(string.format('The app sorted %d voyages by "%s", %s.', #self.voyages, key, event.descending and 'the highest first' or 'the lowest first'))
end

-- The fish caught on each day of the week, as bars, and the goal of the week, as a line.
function DataGrids:catch()
    local caught, goal = {}, {}
    for day = 1, 7 do
        caught[day] = (self.week * 13 + day * 29) % 40 + 10
        goal[day] = 25 + self.week % 3 * 5
    end
    return {{id = 'caught', type = 'bar', values = caught}, {id = 'goal', values = goal}}
end

function DataGrids:nextWeek()
    self.week = self.week + 1
    self:set('catch', {series = self:catch()})
    self:status(string.format('The chart shows the catch of week %d.', self.week))
end

function DataGrids:columns()
    return layout.columns{
        layout.section('Component "dataGrid"', {grow = 4, align = 'stretch',
            ui.dataGrid{id = 'voyages', height = 360, selection = 'single', scrollbar = true, columns = {
                {key = 'voyage', text = 'Voyage', width = layout.grown(150), align = 'end'},
                {key = 'captain', text = 'Captain'},
                {key = 'days', text = 'Days', width = layout.grown(130), align = 'end'},
                {key = 'fish', text = 'Fish', width = layout.grown(120), align = 'end'},
            }, onSort = function(event) self:sort(event) end, onSelect = function(event)
                self:status(string.format('The grid selected the voyage "%s", row %d of %d.', event.item, event.index, #self.voyages))
            end},
        }),
        layout.section('Component "treeTable"', {grow = 3, align = 'stretch',
            ui.treeTable{id = 'stores', height = 360, selection = 'single', expanded = {'tools'}, items = DataGrids.stores, columns = {
                {key = 'name', text = 'Store'},
                {key = 'count', text = 'Count', width = layout.grown(130), align = 'end'},
                {key = 'weight', text = 'Kilograms', width = layout.grown(180), align = 'end'},
            }, onToggle = function(event)
                self:status(string.format('The store "%s" %s.', event.item, event.expanded and 'opened' or 'closed'))
            end, onSelect = function(event)
                self:status(string.format('The tree table selected "%s", the row %d that shows.', event.item, event.index))
            end},
        }),
        layout.section('Component "chart"', {grow = 2, align = 'stretch',
            ui.chart{id = 'catch', height = 240, text = 'The fish caught on each day of the week and the goal', series = self:catch()},
            ui.button{id = 'week', text = 'Next week', onClick = function() self:nextWeek() end},
        }),
    }
end

return DataGrids
