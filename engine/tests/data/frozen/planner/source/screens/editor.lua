local haylen = require('haylen')
local localization = require('haylen.localization')
local ui = require('haylen.ui')
local Tasks = require('data.tasks')

-- The sheet that makes a task or changes one.
local Editor = haylen.class('Editor', ui.Screen)

function Editor:init(index)
    self.index = index
end

function Editor:build()
    local task = Tasks.items[self.index]
    return ui.column{
        padding = 24,
        gap = 16,
        ui.label{text = {key = task and 'editor.change' or 'editor.new'}, font = 'heading'},
        ui.textField{id = 'name', value = task and task.name or '', placeholder = {key = 'editor.name'}, maxLength = 60, autofocus = true, onSubmit = function() self:save() end},
        ui.label{id = 'problem', text = {key = 'editor.missing'}, color = 'danger', visible = false},
        ui.row{
            gap = 12,
            ui.button{id = 'delete', text = {key = 'editor.delete'}, variant = 'destructive', visible = task ~= nil, onClick = function() self:askToDelete() end},
            ui.spacer{grow = 1},
            ui.button{id = 'cancel', text = {key = 'editor.cancel'}, onClick = function() self.presentation:dismiss() end},
            ui.button{id = 'save', text = {key = 'editor.save'}, variant = 'primary', onClick = function() self:save() end},
        },
    }
end

function Editor:save()
    local name = self.gui:get('name').value
    if name == '' then
        self.gui:set('problem', {visible = true})
        self.gui:command('name', 'focus')
        return
    end

    Tasks.put(self.index, name)
    self.presentation:dismiss()
end

function Editor:askToDelete()
    ui.presentAlert{
        title = localization.text('editor.ask'),
        actions = {{id = 'keep', text = localization.text('editor.keep'), role = 'cancel'}, {id = 'delete', text = localization.text('editor.delete'), role = 'destructive'}},
        owner = self,
        onDismiss = function(event)
            if event.result == 'delete' then
                Tasks.remove(self.index)
                self.presentation:dismiss()
            end
        end,
    }
end

return Editor
