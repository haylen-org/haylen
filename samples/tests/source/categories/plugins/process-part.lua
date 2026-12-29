-- The process part of "native-demo", a plugin of the process scope that the "processEntry" of the "engine" part of its "plugin.json" names in the library of the engine part. It starts once with the process before the first app and outlives every engine, and its service "native-demo.Engines" counts the engines that start in the process, so the engine part tells which engine of the process runs the app and a restart in the same process makes the number grow.
local haylen = require('haylen')
local plugins = require('haylen.plugins')
local ui = require('haylen.ui')
local demo = require('native-demo')

local Results = require('harness.results')
local Test = require('harness.test')

local ProcessPart = haylen.class('ProcessPart', Test)

-- The button starts the app again, which would start the automatic run again.
ProcessPart.skipped = {'Restart the app'}

ProcessPart.code = [[
local plugins = require('haylen.plugins')
local demo = require('native-demo')

for _, plugin in ipairs(plugins.list()) do
    if plugin.id == 'native-demo' then
        print(plugin.scope, plugin.started)
    end
end
local answer = demo.engineInfoAsync():await()
print('Engine ' .. answer.engine .. ' of the process')]]

function ProcessPart:init(entry)
    ProcessPart.super.init(self, entry)
    self.results = Results(entry.code)
end

function ProcessPart:enter()
    local rows = {}
    local scopes = {}
    for _, plugin in ipairs(plugins.list()) do
        if plugin.id == 'native-demo' then
            scopes[plugin.scope] = plugin.started
            table.insert(rows, {id = plugin.scope, cells = {plugin.scope, plugin.started and 'Started' or 'Not started'}})
        end
    end
    self:frame{
        hint = 'Restart the app and open this test again: the process part keeps its count, so the number of the engine grows.',
        controls = {
            ui.label{text = 'The library of the engine part brings a second plugin of the same id with the process scope, which the "processEntry" of "parts.engine" names.', color = 'textMuted', font = 'caption'},
            ui.button{id = 'restart', text = 'Restart the app', onClick = function() haylen.requestRestart() end},
        },
        content = {
            ui.row{grow = 1, gap = 24, align = 'stretch',
                ui.card{grow = 1, align = 'stretch', gap = 12,
                    ui.label{text = 'The plugins "native-demo"', font = 'heading'},
                    ui.table{id = 'scopes', columns = {{text = 'Scope', width = 220}, {text = 'State'}}, rows = rows},
                },
                self.results:view(nil, {grow = 0, width = 620}),
            },
        },
    }
    self.results:show(self.gui)

    local both = scopes.process == true and scopes.engine == true
    self.results:set('scopes', both and 'pass' or 'fail', 'Both parts of "native-demo" started', both and 'The engine lists the plugin of the process scope that it inherits and the plugin of its own scope.' or 'The engine does not list a started plugin "native-demo" in each scope, so the app did not link the process part or the engine did not start it.')
    self:count()
end

-- The engine part counted its start with the service of the process part as the engine started it.
function ProcessPart:count()
    local name = 'The process part counts the engines of the process'
    self.results:set('counted', 'waiting', name, 'Calling "native-demo.engineInfo".')
    haylen.spawn(function()
        local answer, _, failure = demo.engineInfoAsync():await()
        if failure then
            self.results:failure('counted', name, failure)
            return
        end
        local counted = type(answer.engine) == 'number' and answer.engine >= 1
        self.results:set('counted', counted and 'pass' or 'fail', name, string.format('The app runs in engine %s of the process.', tostring(answer.engine)))
    end, {owner = self})
end

return ProcessPart
