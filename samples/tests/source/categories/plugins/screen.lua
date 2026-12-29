-- The plugin opens a screen of its own, a UIKit controller or an AppKit sheet on Apple platforms, an AndroidX activity on Android, a popup page on the web and a native window over the window of the app on the desktops, and its answer reaches the call. Apple platforms add the same question in SwiftUI. The engine covers the app before the screen shows, so the app is inactive, halted and muted, and it draws nothing under the opaque screen. A second screen fails with `busy` while one shows, and a task of the app gives a screen up while it shows, which closes it. That task waits on the clock of the event loop, which goes on under the screen, since the timers of a halted app stand still. A screen whose app restarts before it ends, the redirect screen of the web, whose page loads again, and the screen of an Android app whose process ended under it reach the next app as `screenRestored` with the state the app gave.
local async = require('async')
local events = require('haylen.events')
local haylen = require('haylen')
local bridge = require('haylen.bridge')
local ui = require('haylen.ui')

local DemoTest = require('categories.plugins.demo-test')
local demo = require('native-demo')

local Screen = haylen.class('Screen', DemoTest)

Screen.code = [[
local answer, message = demo.openScreenAsync({state = {level = 3}}):await()
demo.on('screenRestored', function(ending)
  print(ending.state.level, ending.result)
end)]]

Screen.apple = {ios = true, tvos = true, macos = true}

-- The restored end outlives the scene, because a retained event reaches only the listener that connects first.
Screen.restored = nil

Screen.rows = {
    {key = 'result', name = 'The screen answers the call', waiting = 'Open the screen and confirm or decline it.'},
    {key = 'covered', name = 'The app is covered while the screen shows', waiting = 'Open the screen to see the cover.'},
    {key = 'busy', name = 'A second screen fails with "busy"', waiting = 'Open the screen to try a second one.'},
    {key = 'cancel', name = 'A cancel closes the screen', waiting = 'Cancel after a second.'},
    {key = 'restored', name = 'The next app hears "screenRestored"', waiting = 'Restart under it, answer the screen and open this test again.'},
    {key = 'redirect', name = 'The redirect comes back as "screenRestored"', waiting = 'Open by redirect, answer the page and open this test again.'},
    {key = 'swiftUI', name = 'The SwiftUI screen answers the call', waiting = 'Open in SwiftUI and answer or close it.'},
}

function Screen:enter()
    events.on('appInactive', function() self:covered() end, {owner = self})
    events.on('appActive', function() self:uncovered() end, {owner = self})
    self:frame{
        hint = 'Open the screen and answer it, then restart under it. The menu offers this test again after the restart.',
        checksTitle = 'Screens of the plugin',
        focus = 'open',
        controls = {
            ui.button{id = 'open', text = 'Open the screen', variant = 'primary', onClick = function() self:open() end},
            ui.button{id = 'cancel', text = 'Cancel after a second', onClick = function() self:cancelLater() end},
            ui.button{id = 'restart', text = 'Restart under it', onClick = function() self:openAndRestart() end},
            ui.button{id = 'redirect', text = 'Open by redirect', enabled = haylen.platform == 'web', onClick = function() self:openRedirect() end},
            ui.button{id = 'swiftUI', text = 'Open in SwiftUI', enabled = Screen.apple[haylen.platform] ~= nil, onClick = function() self:openSwiftUI() end},
            ui.label{text = 'Each platform opens its own kind of screen: a UIKit controller or an AppKit sheet, an AndroidX activity, a popup page of the browser or a window over the app. Only the web opens by redirect, and only Apple platforms open SwiftUI.', color = 'textMuted', font = 'caption'},
        },
    }
    if not self.native then
        return
    end
    for _, row in ipairs(Screen.rows) do
        self.results:set(row.key, 'waiting', row.name, row.waiting)
    end
    if haylen.platform ~= 'web' then
        self.results:set('redirect', 'skip', Screen.rows[6].name, 'Only the web opens a screen by redirect.')
    end
    if not Screen.apple[haylen.platform] then
        self.results:set('swiftUI', 'skip', Screen.rows[7].name, 'Only Apple platforms open the SwiftUI screen.')
    end
    self.connection = demo.on('screenRestored', function(ending)
        Screen.restored = ending
        self:showRestored()
    end)
    self:showRestored()
end

function Screen:exit()
    if self.connection then
        self.connection:disconnect()
    end
    Screen.super.exit(self)
end

function Screen:open()
    self:act(function()
        local name = Screen.rows[1].name
        self.results:set('result', 'waiting', name, 'The screen shows. Confirm or decline it.')
        self.watch = {renders = 0, updates = 0}
        local promise = demo.openScreenAsync({state = {test = 'screen', openedAt = os.date('%H:%M:%S')}})
        self:openSecond()

        local answer, _, failure = promise:await()
        if failure and failure.code == 'cancelled' then
            self.results:set('result', 'info', name, 'The person closed the screen without an answer, which the call hears as "cancelled": ' .. failure.message)
            return
        elseif failure then
            self.results:failure('result', name, failure)
            if failure.code == 'unsupported' then
                self.watch = nil
                self.results:set('covered', 'skip', Screen.rows[2].name, 'No screen shows on this platform yet.')
            end
            return
        end
        self.results:set('result', 'pass', name, string.format('The person %s through "%s" in %s.', answer.confirmed and 'confirmed' or 'declined', answer.via, answer.language))
    end)
end

-- The first screen shows from the moment the app asked for it, so a second one fails at once.
function Screen:openSecond()
    self:act(function()
        local _, _, busy = demo.openScreenAsync():await()
        if busy and busy.code == 'busy' then
            self.results:set('busy', 'pass', Screen.rows[3].name, busy.message)
        elseif busy and busy.code == 'unsupported' then
            self.results:set('busy', 'skip', Screen.rows[3].name, 'No screen shows on this platform yet.')
        else
            self.results:set('busy', 'fail', Screen.rows[3].name, 'The second screen did not fail with "busy": "' .. tostring(busy and busy.code) .. '".')
        end
    end)
end

function Screen:cancelLater()
    self:act(function()
        local name = Screen.rows[4].name
        self.results:set('cancel', 'waiting', name, 'The screen shows and closes after a second.')
        local cancellation = haylen.newCancellation()
        local cancelled = false
        self:act(function()
            async.sleep(1000):await()
            cancelled = true
            cancellation:cancel()
        end)

        local _, _, failure = demo.openScreenAsync({cancel = cancellation}):await()
        if not cancelled then
            if failure then
                self.results:failure('cancel', name, failure)
            else
                self.results:set('cancel', 'fail', name, 'The screen ended before the cancel.')
            end
            return
        end
        DemoTest.waitFor(function() return not haylen.appCovered() end, 5)
        self.results:set('cancel', failure.code == 'cancelled' and not haylen.appCovered() and 'pass' or 'fail', name, string.format('The call failed with "%s", and the cover ended once the screen was gone.', tostring(failure.code)))
    end)
end

-- The app restarts a second after the screen covered it, from a task of the halted app, and the screen keeps showing and covers the next app, whose `screenRestored` listener receives the answer.
function Screen:openAndRestart()
    self:act(function()
        local name = Screen.rows[5].name
        self.results:set('restored', 'waiting', name, 'The app restarts under the screen. Answer it and open this test again.')
        local promise = demo.openScreenAsync({state = {test = 'screen', restartedAt = os.date('%H:%M:%S')}})
        self:act(function()
            while not (promise:isDone() or bridge.screenShowing() and haylen.appCovered()) do
                async.sleep(10):await()
            end
            async.sleep(1000):await()
            if not promise:isDone() then
                haylen.requestRestart()
            end
        end)

        local _, _, failure = promise:await()
        if failure then
            self.results:failure('restored', name, failure)
        else
            self.results:set('restored', 'info', name, 'The person answered before the app restarted. Try again and answer after the restart.')
        end
    end)
end

-- The page leaves for the confirm page of the plugin, so nothing after the redirect runs in this app.
function Screen:openRedirect()
    self:act(function()
        if haylen.platform ~= 'web' then
            self.results:set('redirect', 'skip', Screen.rows[6].name, 'Only the web opens a screen by redirect.')
            return
        end
        local _, _, failure = demo.openRedirectScreenAsync({state = {test = 'screen', redirectedAt = os.date('%H:%M:%S')}}):await()
        if failure then
            self.results:failure('redirect', Screen.rows[6].name, failure)
        end
    end)
end

-- The SwiftUI screen lets the app show through, as a sheet over it on iOS, iPadOS and tvOS, where a swipe closes it too. It answers like the confirm screen, and its Close button ends it, which the call hears as `cancelled`.
function Screen:openSwiftUI()
    self:act(function()
        local name = Screen.rows[7].name
        self.results:set('swiftUI', 'waiting', name, 'The SwiftUI screen shows. Answer or close it.')
        local answer, _, failure = demo.openSwiftUIScreenAsync({opaque = false}):await()
        if failure and failure.code == 'noHandler' then
            self.results:set('swiftUI', 'skip', name, 'Only Apple platforms open the SwiftUI screen.')
        elseif failure and failure.code == 'cancelled' then
            self.results:set('swiftUI', 'pass', name, 'The person closed the SwiftUI screen, and the call failed with "cancelled": ' .. failure.message)
        elseif failure then
            self.results:failure('swiftUI', name, failure)
        else
            self.results:set('swiftUI', 'pass', name, string.format('The person %s through "%s" in %s.', answer.confirmed and 'confirmed' or 'declined', answer.via, answer.language))
        end
    end)
end

-- The state tells which way the screen came back: a restart under the screen or a redirect.
function Screen:showRestored()
    local restored = Screen.restored
    if not restored then
        return
    end
    local row = restored.state and restored.state.redirectedAt and Screen.rows[6] or Screen.rows[5]
    local ending = restored.result and string.format('%s through "%s"', restored.result.confirmed and 'confirmed' or 'declined', restored.result.via) or string.format('failed with "%s"', tostring(restored.error.code))
    self.results:set(row.key, restored.state and restored.state.test == 'screen' and 'pass' or 'fail', row.name, string.format('The screen "%s" ended after the app started again: %s, with the state %s.', restored.screen, ending, DemoTest.json(restored.state)))
end

-- The engine covers the app before the screen shows, and the listener sees the cover already.
function Screen:covered()
    if self.watch and not self.watch.started then
        self.watch.started = true
        self.watch.covered = haylen.appCovered()
        self.watch.showing = bridge.screenShowing()
        self.watch.halted = haylen.halted()
    end
end

function Screen:uncovered()
    local watch = self.watch
    if not watch or not watch.started or watch.ended then
        return
    end
    watch.ended = true
    local passed = watch.covered and watch.showing and watch.halted and watch.renders == 0 and watch.updates == 0
    self.results:set('covered', passed and 'pass' or 'fail', Screen.rows[2].name, string.format('The values of "appCovered" "%s", "screenShowing" "%s" and "halted" "%s" when "appInactive" arrived, with %d frames drawn and %d updates while the opaque screen showed.', tostring(watch.covered), tostring(watch.showing), tostring(watch.halted), watch.renders, watch.updates))
end

-- Only the frames under the screen count, since on Android the app runs a few frames without the focus between the end of the screen and `appActive`.
function Screen:underScreen()
    local watch = self.watch
    return watch ~= nil and watch.started and not watch.ended and haylen.appCovered()
end

function Screen:update(dt)
    Screen.super.update(self, dt)
    if self:underScreen() then
        self.watch.updates = self.watch.updates + 1
    end
end

function Screen:render()
    Screen.super.render(self)
    if self:underScreen() then
        self.watch.renders = self.watch.renders + 1
    end
end

return Screen
