local assets = require('haylen.assets')
local audio = require('haylen.audio')

local Speaker = {}
Speaker.__index = Speaker

function Speaker.load()
    local sound, reason = assets.loadAsync('audio/courtyard.flac'):await()
    return setmetatable({sound = assert(sound, reason)}, Speaker)
end

function Speaker:sync(model)
    local seek = model.seek
    if self.voice and not self.voice.active then
        self.voice = nil
    end
    if model.playing and not self.voice then
        local start = seek or model.cursor
        self.voice = audio.play(self.sound, {bus = 'music', volume = model.volume / 100, loop = true, fadeIn = 0.12, startAt = start})
        self.playing, self.volume = true, model.volume
        seek = nil
    elseif self.voice then
        if self.playing ~= model.playing then
            self.playing = model.playing
            if model.playing then
                self.voice:resume()
            else
                self.voice:pause()
            end
        end
        if self.volume ~= model.volume then
            self.volume = model.volume
            self.voice.volume = model.volume / 100
        end
    end
    if model.seek then
        if self.voice and seek then
            self.voice.cursor = seek
        end
        model.cursor = model.seek
        model.seek = nil
    elseif self.voice then
        model.cursor = self.voice.cursor
    end
end

function Speaker:close()
    if self.voice then
        self.voice:stop({fadeOut = 0.1})
        self.voice = nil
    end
end

return Speaker
