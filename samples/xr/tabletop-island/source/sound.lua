-- The sounds of the island: the sea and the birds of the day or the crickets of the night around it, the rain under the cloud, the earth under a hand and what each thing says as it comes.
local assets = require('haylen.assets')
local audio = require('haylen.audio')
local haylen = require('haylen')
local m = require('haylen.math')
local preferences = require('haylen.preferences')
local storage = require('haylen.storage')

local Sound = haylen.class('Sound')

-- The loops that always play, whose loudness the hour and the hands set.
Sound.loops = {'sea', 'birds', 'crickets', 'rain', 'earth'}

-- How loud each sound plays once.
Sound.effects = {grab = 0.5, seed = 0.5, sow = 0.6, lift = 0.7, drop = 0.6, splash = 0.6, sheep = 0.55, duck = 0.5, spout = 0.5, build = 0.6, welcome = 0.7}

function Sound:init()
    audio.setBusMuted('master', not Sound.isOn())
    self.voices, self.levels = {}, {}
    for _, name in ipairs(Sound.loops) do
        self.levels[name] = 0
        self.voices[name] = audio.play(assets.load('audio/' .. name .. '.ogg'), {bus = 'ambience', loop = true, volume = 0})
    end
    self.working = 0
end

function Sound:play(name, position)
    audio.play(assets.load('audio/' .. name .. '.ogg'), {bus = 'sfx', volume = Sound.effects[name], pitchVariation = 0.06, position = position})
end

-- Lets the earth sound for a moment, since a hand moves it in this frame.
function Sound:work()
    self.working = 0.12
end

function Sound:update(dt, darkness, rain)
    self.working = math.max(0, self.working - dt)
    local goals = {sea = 0.32, birds = 0.26 * (1 - darkness) * (1 - rain), crickets = 0.22 * darkness, rain = 0.5 * rain, earth = self.working > 0 and 0.55 or 0}
    for name, goal in pairs(goals) do
        local level = self.levels[name]
        level = level + m.clamp(goal - level, -3 * dt, 3 * dt)
        if level ~= self.levels[name] then
            self.levels[name] = level
            self.voices[name].volume = level
        end
    end
end

-- Whether the person wants to hear the island, which the preferences keep for the next visit.
function Sound.isOn()
    return preferences.get('sound', true)
end

-- Turns every sound on or off and keeps the choice, besides in a visit that keeps nothing, as in a second tab of a browser.
function Sound:choose(on)
    audio.setBusMuted('master', not on)
    preferences.set('sound', on)
    if not storage.refusal() then
        preferences.save()
    end
end

return Sound
