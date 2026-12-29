-- The player's preferences and best run. Preferences live in `haylen.preferences` and apply to the audio buses, the language and the window.
local audio = require('haylen.audio')
local events = require('haylen.events')
local localization = require('haylen.localization')
local log = require('haylen.log')
local haylen = require('haylen')
local storage = require('haylen.storage')
local stored = require('haylen.preferences')
local window = require('haylen.window')

local preferences = {}

local desktop = {macos = true, windows = true, linux = true}

function preferences.desktop()
    return desktop[haylen.platform] == true
end

function preferences.get(key)
    local defaults = {music = 0.7, effects = 0.9, language = localization.language(), fullscreen = false, touch = true, class = 'warrior'}
    return stored.get(key, defaults[key])
end

-- Changes a preference and applies that one at once. Sliders change preferences every frame, so writing them to storage waits for `save`.
function preferences.set(key, value)
    stored.set(key, value)
    local apply = preferences.apply[key]
    if apply then
        apply()
    end
end

-- Nothing is written while the storage holds no user data, as in a second tab of a browser, which the title tells the player.
function preferences.save()
    if not storage.refusal() then
        stored.save()
    end
end

-- How each preference that lives in the engine applies. The game reads the others where it needs them.
preferences.apply = {}

function preferences.apply.music()
    audio.setBusVolume('music', preferences.get('music'))
end

function preferences.apply.effects()
    local effects = preferences.get('effects')
    audio.setBusVolume('sfx', effects)
    audio.setBusVolume('ui', effects)
    audio.setBusVolume('ambience', effects)
end

-- The language follows the system until the player picks one.
function preferences.apply.language()
    local language = stored.get('language')
    if language then
        localization.setLanguage(language)
    else
        localization.followSystem()
    end
end

-- Applies every preference as the game starts. From then on the window keeps the mode that the player gives it, here or through the system, and the next start brings it back.
function preferences.start()
    for _, apply in pairs(preferences.apply) do
        apply()
    end
    if preferences.desktop() then
        if preferences.get('fullscreen') then
            preferences.askFullscreen(true)
        end
        events.on('windowFullscreenChanged', function(event) stored.set('fullscreen', event.fullscreen) end, {owner = preferences})
    end
end

-- Asks for the fullscreen or the window. A system that refuses leaves the window as it is, and `onRefused` hears of it.
function preferences.askFullscreen(enabled, onRefused)
    window.setFullscreenAsync(enabled, {owner = preferences}):catch(function(message)
        log.warning(message)
        if onRefused then
            onRefused()
        end
    end)
end

function preferences.best()
    if not storage.slotExists('record') then
        return nil
    end
    return storage.readSlot('record')
end

-- Keeps the run when it beats the best one and returns whether it did.
function preferences.record(days, kills, class)
    local best = preferences.best()
    if storage.refusal() or best and best.days >= days then
        return false
    end
    storage.writeSlot('record', {days = days, kills = kills, class = class}, {summary = {days = days}})
    return true
end

return preferences
