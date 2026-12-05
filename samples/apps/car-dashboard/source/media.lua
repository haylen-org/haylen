local assets = require('haylen.assets')
local audio = require('haylen.audio')

local Media = {}
Media.__index = Media

Media.tracks = {
    {name = 'Night Drive', path = 'audio/night-drive.flac'},
    {name = 'Horizon Line', path = 'audio/horizon-line.flac'},
}
Media.contacts = {'Service Center', 'Roadside Assistance'}

function Media.load()
    local self = setmetatable({index = 1, volume = 0.5, callState = 'idle'}, Media)
    self.sounds = {}
    for index, track in ipairs(Media.tracks) do
        local sound, message = assets.loadAsync(track.path):await()
        self.sounds[index] = assert(sound, message)
    end
    local ringtone, message = assets.loadAsync('audio/ringback.flac'):await()
    self.ringtone = assert(ringtone, message)
    return self
end

function Media:playing()
    return self.voice ~= nil and audio.active(self.voice) and not audio.paused(self.voice)
end

function Media:startMusic()
    local volume = self.callState == 'idle' and self.volume or self.volume * 0.26
    self.voice = audio.play(self.sounds[self.index], {bus = 'music', volume = volume, loop = true, fadeIn = 0.08})
end

function Media:toggleMusic()
    if not self.voice or not audio.active(self.voice) then
        self:startMusic()
    elseif audio.paused(self.voice) then
        audio.resume(self.voice)
    else
        audio.pause(self.voice)
    end
end

function Media:changeTrack(delta)
    local playing = self:playing()
    if self.voice then
        audio.stop(self.voice, 0.08)
        self.voice = nil
    end
    self.index = (self.index + delta - 1) % #Media.tracks + 1
    if playing then
        self:startMusic()
    end
end

function Media:setVolume(volume)
    self.volume = volume
    if self.voice then
        audio.setVolume(self.voice, self.callState == 'idle' and volume or volume * 0.26)
    end
end

function Media:dial(contact)
    if self.callState ~= 'idle' then
        return
    end
    self.contact, self.callTime, self.callState = contact, 0, 'dialing'
    self.ring = audio.play(self.ringtone, {bus = 'ui', loop = true, volume = 0.45})
    self:setVolume(self.volume)
end

function Media:update(dt)
    if self.callState == 'idle' then
        return
    end
    self.callTime = self.callTime + dt
    if self.callState == 'dialing' and self.callTime >= 2.9 then
        audio.stop(self.ring, 0.05)
        self.ring = nil
        self.callState, self.callTime = 'connected', 0
    end
end

function Media:hangUp()
    if self.ring then
        audio.stop(self.ring, 0.05)
        self.ring = nil
    end
    self.callState = 'idle'
    self:setVolume(self.volume)
end

function Media:close()
    self:hangUp()
    if self.voice then
        audio.stop(self.voice, 0.1)
        self.voice = nil
    end
end

return Media
