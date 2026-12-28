# ✅ A to-do list, an app of interface

A list of tasks takes new ones from a text field, checks and removes them, scrolls when it grows and keeps them in a file. It fills a phone and a wide window alike.

```lua
local scene = require('haylen.scene')
local storage = require('haylen.storage')
local ui = require('haylen.ui')

-- The controls take the size that they have in the apps of the system, on a phone and on a desktop.
ui.setScaleMode('physical')

local Tasks = {path = 'data/tasks.json'}

function Tasks:enter()
    self.items = storage.exists(self.path) and storage.readJson(self.path) or {}
    self.gui = ui.mount(ui.column{
        padding = 24,
        gap = 16,
        ui.label{text = 'My tasks', font = 'title'},
        ui.row{
            gap = 16,
            ui.textField{id = 'new', placeholder = 'What is there to do?', grow = 1, onSubmit = function(event)
                self:add(event.value)
            end},
            ui.button{text = 'Add', variant = 'primary', onClick = function()
                self:add(self.gui:get('new').value)
            end},
        },
        ui.label{id = 'left', color = 'textMuted'},
        ui.scroll{grow = 1, ui.column{id = 'rows', gap = 12}},
    }, {owner = self})
    self:show()
end

function Tasks:add(text)
    if text ~= '' then
        table.insert(self.items, {text = text, done = false})
        self.gui:set('new', {value = ''})
        self:changed()
    end
end

function Tasks:changed()
    storage.writeJson(self.path, self.items)
    self:show()
end

-- Values change with `set`, and a list whose rows changed takes new rows with `replaceChildren`.
function Tasks:show()
    local rows, left = {}, 0
    for index, item in ipairs(self.items) do
        left = left + (item.done and 0 or 1)
        rows[index] = ui.row{
            gap = 16,
            ui.checkbox{text = item.text, checked = item.done, grow = 1, onChange = function(event)
                item.done = event.checked
                self:changed()
            end},
            ui.button{text = 'Remove', onClick = function()
                table.remove(self.items, index)
                self:changed()
            end},
        }
    end
    self.gui:replaceChildren('rows', rows)
    self.gui:set('left', {text = left == 1 and '1 task left' or left .. ' tasks left'})
end

scene.push(Tasks)
```

- The layout does the work: `grow = 1` gives a node the free room, `gap` sets its children apart and `padding` keeps them from the edge.
- An app that only changes when the person acts saves energy with `"window": {"redraw": "onChange"}` in `haylen.json`.
- A list of thousands of rows is a [`collection`](../ui/ui.md#long-lists), and an app with several screens takes [tabs, sheets and alerts](tabs-and-sheets.md).

Read more in the [UI guide](../ui/ui.md), the [reference of `haylen.ui`](../lua-api/ui.md) and the [reference of `haylen.storage`](../lua-api/storage.md).
