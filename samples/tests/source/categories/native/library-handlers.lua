-- The test library receives `HaylenNativeApi` from its init function, registers bridge handlers with it and sends events from a thread of its own, and the calls it answers fail with typed errors, time out and get cancelled. On the web the plugin `native-test` answers the same handlers.
local haylen = require('haylen')
local native = require('haylen.native')
local bridge = require('haylen.bridge')
local ui = require('haylen.ui')

local Test = require('harness.test')
local Checks = require('categories.native.checks')
local nativeTest = require('native-test')

local LibraryHandlers = haylen.class('LibraryHandlers', Test)

local expect = Checks.expect

function LibraryHandlers:enter()
    self.checks = Checks(self.entry.code)
    self.cancelledCount = 0
    self.connections = {
        bridge.on(nativeTest.name('ready'), function(payload) self.ready = payload end),
        bridge.on(nativeTest.name('cancelled'), function() self.cancelledCount = self.cancelledCount + 1 end),
    }
    self:frame{
        hint = 'Run the checks again to see that they hold.',
        focus = 'run',
        content = {self.checks:view()},
        controls = {
            ui.button{id = 'run', text = 'Run the checks again', variant = 'primary', onClick = function() self:run() end},
            ui.label{text = LibraryHandlers.explanation(), color = 'textMuted', font = 'caption'},
        },
        code = "native.load('native-test', {init = 'native_test_haylen_init'})\nlocal promise = bridge.callAsync(nativeTest.name('wait'), nil, {timeout = 0.2})\nlocal _, _, failure = promise:await()\nprint(failure.code)",
    }
    self.checks:show(self.gui)
    self:run()
end

-- What answers the handlers here, with the names they have on this platform.
function LibraryHandlers.explanation()
    local names = string.format('"%s", "%s" and "%s"', nativeTest.name('echo'), nativeTest.name('fail'), nativeTest.name('wait'))
    if native.available() then
        return string.format('The function "native.load" calls "native_test_haylen_init" with the interface of the engine. The library registers %s with it, answers from its own threads, sends "%s" and hears when the app gives up a call.', names, nativeTest.name('ready'))
    end
    return string.format('The browser loads no native library, so the plugin "native-test" answers %s and sends "%s" in its place, the way the library answers from its own threads where "native.load" calls "native_test_haylen_init".', names, nativeTest.name('ready'))
end

function LibraryHandlers:exit()
    for _, connection in ipairs(self.connections) do
        connection:disconnect()
    end
    LibraryHandlers.super.exit(self)
end

-- The checks that need the handlers of the library, which fail together when it does not start.
LibraryHandlers.handlerChecks = {'An event from a thread of the library', 'An answer from a thread of the library', 'A typed error', 'A timeout', 'A cancel'}

function LibraryHandlers:run()
    self.ready = nil
    self.checks:clear()
    haylen.spawn(function()
        local checks = self.checks
        local started
        if native.available() then
            started = checks:run('The init function', function()
                native.load('native-test', {init = 'native_test_haylen_init'})
                return 'The function "native_test_haylen_init" registered the handlers of the library.'
            end)
        else
            started = checks:run('The init function', function()
                Checks.await(nativeTest.call('init'))
                return 'The page stands in for the library.'
            end)
        end
        if not started then
            checks:failEach(LibraryHandlers.handlerChecks, 'The library did not start, so no handler answered.')
            return
        end

        checks:run('An event from a thread of the library', function()
            if not Checks.waitFor(function() return self.ready ~= nil end, 2) then
                error('The event "' .. nativeTest.name('ready') .. '" did not arrive within two seconds.', 0)
            end
            return 'The event "' .. nativeTest.name('ready') .. '" arrived from the library.'
        end)
        checks:run('An answer from a thread of the library', function()
            local echo = Checks.call(nativeTest.name('echo'), {word = 'hello'})
            expect(echo.thread, true, 'the thread flag')
            return 'The method "' .. nativeTest.name('echo') .. '" answered "' .. expect(echo.echo.word, 'hello', 'the echo') .. '".'
        end)
        checks:run('A typed error', function()
            local ok, failure = pcall(Checks.call, nativeTest.name('fail'))
            expect(ok, false, 'the success of "' .. nativeTest.name('fail') .. '"')
            expect(failure.data.reason, 'requested', 'the reason')
            return string.format('The call failed with the code "%s" and the reason "%s".', expect(failure.code, 'native_test_failure', 'the code'), failure.data.reason)
        end)
        checks:run('A timeout', function()
            local heard = self.cancelledCount
            local _, _, failure = bridge.callAsync(nativeTest.name('wait'), nil, {timeout = 0.2}):await()
            expect(failure and failure.code, 'timeout', 'the code')
            if not Checks.waitFor(function() return self.cancelledCount > heard end, 2) then
                error('The library heard nothing about the timeout.', 0)
            end
            return 'The call timed out after 0.2 seconds, and the library heard of it.'
        end)
        checks:run('A cancel', function()
            local heard = self.cancelledCount
            local cancellation = haylen.newCancellation()
            local promise = bridge.callAsync(nativeTest.name('wait'), nil, {cancel = cancellation})
            Checks.waitFor(function() return false end, 0.2)
            expect(promise:isDone(), false, 'whether the call settled before the cancel')
            cancellation:cancel()
            local _, _, failure = promise:await()
            expect(failure and failure.code, 'cancelled', 'the code')
            if not Checks.waitFor(function() return self.cancelledCount > heard end, 2) then
                error('The library heard nothing about the cancel.', 0)
            end
            return 'The cancel failed the call with the code "cancelled", and the library heard of it.'
        end)
    end, {owner = self})
end

return LibraryHandlers
