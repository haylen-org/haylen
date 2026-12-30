-- The engine part of the plugin `native-test` adds bridge handlers through the contract and sends events from a thread of its own, which a page has none of, and the calls it answers fail with typed errors, time out and get cancelled, on every platform.
local haylen = require('haylen')
local bridge = require('haylen.bridge')
local ui = require('haylen.ui')

local Test = require('harness.test')
local Checks = require('categories.native.checks')

local LibraryHandlers = haylen.class('LibraryHandlers', Test)

local expect = Checks.expect

function LibraryHandlers:enter()
    self.results = Checks(self.entry.code)
    self.cancelledCount = 0
    self.connections = {
        bridge.on('native-test.echoed', function(payload) self.echoed = payload end),
        bridge.on('native-test.cancelled', function() self.cancelledCount = self.cancelledCount + 1 end),
    }
    self:frame{
        hint = 'Run the checks again to see that they hold.',
        focus = 'run',
        content = {self.results:view()},
        controls = {
            ui.button{id = 'run', text = 'Run the checks again', variant = 'primary', onClick = function() self:run() end},
            ui.label{text = LibraryHandlers.explanation(), color = 'textMuted', font = 'caption'},
        },
        code = "local promise = bridge.callAsync('native-test.wait', nil, {timeout = 0.2})\nlocal _, _, failure = promise:await()\nprint(failure.code)",
    }
    self.results:show(self.gui)
    self:run()
end

-- What answers the handlers on every platform.
function LibraryHandlers.explanation()
    return 'The engine part of the plugin "native-test" adds "native-test.echo", "native-test.fail" and "native-test.wait" through the contract as the engine starts it, answers from its own threads, or from the one of the frames in a browser, sends "native-test.echoed" from them and hears when the app gives up a call.'
end

function LibraryHandlers:exit()
    for _, connection in ipairs(self.connections) do
        connection:disconnect()
    end
    LibraryHandlers.super.exit(self)
end

function LibraryHandlers:run()
    self.echoed = nil
    self.results:clear()
    haylen.spawn(function()
        local checks = self.results
        checks:run('An answer from a thread of the part', function()
            local echo = Checks.call('native-test.echo', {word = 'hello'})
            expect(echo.thread, haylen.platform ~= 'web', 'the thread flag')
            return 'The method "native-test.echo" answered "' .. expect(echo.echo.word, 'hello', 'the echo') .. '".'
        end)
        checks:run('An event from a thread of the part', function()
            if not Checks.waitFor(function() return self.echoed ~= nil end, 2) then
                error('The event "native-test.echoed" did not arrive within two seconds.', 0)
            end
            return 'The event "native-test.echoed" arrived with "' .. expect(self.echoed.echo.word, 'hello', 'the echo') .. '".'
        end)
        checks:run('A typed error', function()
            local ok, failure = pcall(Checks.call, 'native-test.fail')
            expect(ok, false, 'the success of "native-test.fail"')
            expect(failure.data.reason, 'requested', 'the reason')
            return string.format('The call failed with the code "%s" and the reason "%s".', expect(failure.code, 'nativeTestFailure', 'the code'), failure.data.reason)
        end)
        checks:run('A timeout', function()
            local heard = self.cancelledCount
            local _, _, failure = bridge.callAsync('native-test.wait', nil, {timeout = 0.2}):await()
            expect(failure and failure.code, 'timeout', 'the code')
            if not Checks.waitFor(function() return self.cancelledCount > heard end, 2) then
                error('The engine part heard nothing about the timeout.', 0)
            end
            return 'The call timed out after 0.2 seconds, and the engine part heard of it.'
        end)
        checks:run('A cancel', function()
            local heard = self.cancelledCount
            local cancellation = haylen.newCancellation()
            local promise = bridge.callAsync('native-test.wait', nil, {cancel = cancellation})
            Checks.waitFor(function() return false end, 0.2)
            expect(promise:isDone(), false, 'whether the call settled before the cancel')
            cancellation:cancel()
            local _, _, failure = promise:await()
            expect(failure and failure.code, 'cancelled', 'the code')
            if not Checks.waitFor(function() return self.cancelledCount > heard end, 2) then
                error('The engine part heard nothing about the cancel.', 0)
            end
            return 'The cancel failed the call with the code "cancelled", and the engine part heard of it.'
        end)
    end, {owner = self})
end

return LibraryHandlers
