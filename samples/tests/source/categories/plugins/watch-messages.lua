-- The answers to the watch app of the plugin `native-watch`, which the build profile `watch` adds: an autoload that `haylen.json` lists, so a question of the watch that woke the app finds its listener before `main.lua` runs. A build without the profile carries no such plugin and answers nothing.
local bridge = require('haylen.bridge')
local haylen = require('haylen')

local watchMessages = {processMode = 'always'}

function watchMessages:start()
    for _, plugin in ipairs(bridge.plugins()) do
        if plugin.id == 'native-watch' and plugin.native then
            require('native-watch').onMessage(function(text)
                return 'Lua answered ' .. text .. ', started for ' .. haylen.launchReason()
            end, {owner = self})
        end
    end
end

return watchMessages
