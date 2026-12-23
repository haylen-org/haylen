-- Plays the sounds of the cove by name, picks one of the recordings of a sound at random and fades between the pieces of music.
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local Sound = {}

Sound.effects = {
    click = {bus = 'ui', files = {'ui/click.ogg'}},
    confirm = {bus = 'ui', files = {'ui/confirm.ogg'}},
    back = {bus = 'ui', files = {'ui/back.ogg'}},
    dawn = {bus = 'ui', files = {'jingles/dawn.ogg'}},
    dusk = {bus = 'ui', files = {'jingles/dusk.ogg'}},
    beacon = {bus = 'ui', files = {'jingles/beacon.ogg'}},
    ending = {bus = 'ui', files = {'jingles/ending.ogg'}},
    step = {bus = 'sfx', files = {'effects/step-1.ogg', 'effects/step-2.ogg', 'effects/step-3.ogg'}, volume = 0.35},
    plank = {bus = 'sfx', files = {'effects/plank-1.ogg', 'effects/plank-2.ogg', 'effects/plank-3.ogg'}, volume = 0.45},
    swing = {bus = 'sfx', files = {'effects/swing-1.ogg', 'effects/swing-2.ogg'}, volume = 0.6},
    hit = {bus = 'sfx', files = {'effects/hit-1.ogg', 'effects/hit-2.ogg'}},
    splash = {bus = 'sfx', files = {'effects/splash.ogg'}},
    thud = {bus = 'sfx', files = {'effects/thud.ogg'}},
    lift = {bus = 'sfx', files = {'effects/lift.ogg'}, volume = 0.8},
    hurt = {bus = 'sfx', files = {'effects/hurt.ogg'}},
    beaten = {bus = 'sfx', files = {'effects/beaten.ogg'}},
    claws = {bus = 'sfx', files = {'effects/claws.ogg'}, volume = 0.8},
    ignite = {bus = 'sfx', files = {'effects/ignite.ogg'}},
}

Sound.tracks = {day = 'music/day.ogg', night = 'music/night.ogg'}

function Sound.load(file)
    return assets.load('audio/' .. file)
end

-- Plays a sound once, from a point of the world when `position` gives one, at the share `volume` of its loudness.
function Sound.play(name, position, volume)
    local effect = Sound.effects[name]
    local file = effect.files[math.random(#effect.files)]
    return audio.play(Sound.load(file), {bus = effect.bus, volume = (effect.volume or 1) * (volume or 1), pitchVariation = effect.bus == 'sfx' and 0.08 or 0, position = position})
end

-- Plays a sound of the surroundings again and again until `Sound.stop`. The options take `volume` and, for a sound with a place, `position`.
function Sound.loop(file, options)
    return audio.play(Sound.load(file), {bus = 'ambience', volume = options.volume, position = options.position, loop = true, fadeIn = 1})
end

function Sound.stop(voice)
    voice:stop({fadeOut = 0.5})
end

-- Fades to a piece of music, which streams from its file, and leaves the one that already plays alone.
function Sound.music(name)
    if Sound.track == name then
        return
    end
    Sound.track = name
    audio.playMusic(assets.load('audio/' .. Sound.tracks[name], 'sound', {stream = true}), {fade = 3, loop = true})
end

return Sound
