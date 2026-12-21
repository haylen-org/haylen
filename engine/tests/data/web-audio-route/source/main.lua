-- The app of the audio route check of the web: its mix follows the speakers of the output, and it logs the layout of the mix whenever that changes, while `haylen engine test --target web` gives the page speakers of its own and changes them the way a person who plugs in other speakers does.
local audio = require('haylen.audio')
local log = require('haylen.log')
local scene = require('haylen.scene')

local Check = {}

function Check:enter()
    log.info('The audio route check is ready.')
end

function Check:update()
    local kind = audio.channelLayout().kind
    if kind ~= self.kind then
        self.kind = kind
        log.info(string.format('The audio route check plays in %s.', kind))
    end
end

scene.push(Check)
