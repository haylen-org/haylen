-- Data grid and timeline: a grid of a hundred thousand crates of the harbor with a pinned column, filters, columns that resize and move and cells that edit in place, a tree table of islands that loads the harbors of an island as it opens, and the timeline of a cutscene whose clips and keys move along its tracks.
local haylen = require('haylen')
local timer = require('haylen.timer')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

local GridTimeline = haylen.class('GridTimeline', Test)

GridTimeline.code = [[
ui.dataGrid{selectionUnit = 'cell', columns = {{key = 'crate', type = 'number', width = 110, pin = 'start'},
    {key = 'cargo', filterable = true, editable = true}, {key = 'sealed', type = 'check', editable = true}},
    onFilter = function(event) crates:setItems(filter(event.text)) end, onEdit = function(event) save(event) end}
ui.treeTable{items = {{id = 'north', name = 'North isle', hasChildren = true}}, onLoad = function(event) loadHarbors(event.item) end}
ui.timeline{duration = 40, snap = 0.5, tracks = {{id = 'camera', clips = {{id = 'wide', start = 0, length = 8}}}}, onMoveClip = report}]]

GridTimeline.crateCount = 100000
GridTimeline.cargo = {'Apples', 'Fish', 'Rope', 'Planks', 'Nails', 'Sails', 'Coins', 'Salt'}
GridTimeline.ports = {'North', 'South', 'East', 'West'}
GridTimeline.ships = {'Gull', 'Otter', 'Heron', 'Pike'}

-- The harbors of each island, which the tree table asks for once an island opens, as it would ask a server.
GridTimeline.harbors = {
    north = {{id = 'north-cove', name = 'Cove', ships = 3}, {id = 'north-pier', name = 'Long pier', ships = 5}},
    south = {{id = 'south-bay', name = 'Sunny bay', ships = 2}},
    east = {{id = 'east-reef', name = 'Reef dock', ships = 1}, {id = 'east-mill', name = 'Mill wharf', ships = 4}},
}

GridTimeline.loadSeconds = 0.6

function GridTimeline:init(entry)
    GridTimeline.super.init(self, entry)
    self.crates = {}
    for index = 1, GridTimeline.crateCount do
        self.crates[index] = {
            id = 'c' .. index,
            crate = index,
            cargo = GridTimeline.cargo[(index - 1) % #GridTimeline.cargo + 1],
            port = GridTimeline.ports[(index * 7) % #GridTimeline.ports + 1],
            weight = (index * 37) % 400 + 20,
            sealed = index % 3 == 0,
            ship = GridTimeline.ships[(index * 3) % #GridTimeline.ships + 1],
            day = (index * 11) % 30 + 1,
        }
    end
    self.shown = self.crates
    self.islands = {
        {id = 'north', name = 'North isle', ships = 8, hasChildren = true},
        {id = 'south', name = 'South isle', ships = 2, hasChildren = true},
        {id = 'east', name = 'East isle', ships = 5, hasChildren = true},
    }
    self.zoom = 1
end

function GridTimeline:enter()
    self:frame{
        hint = 'Scroll the crates, drag the end of a title to resize its column and a title to move it, type under "Cargo" to filter, and press a selected cell to edit it. Open an island to load its harbors. Drag the clips, their ends and the keys of the timeline, and drag along its ruler to move the playhead.',
        code = GridTimeline.code,
        focus = 'crates',
        content = {self:sections()},
    }
    self.gui:collection('crates'):setItems(self.shown)
end

-- The app filters its own list by the text of the filter, and the grid shows what the app gives it.
function GridTimeline:filter(event)
    local text = event.text:lower()
    if text == '' then
        self.shown = self.crates
    else
        self.shown = {}
        for _, crate in ipairs(self.crates) do
            if crate.cargo:lower():find(text, 1, true) then
                self.shown[#self.shown + 1] = crate
            end
        end
    end

    event.gui:collection('crates'):setItems(self.shown)
    self:status(string.format('The app shows %d of %d crates whose cargo holds "%s".', #self.shown, #self.crates, event.text))
end

-- The grid reports the value that the person gave a cell, and the app writes it into its crate.
function GridTimeline:edit(event)
    local crate = self.shown[event.index]
    local value = event.text
    if event.checked ~= nil then
        value = event.checked
    elseif event.number ~= nil then
        value = event.number
    end

    crate[event.column] = value
    event.gui:collection('crates'):replace(event.index, crate)
    self:status(string.format('The app wrote "%s" into "%s" of the crate %d.', tostring(value), event.column, crate.crate))
end

-- The harbors of an island arrive a moment after it opens, as from a server, and take the place of the row that loads.
function GridTimeline:loadHarbors(event)
    self:status(string.format('The tree table asks for the harbors of "%s".', event.item))
    timer.after(GridTimeline.loadSeconds, function()
        for _, island in ipairs(self.islands) do
            if island.id == event.item then
                island.children = GridTimeline.harbors[island.id] or {}
            end
        end
        self:set('islands', {items = self.islands})
        self:status(string.format('The harbors of "%s" arrived.', event.item))
    end, {owner = self})
end

function GridTimeline:setZoom(zoom)
    self.zoom = math.max(1, math.min(8, zoom))
    self:set('cutscene', {zoom = self.zoom})
    self:status(string.format('The timeline shows its lanes %d times as long.', self.zoom))
end

function GridTimeline:grid()
    return ui.dataGrid{id = 'crates', height = 360, selection = 'single', selectionUnit = 'cell', columns = {
        {key = 'crate', text = 'Crate', type = 'number', width = layout.grown(130), pin = 'start'},
        {key = 'cargo', text = 'Cargo', width = layout.grown(180), filterable = true, editable = true},
        {key = 'port', text = 'Port', type = 'choice', options = GridTimeline.ports, editable = true, width = layout.grown(140)},
        {key = 'weight', text = 'Kilograms', type = 'number', editable = true, width = layout.grown(180)},
        {key = 'sealed', text = 'Sealed', type = 'check', editable = true, width = layout.grown(130)},
        {key = 'ship', text = 'Ship', width = layout.grown(140)},
        {key = 'day', text = 'Day', type = 'number', width = layout.grown(110)},
    }, onFilter = function(event) self:filter(event) end, onEdit = function(event) self:edit(event) end, onResizeColumn = function(event)
        self:status(string.format('The column "%s" is %d units wide.', event.column, math.floor(event.width + 0.5)))
    end, onMoveColumn = function(event)
        self:status(string.format('The column "%s" moved to place %d.', event.column, event.index))
    end, onSelect = function(event)
        self:status(string.format('The grid selected "%s" of the crate in row %d of %d.', event.column, event.index, #self.shown))
    end}
end

function GridTimeline:tree()
    return ui.treeTable{id = 'islands', height = 360, selection = 'single', items = self.islands, columns = {
        {key = 'name', text = 'Island'},
        {key = 'ships', text = 'Ships', width = layout.grown(120), align = 'end'},
    }, onLoad = function(event) self:loadHarbors(event) end, onToggle = function(event)
        self:status(string.format('The island "%s" %s.', event.item, event.expanded and 'opened' or 'closed'))
    end}
end

function GridTimeline:timeline()
    return ui.timeline{id = 'cutscene', duration = 40, snap = 0.5, labelWidth = layout.grown(140), text = 'The cutscene of the arrival at the harbor', tracks = {
        {id = 'camera', text = 'Camera', clips = {
            {id = 'wide', start = 0, length = 8, text = 'Wide sea'},
            {id = 'harbor', start = 8, length = 10, text = 'Harbor'},
            {id = 'captain', start = 20, length = 6, text = 'Captain'},
        }},
        {id = 'music', text = 'Music', clips = {{id = 'waves', start = 0, length = 18, text = 'Waves'}, {id = 'bells', start = 18, length = 14, text = 'Bells'}}},
        {id = 'lights', text = 'Lights', keys = {{id = 'dawn', time = 2, text = 'Dawn'}, {id = 'lamps', time = 24, text = 'Lamps'}}},
    }, onSeek = function(event)
        self:status(string.format('The playhead is at %.1f seconds.', event.time))
    end, onMoveClip = function(event)
        self:status(string.format('The clip "%s" starts at %.1f seconds on "%s".', event.clip, event.start, event.track))
    end, onResizeClip = function(event)
        self:status(string.format('The clip "%s" runs from %.1f for %.1f seconds.', event.clip, event.start, event.length))
    end, onMoveKey = function(event)
        self:status(string.format('The key "%s" is at %.1f seconds.', event.key, event.time))
    end}
end

function GridTimeline:sections()
    return ui.column{grow = 1, gap = 24, align = 'stretch',
        layout.columns{
            layout.section('Component "dataGrid"', {grow = 2, align = 'stretch', self:grid()}),
            layout.section('Component "treeTable"', {grow = 1, align = 'stretch', self:tree()}),
        },
        layout.section('Component "timeline"', {align = 'stretch',
            self:timeline(),
            ui.row{wrap = true, gap = 12,
                ui.button{id = 'zoom-in', text = 'Zoom in', onClick = function() self:setZoom(self.zoom * 2) end},
                ui.button{id = 'zoom-out', text = 'Zoom out', onClick = function() self:setZoom(self.zoom / 2) end},
            },
        }),
    }
end

return GridTimeline
