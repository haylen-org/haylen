-- The app of the audio route check of the web: its mix follows the speakers of the output, and it logs the layout of the mix whenever that changes, every route change and every interruption that it hears, asks for the session of a music player once the space key is pressed, and asks for the sound back once an interruption begins after that of the key, while `haylen engine test --target web` gives the page speakers and an audio session of its own and changes them the way a browser does.
local async = require('async')
local audio = require('haylen.audio')
local events = require('haylen.events')
local input = require('haylen.input')
local log = require('haylen.log')
local scene = require('haylen.scene')

local Check = {}

function Check:enter()
    events.on('audioRouteChanged', function()
        log.info('The audio route check heard a route change.')
    end, {owner = self})
    self.interruptions = 0
    events.on('audioInterrupted', function()
        log.info('The audio route check heard an interruption.')
        self.interruptions = self.interruptions + 1
        if self.interruptions > 2 then
            async.spawn(function()
                local _, _, refusal = audio.endInterruptionAsync({owner = self}):await()
                log.info(refusal and string.format('The audio route check asked for the sound and heard "%s".', refusal.code) or 'The audio route check asked for the sound and got it back.')
            end)
        end
    end, {owner = self})
    events.on('audioResumed', function()
        log.info('The audio route check heard the end of the interruption.')
    end, {owner = self})
    log.info('The audio route check is ready.')
end

function Check:update()
    if input.keyPressed('space') then
        audio.addSessionRequest({category = 'playback'}, {owner = self})
    end

    local kind = audio.channelLayout().kind
    if kind ~= self.kind then
        self.kind = kind
        log.info(string.format('The audio route check plays in %s.', kind))
    end
end

scene.push(Check)
