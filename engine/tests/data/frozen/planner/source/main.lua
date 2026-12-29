local haylen = require('haylen')
local preferences = require('haylen.preferences')
local scene = require('haylen.scene')
local ui = require('haylen.ui')
local Settings = require('screens.settings')
local TaskList = require('screens.task-list')
local Tasks = require('data.tasks')

-- The frame holds the bar of the tabs once, and the screens change in its middle.
local App = {}

function App:enter()
    Tasks.load()
    ui.setTheme(preferences.get('look', 'dark'))
    self.frame = ui.mount(ui.stack{
        style = {background = 'background'},
        ui.safeArea{ui.column{
            ui.column{id = 'middle', grow = 1},
            ui.row{padding = 12, gap = 12, self:tab('tasks', true), self:tab('settings', false)},
        }},
    }, {owner = self, placement = 'screen', sharedFocus = true})

    self.list, self.settings = TaskList(), Settings()
    self.tabs = ui.newNavigationTabs{
        gui = self.frame,
        id = 'middle',
        selected = 'tasks',
        owner = self,
        tabs = {{id = 'tasks', root = function() return self.list end}, {id = 'settings', root = function() return self.settings end}},
    }
    self.tabs:on('change', function(event)
        self.frame:set('tab-' .. event.previous, {checked = false})
        self.frame:set('tab-' .. event.selected, {checked = true})
    end, {owner = self})
end

function App:tab(name, checked)
    return ui.button{id = 'tab-' .. name, text = {key = 'tabs.' .. name}, variant = 'toolbar', checked = checked, grow = 1, onClick = function() self.tabs:select(name) end}
end

scene.push(App)

-- With the argument "check" the app runs its own test and quits.
if haylen.launchArguments()[1] == 'check' then
    require('test-person').play(function() require('checks').play(App) end)
end
