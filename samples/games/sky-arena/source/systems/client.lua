-- Starts the game that a person plays: its actions, its theme and its preferences, and then the menu or the match that the launch arguments name.
local assets = require('haylen.assets')
local haylen = require('haylen')
local input = require('haylen.input')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local LaunchValues = require('systems.launch-values')
local Modes = require('rules.modes')
local preferences = require('systems.preferences')

local Client = {}

function Client.start()
    assets.defineGroups('preload.json')
    input.loadActions(assets.json('input/actions.json'))
    ui.loadTheme('ui/theme.json')
    ui.setTheme('aces')
    preferences.apply()

    local request = Client.request(haylen.launchArguments())
    scene.push(require('scenes.menu').new())
    if request then
        scene.push(require('scenes.match').new(request))
    end
end

-- Reads `--mode <mode> --play <way> --code <code> --server <address>`, with which a script starts a match without the menus, and `--check <seconds>`, with which the match plays by itself.
function Client.request(arguments)
    local values = LaunchValues.read(arguments)
    if values.server then
        preferences.useServer(values.server)
    end
    if Modes[values.mode] then
        local way = values.play or 'practice'
        return {mode = values.mode, way = way, code = values.code, check = LaunchValues.check(values, way)}
    end
end

return Client
