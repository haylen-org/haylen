-- The sounds around the player that never end: the surf, louder near the shore, and the crickets of the night.
local haylen = require('haylen')
local m = require('haylen.math')

local Shape = require('world.shape')
local config = require('config')
local sound = require('systems.sound')

local Ambience = haylen.class('Ambience')

Ambience.surf = 0.5
Ambience.crickets = 0.35

function Ambience:init()
    self.surf = sound.loop('loops/surf.ogg', {volume = 0})
    self.crickets = sound.loop('loops/night.ogg', {volume = 0})
end

function Ambience:update(point, darkness)
    local island = config.islands[Shape.nearestIsland(point.x, point.z)]
    local beyond = Shape.beyondShore(island, point.x, point.z)
    self.surf.volume = Ambience.surf * m.lerp(1, 0.25, m.saturate(math.abs(beyond) / 22))
    self.crickets.volume = Ambience.crickets * darkness * (1 - m.saturate(beyond / 12))
end

function Ambience:stop()
    sound.stop(self.surf)
    sound.stop(self.crickets)
end

return Ambience
