-- The function `bridge.plugins()` lists the plugins of `haylen.json` with their version and whether their native part runs on this platform, which the headless platform and any platform without the native part report as false.
local haylen = require('haylen')
local bridge = require('haylen.bridge')
local ui = require('haylen.ui')

local DemoTest = require('categories.plugins.demo-test')
local demo = require('native-demo')

local Info = haylen.class('Info', DemoTest)

Info.code = [[
for _, plugin in ipairs(bridge.plugins()) do
  print(plugin.id, plugin.version, plugin.native)
end]]

function Info:enter()
    local rows = {}
    for index, plugin in ipairs(bridge.plugins()) do
        rows[index] = {id = plugin.id, cells = {plugin.id, plugin.version, plugin.native and 'Runs here' or 'Not here'}}
    end
    self:frame{
        hint = 'Every other test of the category needs the native part that this one reports.',
        controls = {
            ui.label{text = 'The platform reports the plugins whose native part it loaded: the classes that "haylen-plugins.json" of the app names on Apple platforms and Android, the web modules that it names on the web, and the engine parts on Windows, on Linux and in the desktop player.', color = 'textMuted', font = 'caption'},
        },
        showcase = {
            ui.card{grow = 1, align = 'stretch', gap = 12,
                ui.label{text = 'The plugins of "haylen.json"', font = 'heading'},
                ui.table{id = 'plugins', columns = {{text = 'Plugin'}, {text = 'Version', width = 180}, {text = 'Native part', width = 220}}, rows = rows},
            },
        },
    }
    if self.native then
        self.results:set('native', 'pass', 'The native part of "' .. demo.id .. '" runs', string.format('The field "native" of "bridge.plugin(\'%s\')" is "true".', demo.id))
    end
end

return Info
