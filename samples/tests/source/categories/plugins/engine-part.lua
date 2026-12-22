-- The engine part of "native-demo", a plugin of the engine contract that every app of the plugin links in and the desktop player and the headless player load from the list of "--plugins". It registers the type "native-demo.Engine" as the engine starts it, so the type registry of the engine shows that the part runs wherever the plugin does, and answers the method "native-demo.engineInfo" through the bridge on every platform, built from its source or from the binaries of "haylen plugin package".
local haylen = require('haylen')
local types = require('haylen.types')
local ui = require('haylen.ui')
local demo = require('native-demo')

local Results = require('harness.results')
local Test = require('harness.test')

local EnginePart = haylen.class('EnginePart', Test)

EnginePart.typeName = 'native-demo.Engine'

EnginePart.code = [[
local types = require('haylen.types')
local demo = require('native-demo')

local engine = types.describe('native-demo.Engine')
print(engine.name, engine.category, #engine.properties, #engine.methods)
local answer = demo.engineInfoAsync():await()
print(answer.part, answer.language)]]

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

return EnginePart
