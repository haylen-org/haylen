local haylen = require('haylen')
local localization = require('haylen.localization')
local preferences = require('haylen.preferences')
local ui = require('haylen.ui')

local Settings = haylen.class('Settings', ui.Screen)

function Settings:build()
    return ui.column{
        padding = 24,
        gap = 16,
        ui.label{text = {key = 'tabs.settings'}, font = 'title'},
        ui.toggle{id = 'light', text = {key = 'settings.light'}, checked = preferences.get('look', 'dark') == 'light', onChange = function(event)
            preferences.set('look', event.checked and 'light' or 'dark')
            preferences.save()
            ui.setTheme(preferences.get('look'))
        end},
        ui.toggle{id = 'portuguese', text = {key = 'settings.language'}, checked = localization.language() == 'pt-BR', onChange = function(event)
            localization.setLanguage(event.checked and 'pt-BR' or 'en')
        end},
    }
end

return Settings
