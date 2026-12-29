-- Embedded app: the test writes a small app package into its storage and runs it inside the project with "haylen.embedded", in a "runtimeView" that hands it the input of the player. A press on the view gives the app the focus, and while it has it the app hears every key and gamepad, while Escape, the cancel of a gamepad and the back button of the platform stay with the project. The app tells the project what it heard through its messages, which the checks show.
local embedded = require('haylen.embedded')
local haylen = require('haylen')
local storage = require('haylen.storage')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Test = require('harness.test')

local EmbeddedApp = haylen.class('EmbeddedApp', Test)

EmbeddedApp.folder = 'embedded-app'
EmbeddedApp.manifest = {name = 'Inside App', identifier = 'com.haylen.app.inside', design = {width = 640, height = 360, scaling = 'expand'}, clearColor = '#FF14324A'}
EmbeddedApp.main = [[
local embedded = require('haylen.embedded')
local input = require('haylen.input')
local ui = require('haylen.ui')
local window = require('haylen.window')

-- The app shows the last press or key that it heard and sends it to the app around it.
local App = {}

function App.heard(name, data, text)
    App.gui:set('heard', {text = text})
    embedded.send(name, data)
end

window.setTitle('Inside App')
App.gui = ui.mount(ui.column{align = 'center', gap = 20,
    ui.label{text = 'An app inside the test project', font = 'title'},
    ui.label{id = 'heard', text = 'Press here, then press a key'},
})
input.on('mouseDown', function(event) App.heard('press', {x = event.x, y = event.y}, string.format('Heard a press at %.0f, %.0f', event.x, event.y)) end)
input.on('touchBegan', function(event)
    local finger = event.touches[1]
    App.heard('press', {x = finger.x, y = finger.y}, string.format('Heard a finger at %.0f, %.0f', finger.x, finger.y))
end)
input.on('keyDown', function(event) App.heard('key', {key = event.key}, 'Heard the key ' .. event.key) end)
embedded.send('ready', {})
]]

EmbeddedApp.code = [[
local app = embedded.newRuntime(storage.root() .. '/embedded-app', {owner = self})
app:on('message', function(name, data) self:heard(name, data) end, {owner = self})
app:start()
ui.runtimeView{runtime = app.id, grow = 1, keys = {'escape'}, actions = {'uiCancel'},
    onKey = function(event) self:cancel() end, onAction = function(event) self:cancel() end}]]

function EmbeddedApp:enter()
    self.results = Results(self.entry.code)
    self.focused = false
    self.hadFocus = false
    storage.writeJson(EmbeddedApp.folder .. '/haylen.json', EmbeddedApp.manifest)
    storage.writeText(EmbeddedApp.folder .. '/source/main.lua', EmbeddedApp.main)
    self.app = embedded.newRuntime(storage.root() .. '/' .. EmbeddedApp.folder, {owner = self})
    self.app:on('message', function(name, data) self:heard(name, data) end, {owner = self})
    self.app:on('error', function(report) self.results:set('start', 'fail', 'The app starts inside the view', report.message) end, {owner = self})

    -- Escape, the cancel of a gamepad and the Menu button of a remote stay with the project, which goes back to the list with them, as it does with the back button of the platform.
    local view = ui.runtimeView{id = 'app', runtime = self.app.id, grow = 1, align = 'stretch', keys = {'escape'}, actions = {'uiCancel'},
        onKey = function(event) self:leave(event.down) end,
        onAction = function(event) self:leave(event.down) end,
    }
    self:frame{
        hint = 'Press the app on the left, which takes the focus, then press a key, which reaches the app. "Give the focus back" moves the focus to the project again, and Escape goes back to the list wherever the focus is.',
        fixed = true,
        content = {ui.row{grow = 1, gap = 24, align = 'stretch',
            view,
            ui.column{width = 520, gap = 16, align = 'stretch',
                self.results:view('What the app heard'),
                ui.button{id = 'project', text = 'Give the focus back', onClick = function() self.gui:command('back', 'focus') end},
            },
        }},
    }
    self.results:show(self.gui)
    self.results:set('start', 'waiting', 'The app starts inside the view', 'The app starts.')
    self.results:set('press', 'waiting', 'A press on the view reaches the app', 'Press the app on the left.')
    self.results:set('focus', 'waiting', 'The app takes the focus', 'Press the app or move the focus onto it.')
    self.results:set('key', 'waiting', 'Keys reach the app', 'Press a key while the app has the focus.')
    self.results:set('leave', 'waiting', 'The focus comes back to the project', 'Press "Give the focus back" once the app has the focus.')
    self.app:start()
end

function EmbeddedApp:leave(down)
    if down then
        self:cancel()
    end
end

function EmbeddedApp:heard(name, data)
    if name == 'ready' then
        self:log('The app runs at %.0f by %.0f points of the view.', self.app.width, self.app.height)
        self.results:set('start', 'pass', 'The app starts inside the view', 'The app runs and sent its first message.')
    elseif name == 'press' then
        self:log('The app heard a press at %.0f, %.0f of its window.', data.x, data.y)
        self.results:set('press', 'pass', 'A press on the view reaches the app', 'The app heard a press on its window.')
    elseif name == 'key' then
        self.results:set('key', 'pass', 'Keys reach the app', string.format('The app heard the key "%s".', data.key))
    end
end

-- Follows the focus of the app, which the view gives it while the view has the focus and takes back once the focus leaves the view.
function EmbeddedApp:update(dt)
    EmbeddedApp.super.update(self, dt)
    local focused = self.app.focused
    if focused == self.focused then
        return
    end
    self.focused = focused
    if focused then
        self.hadFocus = true
        self.results:set('focus', 'pass', 'The app takes the focus', 'The app hears the keys and the gamepads of the player.')
    elseif self.hadFocus then
        self.results:set('leave', 'pass', 'The focus comes back to the project', 'The app let go of its keys, buttons and fingers.')
    end
end

return EmbeddedApp
