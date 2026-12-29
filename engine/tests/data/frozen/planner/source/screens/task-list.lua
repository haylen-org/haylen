local events = require('haylen.events')
local haylen = require('haylen')
local ui = require('haylen.ui')
local Editor = require('screens.editor')
local Tasks = require('data.tasks')

local TaskList = haylen.class('TaskList', ui.Screen)

function TaskList:build()
    events.on('tasksChanged', function() self:show() end, {owner = self})
    return ui.column{
        padding = 24,
        gap = 16,
        ui.row{
            ui.label{text = {key = 'tasks.title'}, font = 'title', grow = 1},
            ui.button{id = 'add', text = {key = 'tasks.add'}, variant = 'primary', onClick = function() self:edit(nil) end},
        },
        ui.label{id = 'left', text = self:summary(), color = 'textMuted'},
        ui.scroll{grow = 1, ui.column{id = 'rows', gap = 12, table.unpack(self:rows())}},
    }
end

function TaskList:summary()
    local left = Tasks.left()
    return left == 0 and {key = 'tasks.empty'} or {key = 'tasks.left', arguments = {count = left}}
end

function TaskList:rows()
    local rows = {}
    for index, item in ipairs(Tasks.items) do
        rows[index] = ui.row{
            gap = 16,
            ui.checkbox{id = 'done-' .. index, text = item.name, checked = item.done, grow = 1, onChange = function(event) Tasks.mark(index, event.checked) end},
            ui.button{id = 'change-' .. index, text = {key = 'tasks.change'}, onClick = function() self:edit(index) end},
        }
    end
    return rows
end

function TaskList:show()
    self.gui:replaceChildren('rows', self:rows())
    self.gui:set('left', {text = self:summary()})
end

function TaskList:edit(index)
    self.editor = Editor(index)
    ui.present(self.editor, {style = 'sheet', detents = {'fit'}})
end

return TaskList
