-- The choices of the player and the best voyage. The choices live in `haylen.preferences` and apply to the sound, the language, the window and the detail of the picture.
local audio = require('haylen.audio')
local events = require('haylen.events')
local haylen = require('haylen')
local localization = require('haylen.localization')
local log = require('haylen.log')
local storage = require('haylen.storage')
local stored = require('haylen.preferences')
local window = require('haylen.window')

local Preferences = {}

Preferences.desktops = {macos = true, windows = true, linux = true}

function Preferences.isDesktop()
    return Preferences.desktops[haylen.platform] == true
end

-- The rich picture suits the graphics of a computer. Phones, tablets, televisions and browsers start with the plain one, which the settings change.
function Preferences.defaultDetail()
    return Preferences.isDesktop() and 'rich' or 'plain'
end

function Preferences.get(key)
    local defaults = {music = 0.6, effects = 0.9, look = 1, touch = true, invert = false, fullscreen = false}
    if key == 'language' then
        return stored.get(key, localization.language())
    elseif key == 'detail' then
        return stored.get(key, Preferences.defaultDetail())
    end
    return stored.get(key, defaults[key])
end

-- Changes a choice and applies that one at once. Sliders change a choice in every frame, so its write to the storage waits for `Preferences.save`.
function Preferences.set(key, value)
    stored.set(key, value)
    local apply = Preferences.apply[key]
    if apply then
        apply()
    end
end

-- Nothing is written while the storage holds no user data, as in a second tab of a browser, which the title tells the player.
function Preferences.save()
    if not storage.refusal() then
        stored.save()
    end
end

-- How each choice that lives in the engine applies. The game reads the others where it needs them.
Preferences.apply = {}

function Preferences.apply.music()
    audio.setBusVolume('music', Preferences.get('music'))
end

function Preferences.apply.effects()
    local effects = Preferences.get('effects')
    audio.setBusVolume('sfx', effects)
    audio.setBusVolume('ui', effects)
    audio.setBusVolume('ambience', effects)
end

-- The language follows the system until the player picks one.
function Preferences.apply.language()
    local language = stored.get('language')
    if language then
        localization.setLanguage(language)
    else
        localization.followSystem()
    end
end

-- Applies every choice as the game starts. From then on the window keeps the mode that the player gives it, here or through the system, and the next start brings it back.
function Preferences.start()
    for _, apply in pairs(Preferences.apply) do
        apply()
    end
    if Preferences.isDesktop() then
        if Preferences.get('fullscreen') then
            Preferences.askFullscreen(true)
        end
        events.on('windowFullscreenChanged', function(event) stored.set('fullscreen', event.fullscreen) end, {owner = Preferences})
    end
end

-- Asks for the fullscreen or the window. A system that refuses leaves the window as it is, and `onRefused` hears of it.
function Preferences.askFullscreen(enabled, onRefused)
    window.setFullscreenAsync(enabled, {owner = Preferences}):catch(function(message)
        log.warning(message)
        if onRefused then
            onRefused()
        end
    end)
end

-- The best voyage as a table with its `days`, or `nil` before the first one ended.
function Preferences.best()
    if not storage.slotExists('record') then
        return nil
    end
    return storage.readSlot('record')
end

-- Keeps a voyage when it took fewer days than the best one, and returns whether it did.
function Preferences.record(days)
    local best = Preferences.best()
    if storage.refusal() or best and best.days <= days then
        return false
    end
    storage.writeSlot('record', {days = days}, {summary = {days = days}})
    return true
end

return Preferences
