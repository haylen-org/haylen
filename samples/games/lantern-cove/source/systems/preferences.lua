-- The choices of the player and the best voyage. The choices live in `haylen.preferences` and apply to the sound, the language, the window and the detail of the picture.
local audio = require('haylen.audio')
local haylen = require('haylen')
local localization = require('haylen.localization')
local storage = require('haylen.storage')
local stored = require('haylen.preferences')
local window = require('haylen.window')

local Preferences = {}

Preferences.desktops = {macos = true, windows = true, linux = true}

function Preferences.isDesktop()
    return Preferences.desktops[haylen.platform] == true
end

-- The rich picture suits the graphics of a computer, a television box or an iPhone. Android devices and browsers start with the plain one, which the settings change.
function Preferences.defaultDetail()
    return (haylen.platform == 'android' or haylen.platform == 'web') and 'plain' or 'rich'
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

-- Changes a choice and applies it at once. Sliders change a choice in every frame, so its write to the storage waits for `Preferences.save`.
function Preferences.set(key, value)
    stored.set(key, value)
    Preferences.apply()
end

function Preferences.save()
    stored.save()
end

function Preferences.apply()
    audio.setBusVolume('music', Preferences.get('music'))
    local effects = Preferences.get('effects')
    audio.setBusVolume('sfx', effects)
    audio.setBusVolume('ui', effects)
    audio.setBusVolume('ambience', effects)

    -- The language follows the system until the player picks one.
    local language = stored.get('language')
    if language then
        localization.setLanguage(language)
    else
        localization.followSystem()
    end
    if Preferences.isDesktop() and window.fullscreen() ~= Preferences.get('fullscreen') then
        window.setFullscreenAsync(Preferences.get('fullscreen'))
    end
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
    if best and best.days <= days then
        return false
    end
    storage.writeSlot('record', {days = days}, {days = days})
    return true
end

return Preferences
