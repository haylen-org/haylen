local localization = require('haylen.localization')
local preferences = require('haylen.preferences')
local storage = require('haylen.storage')
local ui = require('haylen.ui')
local person = require('test-person')
local Tasks = require('data.tasks')

-- The test of the app, which uses it as a person does: it writes two tasks, finishes one, deletes the other, and changes the look and the language.
local Checks = {}

function Checks.play(app)
    storage.remove(Tasks.path)
    preferences.remove('look')

    local list = person.wait('the list', function() return app.list and app.list.gui and app.list end)
    Checks.open(list, 'add')
    person.click(list.editor.gui, 'save')
    person.wait('the problem of an empty name', function() return list.editor.gui:get('problem').visible end)
    Checks.name(list, 'Water', 1)
    Checks.open(list, 'add')
    Checks.name(list, 'Bread', 2)
    person.expect(Tasks.items[1].name == 'Water' and Tasks.items[2].name == 'Bread', 'The tasks do not hold what was typed.')

    person.click(list.gui, 'done-1')
    person.wait('the finished task', function() return Tasks.left() == 1 end)
    person.expect(storage.readJson(Tasks.path)[1].done, 'The finished task is not saved.')

    Checks.change(app)

    person.click(app.frame, 'tab-tasks')
    Checks.open(list, 'change-2')
    person.click(list.editor.gui, 'delete')
    person.wait('the question before the task goes', function() return #ui.presentations() == 2 end)
    person.frames(20)
    -- The first direction after the mouse only shows where the focus is, and the second one moves it.
    person.press('right')
    person.press('right')
    person.press('enter')
    person.wait('the deleted task', function() return #Tasks.items == 1 end)
end

-- Opens the sheet of a task with the button.
function Checks.open(list, button)
    local before = list.editor
    person.click(list.gui, button)
    person.wait('the sheet of a task', function() return list.editor ~= before and list.editor.gui end)
end

-- Names the task of the open sheet and saves it, which closes the sheet.
function Checks.name(list, name, count)
    person.type(list.editor.gui, 'name', name)
    person.click(list.editor.gui, 'save')
    person.wait('the task ' .. name, function() return #Tasks.items == count end)
    person.wait('the list without a sheet', function() return #ui.presentations() == 0 end)
end

-- Changes the look and the language in the settings.
function Checks.change(app)
    person.click(app.frame, 'tab-settings')
    person.wait('the settings', function() return app.settings.gui end)
    person.click(app.settings.gui, 'light')
    person.wait('the light look', function() return preferences.get('look') == 'light' end)
    person.click(app.settings.gui, 'portuguese')
    person.wait('the other language', function() return localization.language() == 'pt-BR' end)
    person.expect(localization.text('tasks.left', {count = 2}) == 'Faltam 2 tarefas', 'The text of two tasks is wrong.')
end

return Checks
