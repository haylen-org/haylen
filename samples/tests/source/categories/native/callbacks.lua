-- Lua functions that the test library calls during a call, at the next frame and from a thread of its own, through Varn `ffi` and `haylen.native`. The browser has no native callbacks, so there the page sends the same report as an event.
local ffi = require('ffi')
local haylen = require('haylen')
local native = require('haylen.native')
local bridge = require('haylen.bridge')
local ui = require('haylen.ui')

local Test = require('harness.test')
local Checks = require('categories.native.checks')
local library = require('categories.native.library')
local nativeTest = require('native-test')

local Callbacks = haylen.class('Callbacks', Test)

Callbacks.report = 'void (int32_t value, const uint8_t data[size], size_t size)'

local expect = Checks.expect

function Callbacks:enter()
    self.results = Checks(self.entry.code)
    self:frame{
        hint = 'Run the checks again to see that they hold.',
        focus = 'run',
        content = {self.results:view()},
        controls = {
            ui.button{id = 'run', text = 'Run the checks again', variant = 'primary', onClick = function() self:run() end},
            ui.label{text = 'A callback of "native.callback" copies its arguments and runs the Lua function on the frame thread, during the call or at the next frame. A callback of "ffi.cast" runs at once, so only native code on the frame thread may call it.', color = 'textMuted', font = 'caption'},
        },
        code = "local report = native.callback(\n  'void (int32_t value, const uint8_t data[size], size_t size)',\n  function(value, data, size) print(value, #data) end)\nlib.native_test_report_later(report.pointer, 42)",
    }
    self.results:show(self.gui)
    self:run()
end

-- Callbacks live until they are released, so the ones of the previous run go before new ones take their place.
function Callbacks:run()
    self:releaseCallbacks()
    self.results:clear()
    haylen.spawn(function()
        if native.supported() then
            self:runLibrary()
        else
            self:runPage()
        end
    end, {owner = self})
end

-- The checks that need the library, which fail together when it does not load.
Callbacks.libraryChecks = {'A callback of "ffi.cast" during the call', 'A frame callback during the call', 'A callback at the next frame', 'A callback from a thread of the library', 'Bytes bounded by a length'}

function Callbacks:runLibrary()
    local checks = self.results
    local lib
    if not checks:run('Load the library', function()
        lib = library.load()
        return 'The function "native.load" returned ' .. tostring(lib) .. '.'
    end) then
        checks:failEach(Callbacks.libraryChecks, 'The library did not load, so no callback ran.')
        return
    end
    local visits = {}
    local function visitor(prefix)
        return function(index, label)
            visits[#visits + 1] = prefix .. index .. (type(label) == 'string' and label or ffi.string(label))
        end
    end

    checks:run('A callback of "ffi.cast" during the call', function()
        self.cast = ffi.cast('NativeTestVisitor', visitor('ffi '))
        lib.native_test_visit(2, self.cast)
        return 'Visited "' .. expect(table.concat(visits, '", "'), 'ffi 0zero", "ffi 1one', 'the visits') .. '".'
    end)
    checks:run('A frame callback during the call', function()
        visits = {}
        self.atOnce = native.callback('void (int32_t index, const char* label)', visitor('frame '), {thread = 'frame'})
        lib.native_test_visit(2, self.atOnce.pointer)
        return 'Visited "' .. expect(table.concat(visits, '", "'), 'frame 0zero", "frame 1one', 'the visits') .. '".'
    end)
    checks:run('A callback at the next frame', function()
        visits = {}
        self.later = native.callback('void (int32_t index, const char* label)', visitor('next '))
        local frame = haylen.frameIndex()
        lib.native_test_visit(2, self.later.pointer)
        expect(#visits, 0, 'the visits during the call')
        Checks.waitFor(function() return #visits == 2 end, 1)
        expect(table.concat(visits, '", "'), 'next 0zero", "next 1one', 'the visits of the next frame')
        return string.format('Visited "%s" at frame %d after the call at frame %d.', table.concat(visits, '", "'), haylen.frameIndex(), frame)
    end)

    local report
    checks:run('A callback from a thread of the library', function()
        self.reporter = native.callback(Callbacks.report, function(value, data, size) report = {value = value, data = data, size = size} end)
        lib.native_test_report_later(self.reporter.pointer, 42)
        if not Checks.waitFor(function() return report ~= nil end, 2) then
            error('No report arrived within two seconds.', 0)
        end
        return 'The thread of the library reported ' .. expect(report.value, 42, 'the value') .. ' on the frame thread.'
    end)
    checks:run('Bytes bounded by a length', function()
        if report == nil then
            error('No report arrived.', 0)
        end
        expect(report.size, 4, 'the size')
        local hex = expect(report.data, '\1\2\3\4', 'the bytes'):gsub('.', function(byte) return string.format('%02x ', byte:byte()) end)
        return 'Received the bytes ' .. hex:sub(1, -2) .. '.'
    end)
end

function Callbacks:runPage()
    local checks = self.results
    local report
    checks:run('A report from the page', function()
        local connection = bridge.on('native-test.report', function(payload) report = payload end, {owner = self})
        Checks.await(nativeTest.callAsync('reportLater', {value = 42}))
        local arrived = Checks.waitFor(function() return report ~= nil end, 2)
        connection:disconnect()
        if not arrived then
            error('No report arrived within two seconds.', 0)
        end
        return 'The page reported ' .. expect(report.value, 42, 'the value') .. ' through an event.'
    end)
    checks:run('The bytes of the report', function()
        return 'Received the bytes ' .. expect(table.concat(report.data, ' '), '1 2 3 4', 'the bytes') .. '.'
    end)
    checks:skip('Callbacks of the library', 'The browser has no native callbacks, so the callbacks of "ffi.cast", during the call and at the next frame, run only where native libraries load.')
end

function Callbacks:releaseCallbacks()
    for _, name in ipairs({'atOnce', 'later', 'reporter'}) do
        if self[name] then
            self[name]:release()
            self[name] = nil
        end
    end
end

function Callbacks:exit()
    self:releaseCallbacks()
    Callbacks.super.exit(self)
end

function Callbacks:update(dt)
    Callbacks.super.update(self, dt)
    self:status(self.results:summary())
end

return Callbacks
