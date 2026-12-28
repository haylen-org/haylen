-- Plays the sounds of the game by name, picking one at random when a sound has several recordings. A sound with a place on the map fades with its distance to the camera.
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local Sound = {
    effects = {
        click = {bus = 'ui', files = {'ui/click.ogg'}},
        confirm = {bus = 'ui', files = {'ui/confirm.ogg'}},
        back = {bus = 'ui', files = {'ui/back.ogg'}},
        go = {bus = 'ui', files = {'effects/go.wav'}, volume = 0.7},
        rank = {bus = 'ui', files = {'effects/rank.wav'}, volume = 0.7},
        shot = {bus = 'sfx', files = {'effects/shot-1.wav', 'effects/shot-2.wav', 'effects/shot-3.wav'}},
        hit = {bus = 'sfx', files = {'effects/hit-1.wav', 'effects/hit-2.wav'}, volume = 0.6},
        hurt = {bus = 'sfx', files = {'effects/hurt.wav'}, volume = 0.55},
        blast = {bus = 'sfx', files = {'effects/blast-1.wav', 'effects/blast-2.wav'}},
        splash = {bus = 'sfx', files = {'effects/splash.wav'}, volume = 0.7},
        star = {bus = 'sfx', files = {'effects/star.wav'}, volume = 0.5},
        power = {bus = 'sfx', files = {'effects/power.wav'}, volume = 0.7},
        pop = {bus = 'sfx', files = {'effects/pop.wav'}, volume = 0.8},
    },
}

function Sound.play(name, options)
    options = options or {}
    local effect = Sound.effects[name]
    local file = effect.files[math.random(#effect.files)]
    audio.play(assets.load('audio/' .. file), {bus = effect.bus, x = options.x, y = options.y, volume = (effect.volume or 1) * (options.volume or 1), pitchVariation = 0.06})
end

-- Keeps the wind going below every screen.
function Sound.wind()
    if not Sound.air then
        Sound.air = audio.play(assets.load('audio/effects/wind.wav'), {bus = 'ambience', loop = true, fadeIn = 1})
    end
end

-- Runs the engine of the own plane, whose tone follows the speed. A match that ends or a plane that fell stops it.
function Sound.engine(speed)
    if not speed then
        if Sound.motor then
            Sound.motor:stop({fadeOut = 0.2})
            Sound.motor = nil
        end
        return
    end

    Sound.motor = Sound.motor or audio.play(assets.load('audio/effects/engine.wav'), {bus = 'sfx', loop = true, fadeIn = 0.3, volume = 0.22})
    Sound.motor.pitch = 0.62 + speed * 0.055
end

return Sound
