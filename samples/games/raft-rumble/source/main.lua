-- Haylen Raft: round animals push each other off a raft, in a duel that rolls back, in a party that a player hosts and in an arena on a dedicated server.
local haylen = require('haylen')
local scene = require('haylen.scene')

if haylen.launchReason() == 'server' then
    scene.push(require('scenes.server').new())
else
    require('systems.client').start()
end
