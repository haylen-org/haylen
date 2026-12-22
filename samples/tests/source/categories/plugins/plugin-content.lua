-- The assets of a plugin live in its folder `content/`, which the package carries in `plugins/<id>/content/`, and every asset path reaches them through the prefix `@<id>/`, in the app and in the plugin alike.
local assets = require('haylen.assets')
local haylen = require('haylen')
local ui = require('haylen.ui')

local DemoTest = require('categories.plugins.demo-test')
local demo = require('native-demo')

local PluginContent = haylen.class('PluginContent', DemoTest)

PluginContent.code = [[
local tides = assets.json('@native-demo/tides.json')
for _, path in ipairs(assets.list('@native-demo')) do
  print(path)
end]]

PluginContent.file = '@' .. demo.id .. '/tides.json'
PluginContent.unlisted = '@ocean-kit/tides.json'

function PluginContent:enter()
    local tides = assets.json(PluginContent.file)
    local rows = {}
    for index, tide in ipairs(tides.tides) do
        rows[index] = {id = 'tide-' .. index, cells = {tide.time, tide.kind == 'high' and 'High tide' or 'Low tide', string.format('%.1f m', tide.height)}}
    end
    self:frame{
        hint = 'The table comes from "tides.json" in the folder "content" of the plugin "native-demo".',
        controls = {
            ui.label{text = 'A plugin brings models, textures, sounds and data in its folder "content", which ships, downloads and reloads like the content of the app. The path "@native-demo/tides.json" reaches the file "content/tides.json" of the plugin.', color = 'textMuted', font = 'caption'},
        },
        showcase = {
            ui.card{grow = 1, align = 'stretch', gap = 12,
                ui.label{text = 'Tides of ' .. tides.harbor, font = 'heading'},
                ui.table{id = 'tides', columns = {{text = 'Time', width = 140}, {text = 'Tide'}, {text = 'Height', width = 160}}, rows = rows},
            },
        },
    }

    local listed = assets.list('@' .. demo.id)
    local found = false
    for _, path in ipairs(listed) do
        found = found or path == PluginContent.file
    end
    self.results:set('read', #tides.tides == 4 and 'pass' or 'fail', 'The app reads a file of the content of the plugin', string.format('The path "%s" holds %d tides of %s.', PluginContent.file, #tides.tides, tides.harbor))
    self.results:set('list', found and 'pass' or 'fail', 'The content of the plugin lists with its prefix', string.format('The list of "@%s" holds %d files, among them "%s".', demo.id, #listed, PluginContent.file))

    local ok, failure = pcall(assets.json, PluginContent.unlisted)
    local refused = not ok and tostring(failure):find('which the app does not list', 1, true) ~= nil
    self.results:set('unlisted', refused and 'pass' or 'fail', 'The content of a plugin that the app does not list stays out of reach', ok and 'The load of a plugin that the app does not list succeeded.' or tostring(failure))
end

return PluginContent
