-- Starts the game that a person plays: its actions, its theme and its preferences, and then the menu or the match that the launch arguments name.
local assets = require('haylen.assets')
local haylen = require('haylen')
local input = require('haylen.input')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Modes = require('rules.modes')
local preferences = require('systems.preferences')

local Client = {}

function Client.start()
    assets.defineGroups('preload.json')
    input.loadActions(assets.json('input/actions.json'))
    ui.setTheme(ui.loadTheme('ui/theme.json', 'dark'))
    preferences.apply()

    local request = Client.request(haylen.launchArguments())
    scene.push(require('scenes.menu').new())
    if request then
        scene.push(require('scenes.match').new(request))
    end
end

-- Reads `--mode <mode> --play <way> --code <code> --server <address>`, with which a script starts a match without the menus.
function Client.request(arguments)
    local values = {}
    for index = 1, #arguments - 1 do
        local key = arguments[index]:match('^%-%-(%a+)$')
        if key then
            values[key] = arguments[index + 1]
        end
    end

    if values.server then
        preferences.useServer(values.server)
    end
    if Modes[values.mode] then
        return {mode = values.mode, way = values.play or 'practice', code = values.code}
    end
end

return Client
