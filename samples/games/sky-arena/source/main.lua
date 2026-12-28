-- Haylen Aces: planes seen from above fight over a sea of islands, in a duel that rolls back, in a squad that a player hosts and in an arena on a dedicated server.
local haylen = require('haylen')
local scene = require('haylen.scene')

local LaunchValues = require('systems.launch-values')

if haylen.launchReason() == 'server' then
    local values = LaunchValues.read(haylen.launchArguments())
    scene.push(require('scenes.server').new(tonumber(values.port), LaunchValues.check(values, 'server')))
else
    require('systems.client').start()
end
