-- What the player chose, kept in `haylen.preferences` and applied to the sound and the language.
local audio = require('haylen.audio')
local localization = require('haylen.localization')
local storage = require('haylen.storage')
local stored = require('haylen.preferences')
local system = require('haylen.system')

local Profile = require('matches.profile')

local Preferences = {}

-- The game knows no server until the player names one, so every way to fly plays against bots at first. The help with the guns starts on where a thumb or a remote flies the plane.
function Preferences.defaults()
    local kind = system.info().deviceKind
    return {name = 'Pilot', livery = 1, server = '', effects = 0.8, language = localization.language(), touch = true, help = kind == 'phone' or kind == 'tablet' or kind == 'tv'}
end

function Preferences.get(key)
    Preferences.start = Preferences.start or Preferences.defaults()
    return stored.get(key, Preferences.start[key])
end

function Preferences.set(key, value)
    stored.set(key, value)
    Preferences.apply()
end

-- Nothing is written while the storage holds no user data, as in a second tab of a browser, where the choices last until the page closes.
function Preferences.save()
    if not storage.refusal() then
        stored.save()
    end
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

-- Returns the address of the server, which is empty while the game has none.
function Preferences.server()
    return Preferences.address or Preferences.get('server')
end

function Preferences.hasServer()
    return Preferences.server() ~= ''
end

-- Returns what the others see of this player, with a name that fits a message.
function Preferences.profile()
    local name = Preferences.get('name')
    while #name > Profile.nameSize do
        name = name:sub(1, utf8.offset(name, -1) - 1)
    end
    return {name = name, livery = Preferences.get('livery')}
end

return Preferences
