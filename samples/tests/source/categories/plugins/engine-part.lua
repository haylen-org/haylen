-- The engine part of "native-demo", a plugin of the engine contract that every app of the plugin links in and the desktop player and the headless player load from the list of "--plugins". It registers the type "native-demo.Engine" as the engine starts it, so the type registry of the engine shows that the part runs wherever the plugin does, and answers the methods "native-demo.engineInfo" and "native-demo.windowHandles" through the bridge on every platform, built from its source or from the binaries of "haylen plugin package". The second one names the native window that the engine hands the part, which is the one of the system on every platform with a window.
local haylen = require('haylen')
local types = require('haylen.types')
local ui = require('haylen.ui')
local demo = require('native-demo')

local Results = require('harness.results')
local Test = require('harness.test')

local EnginePart = haylen.class('EnginePart', Test)

EnginePart.typeName = 'native-demo.Engine'

-- The native handles of the window that the engine hands native code, by the window system.
EnginePart.windows = {
    none = {},
    appKit = {'window', 'view'},
    uiKit = {'window', 'view', 'viewController', 'scene'},
    android = {'window', 'activity', 'javaVm'},
    win32 = {'window'},
    x11 = {'window', 'display'},
    wayland = {'window', 'display'},
    web = {'canvas'},
}

-- The window systems of each platform. The headless player opens no window.
EnginePart.systems = {
    headless = {none = true},
    macos = {appKit = true},
    ios = {uiKit = true},
    tvos = {uiKit = true},
    android = {android = true},
    windows = {win32 = true},
    linux = {x11 = true, wayland = true},
    web = {web = true},
}

EnginePart.code = [[
local types = require('haylen.types')
local demo = require('native-demo')

local engine = types.describe('native-demo.Engine')
print(engine.name, engine.category, #engine.properties, #engine.methods)
local answer = demo.engineInfoAsync():await()
print(answer.part, answer.language)
local window = demo.windowHandlesAsync():await()
print(window.system, table.concat(window.handles, ', '))]]

function EnginePart:init(entry)
    EnginePart.super.init(self, entry)
    self.results = Results(entry.code)
end

function EnginePart:enter()
    local described = types.describe(EnginePart.typeName)
    local rows = {}
    if described then
        rows = {
            {id = 'name', cells = {'name', described.name}},
            {id = 'category', cells = {'category', described.category}},
            {id = 'base', cells = {'base', described.base or 'None'}},
            {id = 'properties', cells = {'properties', tostring(#described.properties)}},
            {id = 'methods', cells = {'methods', tostring(#described.methods)}},
        }
    end
    self:frame{
        hint = 'The engine part runs before any Lua of the app, so the type is there from the first frame.',
        controls = {
            ui.label{text = 'The plugin names its engine part in "parts.engine" of "plugin.json". The Apple, Android, web, Windows and Linux apps link it in and list its entry in "HaylenAppPlugins.cpp", and the desktop player and the headless player load it as a library.', color = 'textMuted', font = 'caption'},
        },
        content = {
            ui.row{grow = 1, gap = 24, align = 'stretch',
                ui.card{grow = 1, align = 'stretch', gap = 12,
                    ui.label{text = 'The type "' .. EnginePart.typeName .. '"', font = 'heading'},
                    ui.table{id = 'type', columns = {{text = 'Field', width = 220}, {text = 'Value'}}, rows = rows},
                },
                self.results:view(nil, {grow = 0, width = 620}),
            },
        },
    }
    self.results:show(self.gui)

    local name = 'The engine part of "native-demo" started'
    if not described then
        self.results:set('registered', 'fail', name, string.format('The type registry has no type "%s", so the app did not link the engine part or the engine did not start it.', EnginePart.typeName))
        return
    end
    self.results:set('registered', 'pass', name, string.format('The engine part registered the type "%s" as the engine started it.', described.name))
    local plain = described.category == 'object' and #described.properties == 0 and #described.methods == 0
    self.results:set('fields', plain and 'pass' or 'fail', 'The type holds what the engine part declares', string.format('The type is an "%s" with %d properties and %d methods.', described.category, #described.properties, #described.methods))
    self:answer()
    self:receiveWindow()
end

-- The handlers of the engine part answer before the native parts of the platform, so the answer comes from the C++ of the part on every platform.
function EnginePart:answer()
    local name = 'The engine part answers through the bridge'
    self.results:set('answered', 'waiting', name, 'Calling "native-demo.engineInfo".')
    haylen.spawn(function()
        local answer, _, failure = demo.engineInfoAsync():await()
        if failure then
            self.results:failure('answered', name, failure)
            return
        end
        local fromPart = answer.part == 'engine' and answer.language == 'C++'
        self.results:set('answered', fromPart and 'pass' or 'fail', name, string.format('The part "%s" in %s answered "native-demo.engineInfo".', tostring(answer.part), tostring(answer.language)))
    end, {owner = self})
end

-- The part reads the window through the service "haylen.platform.NativeHandles" of the contract, whose addresses only native code can use, so it answers with the names of the handles that it received.
function EnginePart:receiveWindow()
    local name = 'The engine part receives the window of the app'
    self.results:set('window', 'waiting', name, 'Calling "native-demo.windowHandles".')
    haylen.spawn(function()
        local answer, _, failure = demo.windowHandlesAsync():await()
        if failure then
            self.results:failure('window', name, failure)
            return
        end
        local expected = EnginePart.windows[answer.system]
        local known = EnginePart.systems[haylen.platform][answer.system]
        local handles = table.concat(answer.handles, ', ')
        local passed = known and handles == table.concat(expected, ', ')
        self.results:set('window', passed and 'pass' or 'fail', name, string.format('The window system is "%s". Handles: %s.', answer.system, handles == '' and 'none' or handles))
    end, {owner = self})
end

return EnginePart
