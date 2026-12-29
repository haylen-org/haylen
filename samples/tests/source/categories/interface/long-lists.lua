-- A hundred thousand entries loaded in pages by jobs, with placeholders while a page is on its way, and a number field that scrolls to any entry with the alignment the player picks.
local debug = require('haylen.debug')
local haylen = require('haylen')
local jobs = require('haylen.jobs')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

local LongLists = haylen.class('LongLists', Test)

LongLists.code = [[
ui.collection{id = 'entries', scrollbar = true, placeholder = 'loading', types = {entry = {template = row, estimatedSize = 76}, loading = {template = spinner, interactive = false}}}
local entries = gui:collection('entries')
entries:setPages{count = 100000, pageSize = 100, load = function(first, count)
    return jobs.spawn(function() return buildPage(first, count) end).promise  -- Its rows show the placeholder until it resolves.
end}
entries:scrollTo(50000, {align = 'center'})]]

LongLists.count = 100000
LongLists.pageSize = 100

-- Writes a whole number with a comma between each group of three digits, such as "100,000".
function LongLists.number(value)
    local text = tostring(math.floor(value))
    local grouped = text:reverse():gsub('(%d%d%d)', '%1,'):reverse()
    return (grouped:gsub('^,', ''))
end

function LongLists:init(entry)
    LongLists.super.init(self, entry)
    self.loads = 0
    self.target = 50000
    self.align = 'center'
end

function LongLists:enter()
    self:frame{
        hint = 'Fling or drag the scrollbar across the hundred thousand entries, or type a number and press Go. Page Up, Page Down, Home, End and the shoulder buttons page through the entries with the focus.',
        code = LongLists.code,
        focus = 'target',
        content = {self:columns()},
        fixed = true,
    }
    self.entries = self.gui:collection('entries')
    self.entries:setPages{count = LongLists.count, pageSize = LongLists.pageSize, load = function(first, count)
        return self:loadPage(first, count)
    end}
end

-- Each page builds in a job that shares the frame budget, so a fast fling never stalls a frame, and its entries show placeholders until it resolves.
function LongLists:loadPage(first, count)
    self.loads = self.loads + 1
    return jobs.spawn(function()
        local page = {}
        for index = first, first + count - 1 do
            local chests, palms = index * 7 % 5 + 1, index * 13 % 40 + 10
            page[#page + 1] = {id = 'entry-' .. index, type = 'entry', number = LongLists.number(index), title = 'Island ' .. LongLists.number(index), details = string.format('%d %s and %d palms', chests, chests == 1 and 'chest' or 'chests', palms)}
            jobs.checkpoint()
        end
        return page
    end).promise
end

function LongLists:columns()
    return layout.sideBySide{
        layout.section('A hundred thousand entries', {grow = 3, align = 'stretch',
            ui.collection{id = 'entries', grow = 1, gap = 4, scrollbar = true, placeholder = 'loading', focusAlign = 'center', types = {
                entry = {template = ui.panel{padding = {10, 16},
                    ui.row{gap = 16,
                        ui.label{part = 'number', bind = {text = 'number'}, width = layout.grown(96), textAlign = 'end', color = 'textMuted'},
                        ui.column{grow = 1, ui.label{part = 'title', bind = {text = 'title'}}, ui.label{part = 'details', bind = {text = 'details'}, font = 'caption', color = 'textMuted'}},
                    },
                }, estimatedSize = 88},
                loading = {template = ui.panel{padding = {10, 16}, ui.row{gap = 16, height = layout.grown(64), ui.busyIndicator{size = 32}, ui.label{text = 'Loading', color = 'textMuted'}}}, interactive = false},
            }, onSelect = function(event)
                self:set('picked', {text = 'You picked island ' .. LongLists.number(event.index) .. '.'})
            end},
        }),
        layout.section('Scroll to an entry', {grow = 1, minWidth = layout.grown(300), align = 'stretch',
            ui.scroll{grow = 1, height = 0, fill = true, ui.column{gap = 12,
                ui.numberField{id = 'target', accessibilityLabel = 'Entry to scroll to', value = self.target, min = 1, max = LongLists.count, onChange = function(event) self.target = event.value end},
                ui.segmentedControl{id = 'align', accessibilityLabel = 'Place of the entry', items = {{id = 'start', text = 'Start'}, {id = 'center', text = 'Center'}, {id = 'end', text = 'End'}}, selected = self.align, onChange = function(event)
                    self.align = event.selected
                end},
                ui.button{id = 'go', text = 'Go', variant = 'primary', align = 'stretch', onClick = function()
                    self.entries:scrollTo(math.floor(self.target), {align = self.align})
                    self.entries:focus(math.floor(self.target))
                end},
                ui.label{id = 'picked', text = 'Press an island to pick it.', color = 'textMuted'},
                ui.spacer{grow = 1},
                ui.divider{},
                ui.label{text = 'Each page of a hundred islands builds in a job, and its rows show a placeholder until it arrives, so a fling never waits for them.', font = 'caption', color = 'textMuted'},
            }},
        }),
    }
end

function LongLists:update(dt)
    LongLists.super.update(self, dt)
    local first, last = self.entries:visibleRange()
    local cells = debug.stats().objects.UiCell or {alive = 0, created = 0}
    local view = first and string.format('shows islands %s to %s of %s', LongLists.number(first), LongLists.number(last), LongLists.number(self.entries.count)) or 'loads its first page'
    self:status(string.format('The list %s, with %d %s loaded and %d recycled cells.', view, self.loads, self.loads == 1 and 'page' or 'pages', cells.alive))
end

return LongLists
