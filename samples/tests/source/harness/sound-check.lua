-- Lets a test that plays a sound by itself as it opens tell the automatic run whether anybody would hear it: the mix has to carry the sound, and the output of the device has to play the mix.
local audio = require('haylen.audio')
local haylen = require('haylen')

local SoundCheck = {}

-- The quietest peak that counts as sound, about 60 decibels under the loudest one, how many samples apart the check reads the mix, how long the sound of the test before may still fade out, and how long a sound may take to come.
SoundCheck.quietest = 0.001
SoundCheck.stride = 8
SoundCheck.fadeSeconds = 1
SoundCheck.seconds = 8

-- The platforms whose devices always hold a speaker, so an output that stays away there is a failure and not a computer without a sound card.
SoundCheck.speakers = {ios = true, tvos = true, android = true, web = true}

function SoundCheck.expect(test)
    local tap = nil
    test:expect{failure = 'The mix stayed silent.', seconds = SoundCheck.seconds, check = function(elapsed)
        if elapsed < SoundCheck.fadeSeconds then
            return false
        end
        tap = tap or audio.openTap({owner = test})
        local heard = SoundCheck.peak(tap:read()) > SoundCheck.quietest
        if heard then
            tap:close()
        end
        return heard
    end}
    if not audio.hasDevice() then
        return
    end
    test:expect{failure = 'The output of the device did not play the mix.', seconds = SoundCheck.seconds, check = function()
        local state = audio.outputState()
        if state == 'locked' then
            test:notRun('The browser keeps the sound locked until a person clicks, taps or presses a key on the page.')
        elseif state == 'unavailable' and not audio.outputOpening() and not SoundCheck.speakers[haylen.platform] then
            test:notRun('This computer offers no audio output.')
        end
        return state == 'running', string.format('The output is "%s".', state)
    end}
end

-- The loudest of the samples that the check reads of the bytes of a tap.
function SoundCheck.peak(samples)
    local peak = 0
    for place = 1, #samples - 3, SoundCheck.stride * 4 do
        peak = math.max(peak, math.abs((string.unpack('<f', samples, place))))
    end
    return peak
end

return SoundCheck
