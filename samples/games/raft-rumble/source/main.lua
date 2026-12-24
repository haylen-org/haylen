-- Haylen Raft: round animals push each other off a raft, in a duel that rolls back, in a party that a player hosts and in an arena on a dedicated server.
local haylen = require('haylen')
local scene = require('haylen.scene')

local LaunchValues = require('systems.launch-values')

if haylen.launchReason() == 'server' then
    scene.push(require('scenes.server').new(LaunchValues.check(LaunchValues.read(haylen.launchArguments()), 'server')))
else
    require('systems.client').start()
end
