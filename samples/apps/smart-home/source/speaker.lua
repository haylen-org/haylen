local assets = require('haylen.assets')
local audio = require('haylen.audio')

local Speaker = {}
Speaker.__index = Speaker

function Speaker.load()
    local sound, reason = assets.loadAsync('audio/courtyard.flac'):await()
    return setmetatable({sound = assert(sound, reason)}, Speaker)
end

function Speaker:sync(model)
    if self.voice and not audio.active(self.voice) then
        self.voice = nil
    end
    if model.playing and not self.voice then
        self.voice = audio.play(self.sound, {bus = 'music', volume = model.volume / 100, loop = true, fadeIn = 0.12})
        self.playing, self.volume = true, model.volume
    elseif self.voice then
        if self.playing ~= model.playing then
            self.playing = model.playing
            if model.playing then
                audio.resume(self.voice)
            else
                audio.pause(self.voice)
            end
        end
        if self.volume ~= model.volume then
            self.volume = model.volume
            audio.setVolume(self.voice, model.volume / 100)
        end
    end
end

function Speaker:close()
    if self.voice then
        audio.stop(self.voice, 0.1)
        self.voice = nil
    end
end

return Speaker
