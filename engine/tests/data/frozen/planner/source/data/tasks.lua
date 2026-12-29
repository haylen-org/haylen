local events = require('haylen.events')
local storage = require('haylen.storage')

-- The tasks of the person, saved in the folder of the app after each change.
local Tasks = {path = 'data/tasks.json', items = {}}

function Tasks.load()
    Tasks.items = storage.exists(Tasks.path) and storage.readJson(Tasks.path) or {}
end

function Tasks.left()
    local left = 0
    for _, item in ipairs(Tasks.items) do
        left = left + (item.done and 0 or 1)
    end
    return left
end

function Tasks.put(index, name)
    if index then
        Tasks.items[index].name = name
    else
        table.insert(Tasks.items, {name = name, done = false})
    end
    Tasks.changed()
end

function Tasks.mark(index, done)
    Tasks.items[index].done = done
    Tasks.changed()
end

function Tasks.remove(index)
    table.remove(Tasks.items, index)
    Tasks.changed()
end

function Tasks.changed()
    storage.writeJson(Tasks.path, Tasks.items)
    events.emit('tasksChanged', {left = Tasks.left()})
end

return Tasks
