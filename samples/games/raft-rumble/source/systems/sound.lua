-- Plays the sounds of the game by name, picking one at random when a sound has several recordings.
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local Sound = {
    effects = {
        click = {bus = 'ui', files = {'ui/click.ogg'}},
        confirm = {bus = 'ui', files = {'ui/confirm.ogg'}},
        back = {bus = 'ui', files = {'ui/back.ogg'}},
        go = {bus = 'ui', files = {'effects/dawn.ogg'}, volume = 0.8},
        dash = {bus = 'sfx', files = {'effects/swing-1.wav', 'effects/swing-2.wav', 'effects/swing-3.wav'}, volume = 0.5},
        hit = {bus = 'sfx', files = {'effects/hit-1.ogg', 'effects/hit-2.ogg', 'effects/hit-3.ogg'}},
        guard = {bus = 'sfx', files = {'effects/guard.ogg'}},
        splash = {bus = 'sfx', files = {'effects/splash.wav'}},
        star = {bus = 'sfx', files = {'effects/star.wav'}, volume = 0.6},
    },
}

function Sound.play(name, volume)
    local effect = Sound.effects[name]
    local file = effect.files[math.random(#effect.files)]
    audio.play(assets.load('audio/' .. file), {bus = effect.bus, volume = (effect.volume or 1) * (volume or 1), pitchVariation = 0.08})
end

-- Keeps the sea going below every screen.
function Sound.sea()
    if not Sound.waves then
        Sound.waves = audio.play(assets.load('audio/effects/sea.wav'), {bus = 'ambience', loop = true, fadeIn = 1})
    end
end

return Sound
