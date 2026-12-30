-- The apps of iOS, Mac Catalyst, tvOS and visionOS link `native-test-static` into the app, and the Apple backend writes a table of its symbols that `native.load` and `native.findSymbol` find, while Varn `ffi` calls it through `ffi.C`.
local ffi = require('ffi')
local haylen = require('haylen')
local native = require('haylen.native')
local ui = require('haylen.ui')

local Test = require('harness.test')
local Checks = require('categories.native.checks')
-- The C declarations of the test library, which calls through `ffi.C` need too.
require('categories.native.library')

local StaticLibrary = haylen.class('StaticLibrary', Test)

local expect = Checks.expect

StaticLibrary.code = [[
local lib = native.load('native-test-static')
print(ffi.string(lib.native_test_origin()))]]

function StaticLibrary:enter()
    self.results = Checks(self.entry.code)
    self:frame{
        hint = 'Run the checks again to see that they hold.',
        focus = 'run',
        content = {self.results:view()},
        controls = {
            ui.button{id = 'run', text = 'Run the checks again', variant = 'primary', onClick = function() self:run() end},
            ui.label{text = 'The "native" section of "haylen.json" links "native-test-static" into the apps of iOS, Mac Catalyst, tvOS and visionOS and lists the symbols Lua reaches, which the generated "HaylenAppNativeLibraries.cpp" keeps and adds. The function "native.load" returns "ffi.C" for a linked library, because its symbols are part of the app.', color = 'textMuted', font = 'caption'},
        },
    }
    self.results:show(self.gui)
    self:run()
end

-- The checks that need the linked library, which fail together when it is not linked.
StaticLibrary.libraryChecks = {'The symbol table', 'Text from the linked copy', 'Integers'}

function StaticLibrary:run()
    self.results:clear()
    haylen.spawn(function()
        local checks = self.results
        local lib
        if not checks:run('The linked library', function()
            lib = native.load('native-test-static')
            expect(lib, ffi.C, 'the namespace of the library')
            return 'The function "native.load" returned "ffi.C".'
        end) then
            checks:failEach(StaticLibrary.libraryChecks, 'The library is not linked into this player, so this check did not run.')
            return
        end
        checks:run('The symbol table', function()
            local address = native.findSymbol('native_test_origin')
            if address == nil then
                error('The function "native.findSymbol" found no "native_test_origin".', 0)
            end
            return 'The function "native.findSymbol" found "native_test_origin" at ' .. tostring(address) .. '.'
        end)
        checks:run('Text from the linked copy', function()
            return 'The call "native_test_origin()" returned "' .. expect(ffi.string(lib.native_test_origin()), 'static', 'the origin') .. '".'
        end)
        checks:run('Integers', function()
            return 'The call "native_test_add(2, 3)" returned ' .. expect(lib.native_test_add(2, 3), 5, 'the sum') .. '.'
        end)
    end, {owner = self})
end

function StaticLibrary:update(dt)
    StaticLibrary.super.update(self, dt)
    self:status(self.results:summary())
end

return StaticLibrary
