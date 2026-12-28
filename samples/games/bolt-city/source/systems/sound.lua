-- Plays the sounds of the city by name, picks one of the recordings of a sound at random and plays the music, whose second layer joins as robots attack.
local assets = require('haylen.assets')
local audio = require('haylen.audio')
local m = require('haylen.math')

local Sound = {}

Sound.effects = {
    click = {bus = 'ui', files = {'ui/click.ogg'}},
    confirm = {bus = 'ui', files = {'ui/confirm.ogg'}},
    back = {bus = 'ui', files = {'ui/back.ogg'}},
    task = {bus = 'ui', files = {'jingles/task.ogg'}},
    stop = {bus = 'ui', files = {'jingles/stop.ogg'}},
    failed = {bus = 'ui', files = {'jingles/failed.ogg'}},
    relay = {bus = 'ui', files = {'jingles/relay.ogg'}},
    ending = {bus = 'ui', files = {'jingles/ending.ogg'}},
    step = {bus = 'sfx', files = {'effects/step-1.ogg', 'effects/step-2.ogg', 'effects/step-3.ogg'}, volume = 0.3},
    jump = {bus = 'sfx', files = {'effects/jump.ogg'}, volume = 0.6},
    splash = {bus = 'sfx', files = {'effects/splash.ogg'}},
    hurt = {bus = 'sfx', files = {'effects/hurt.ogg'}},
    shot = {bus = 'sfx', files = {'effects/shot-1.ogg', 'effects/shot-2.ogg'}, volume = 0.7},
    launch = {bus = 'sfx', files = {'effects/launch.ogg'}},
    ricochet = {bus = 'sfx', files = {'effects/ricochet-1.ogg', 'effects/ricochet-2.ogg'}, volume = 0.6},
    burst = {bus = 'sfx', files = {'effects/burst.ogg'}, reach = 9},
    clang = {bus = 'sfx', files = {'effects/clang-1.ogg', 'effects/clang-2.ogg'}},
    breakdown = {bus = 'sfx', files = {'effects/breakdown.ogg'}, reach = 6},
    swap = {bus = 'sfx', files = {'effects/swap.ogg'}, volume = 0.6},
    bubble = {bus = 'sfx', files = {'effects/bubble-1.ogg', 'effects/bubble-2.ogg'}, volume = 0.8},
    caught = {bus = 'sfx', files = {'effects/caught.ogg'}},
    pop = {bus = 'sfx', files = {'effects/pop.ogg'}},
    freeze = {bus = 'sfx', files = {'effects/freeze.ogg'}},
    shatter = {bus = 'sfx', files = {'effects/shatter.ogg'}, reach = 5},
    rocket = {bus = 'sfx', files = {'effects/rocket.ogg'}, reach = 5},
    stars = {bus = 'sfx', files = {'effects/stars.ogg'}, reach = 9},
    alert = {bus = 'sfx', files = {'effects/alert.ogg'}, volume = 0.8, reach = 6},
    crunch = {bus = 'sfx', files = {'effects/crunch.ogg'}, volume = 0.8},
    bump = {bus = 'sfx', files = {'effects/bump.ogg'}, reach = 5},
    door = {bus = 'sfx', files = {'effects/door.ogg'}},
    horn = {bus = 'sfx', files = {'effects/horn.ogg'}, volume = 0.7, reach = 7},
    gasp = {bus = 'sfx', files = {'effects/gasp-1.ogg', 'effects/gasp-2.ogg'}, volume = 0.6},
    thunder = {bus = 'ambience', files = {'effects/thunder-1.ogg', 'effects/thunder-2.ogg'}},
}

-- The seconds in which the second layer of the music comes and goes, and its share while nothing attacks.
Sound.layerTime = {rise = 1.2, fall = 5}

-- How many meters around a voice of the streets sounds at its full level.
Sound.reach = 3.5

function Sound.load(file)
    return assets.load('audio/' .. file)
end

-- Plays a sound once, from a point of the world when `position` gives one, at the share `volume` of its loudness.
function Sound.play(name, position, volume)
    local effect = Sound.effects[name]
    local file = effect.files[math.random(#effect.files)]
    return audio.play(Sound.load(file), {
        bus = effect.bus,
        volume = (effect.volume or 1) * (volume or 1),
        pitchVariation = effect.bus == 'sfx' and 0.08 or 0,
        position = position,
        falloff = position and {minDistance = effect.reach or Sound.reach} or nil,
    })
end

-- Plays a sound again and again until `Sound.stop`. The options take `volume`, `bus`, `position` for a sound with a place and `reach`, the meters around it at its full level.
function Sound.loop(file, options)
    return audio.play(Sound.load(file), {
        bus = options.bus or 'ambience',
        volume = options.volume,
        position = options.position,
        falloff = options.position and {minDistance = options.reach or Sound.reach} or nil,
        loop = true,
        fadeIn = 0.6,
    })
end

function Sound.stop(voice)
    voice:stop({fadeOut = 0.5})
end

-- Starts the two layers of the music together, the calm one and the silent one of the chases, so they stay on one beat.
function Sound.startMusic()
    if Sound.calm then
        return
    end
    Sound.tension = 0
    Sound.calm = Sound.layer('calm', 1)
    Sound.chase = Sound.layer('chase', 0)
end

function Sound.layer(name, volume)
    return audio.play(assets.load('audio/music/' .. name .. '.ogg', 'sound', {stream = true}), {bus = 'music', volume = volume, loop = true, processMode = 'always'})
end

-- Brings the layer of the chases in while `attacked` is on, and lets it leave slowly after.
function Sound.updateMusic(dt, attacked)
    local seconds = attacked and Sound.layerTime.rise or Sound.layerTime.fall
    Sound.tension = m.moveToward(Sound.tension, attacked and 1 or 0, dt / seconds)
    Sound.chase.volume = Sound.tension
end

return Sound
