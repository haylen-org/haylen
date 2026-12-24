-- The sounds around the mechanic that never end: the hum of each district, the sea near the quays, the crickets of the night and the rain.
local haylen = require('haylen')
local m = require('haylen.math')

local Districts = require('world.districts')
local sound = require('systems.sound')

local Ambience = haylen.class('Ambience')

-- The loop of each district and its loudness.
Ambience.districts = {
    ['old-town'] = {file = 'loops/old-town.ogg', volume = 0.4},
    harbor = {file = 'loops/harbor.ogg', volume = 0.45},
    downtown = {file = 'loops/downtown.ogg', volume = 0.45},
    park = {file = 'loops/park.ogg', volume = 0.4},
}

Ambience.surf = 0.5
Ambience.crickets = 0.3
Ambience.rain = 0.7

-- The seconds in which one place fades into the next, and the distance from the middle of the city where the sea starts.
Ambience.fade = 2.5
Ambience.shore = 244

function Ambience:init(city)
    self.city = city
    self.hums = {}
    for name, district in pairs(Ambience.districts) do
        self.hums[name] = {voice = sound.loop(district.file, {volume = 0}), volume = district.volume, share = 0}
    end
    self.surf = sound.loop('loops/surf.ogg', {volume = 0})
    self.crickets = sound.loop('loops/night.ogg', {volume = 0})
    self.rain = sound.loop('loops/rain.ogg', {volume = 0})
end

-- Moves every loop toward the loudness of the place, the hour and the weather.
function Ambience:update(dt)
    local city = self.city
    local place = city.player.position
    local here = Districts.at(place)
    local darkness, storm = city.clock:darkness(), city.weather.storm
    for name, hum in pairs(self.hums) do
        hum.share = m.moveToward(hum.share, name == here and 1 or 0, dt / Ambience.fade)
        hum.voice.volume = hum.volume * hum.share * (1 - darkness * 0.5) * (1 - storm * 0.5)
    end
    local inland = Ambience.shore - math.max(math.abs(place.x), math.abs(place.z))
    self.surf.volume = Ambience.surf * (1 - m.saturate(inland / 40))
    self.crickets.volume = Ambience.crickets * darkness * (1 - storm)
    self.rain.volume = Ambience.rain * storm
end

function Ambience:stop()
    for _, hum in pairs(self.hums) do
        sound.stop(hum.voice)
    end
    sound.stop(self.surf)
    sound.stop(self.crickets)
    sound.stop(self.rain)
end

return Ambience
