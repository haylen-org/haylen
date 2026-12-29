# 🗂️ An app with tabs, a sheet and an alert

A notebook has two tabs, a list of notes and the settings. A button opens a sheet that adds or changes a note, an alert asks before a note is deleted, and the settings switch between a dark and a light look. The notes and the look stay for the next start.

```lua
local haylen = require('haylen')
local preferences = require('haylen.preferences')
local scene = require('haylen.scene')
local storage = require('haylen.storage')
local ui = require('haylen.ui')

-- The controls take the size that they have in the apps of the system, on a phone and on a desktop.
ui.setScaleMode('physical')

local Notes = {path = 'data/notes.json'}
Notes.list = storage.exists(Notes.path) and storage.readJson(Notes.path) or {}

function Notes.save()
    storage.writeJson(Notes.path, Notes.list)
end

-- A screen builds its GUI once and changes it while it lives.
local Editor = haylen.class('Editor', ui.Screen)

function Editor:init(index, onDone)
    self.index, self.onDone = index, onDone
end

function Editor:build()
    return ui.column{
        padding = 24,
        gap = 16,
        ui.label{text = self.index and 'Change the note' or 'New note', font = 'heading'},
        ui.textField{id = 'text', value = Notes.list[self.index] or '', placeholder = 'What to remember', autofocus = true, onSubmit = function()
            self:finish()
        end},
        ui.row{
            gap = 12,
            ui.button{text = 'Delete', variant = 'destructive', visible = self.index ~= nil, onClick = function() self:askToDelete() end},
            ui.spacer{grow = 1},
            ui.button{text = 'Cancel', onClick = function() self.presentation:dismiss() end},
            ui.button{text = 'Save', variant = 'primary', onClick = function() self:finish() end},
        },
    }
end

function Editor:finish()
    local text = self.gui:get('text').value
    if text ~= '' then
        Notes.list[self.index or #Notes.list + 1] = text
        self:leave()
    end
end

function Editor:askToDelete()
    ui.presentAlert{
        title = 'Delete the note?',
        actions = {{id = 'keep', text = 'Keep', role = 'cancel'}, {id = 'delete', text = 'Delete', role = 'destructive'}},
        owner = self,
        onDismiss = function(event)
            if event.result == 'delete' then
                table.remove(Notes.list, self.index)
                self:leave()
            end
        end,
    }
end

function Editor:leave()
    Notes.save()
    self.onDone()
    self.presentation:dismiss()
end

local List = haylen.class('List', ui.Screen)

function List:build()
    return ui.column{
        padding = 24,
        gap = 16,
        ui.row{
            ui.label{text = 'Notes', font = 'title', grow = 1},
            ui.button{text = 'Add', variant = 'primary', onClick = function() self:edit(nil) end},
        },
        ui.scroll{grow = 1, ui.list{id = 'notes', items = self:rows(), onSelect = function(event)
            self:edit(tonumber(event.item))
        end}},
    }
end

function List:rows()
    local rows = {}
    for index, text in ipairs(Notes.list) do
        rows[index] = {id = tostring(index), text = text}
    end
    return rows
end

function List:edit(index)
    ui.present(Editor(index, function()
        self.gui:set('notes', {items = self:rows()})
    end), {style = 'sheet', detents = {'fit'}})
end

local Settings = haylen.class('Settings', ui.Screen)

function Settings:build()
    return ui.column{
        padding = 24,
        gap = 16,
        ui.label{text = 'Settings', font = 'title'},
        ui.toggle{text = 'Light look', checked = preferences.get('look', 'dark') == 'light', onChange = function(event)
            preferences.set('look', event.checked and 'light' or 'dark')
            preferences.save()
            ui.setTheme(preferences.get('look'))
        end},
    }
end

-- The frame holds the tab bar and an empty column where the screens go, so the bar is built once.
local App = {}

function App:enter()
    ui.setTheme(preferences.get('look', 'dark'))
    self.frame = ui.mount(ui.stack{
        style = {background = 'background'},
        ui.safeArea{ui.column{
            gap = 0,
            ui.column{id = 'middle', grow = 1},
            ui.row{
                padding = 12,
                gap = 12,
                ui.button{id = 'tab-notes', text = 'Notes', variant = 'toolbar', checked = true, grow = 1, onClick = function() self.tabs:select('notes') end},
                ui.button{id = 'tab-settings', text = 'Settings', variant = 'toolbar', grow = 1, onClick = function() self.tabs:select('settings') end},
            },
        }},
    }, {owner = self, placement = 'screen', sharedFocus = true})

    self.tabs = ui.newNavigationTabs{
        gui = self.frame,
        id = 'middle',
        selected = 'notes',
        owner = self,
        tabs = {
            {id = 'notes', root = function() return List() end},
            {id = 'settings', root = function() return Settings() end},
        },
    }
    self.tabs:on('change', function(event)
        self.frame:set('tab-' .. event.previous, {checked = false})
        self.frame:set('tab-' .. event.selected, {checked = true})
    end, {owner = self})
end

scene.push(App)
```

- The option `placement = 'screen'` with the color `background` of the theme paints the app to the edges of the screen, and `ui.safeArea` keeps its controls clear of a notch.
- The system back, Escape and a tap beside the sheet close it, without a line of code.
- The app wants `"orientation": "any"` and `"window": {"redraw": "onChange"}` in its `haylen.json`, so it turns with the phone and rests while nothing changes.

Read more in the [navigation guide](../ui/navigation.md), the [UI guide](../ui/ui.md) and the [reference of the navigation](../lua-api/ui.md#navigation).
