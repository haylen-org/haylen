-- What the player chose, kept in `haylen.preferences` and applied to the sound and the language.
local audio = require('haylen.audio')
local localization = require('haylen.localization')
local stored = require('haylen.preferences')

local Profile = require('matches.profile')

local Preferences = {}

function Preferences.get(key)
    local defaults = {name = 'Rider', skin = 1, server = '127.0.0.1', effects = 0.8, language = localization.language(), touch = true}
    return stored.get(key, defaults[key])
end

function Preferences.set(key, value)
    stored.set(key, value)
    Preferences.apply()
end

function Preferences.save()
    stored.save()
end

function Preferences.apply()
    audio.setBusVolume('sfx', Preferences.get('effects'))
    audio.setBusVolume('ui', Preferences.get('effects'))
    audio.setBusVolume('ambience', Preferences.get('effects') * 0.5)

    -- The language follows the system until the player picks one.
    local language = stored.get('language')
    if language then
        localization.setLanguage(language)
    else
        localization.followSystem()
    end
end

-- Plays with another server until the app ends, without changing the one that the player chose.
function Preferences.useServer(address)
    Preferences.address = address
end

function Preferences.server()
    return Preferences.address or Preferences.get('server')
end

-- Returns what the others see of this player, with a name that fits a message.
function Preferences.profile()
    local name = Preferences.get('name')
    while #name > Profile.nameSize do
        name = name:sub(1, utf8.offset(name, -1) - 1)
    end
    return {name = name, skin = Preferences.get('skin')}
end

return Preferences
