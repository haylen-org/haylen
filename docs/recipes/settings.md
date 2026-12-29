# ⚙️ A settings screen that remembers

A settings screen holds the volume, the music, the full screen and the name of the player. It keeps every choice for the next start.

```lua
local audio = require('haylen.audio')
local preferences = require('haylen.preferences')
local scene = require('haylen.scene')
local ui = require('haylen.ui')
local window = require('haylen.window')

local Settings = {}

function Settings:enter()
    -- The model holds the values once. A node that binds a field shows it and writes it.
    self.model = ui.newModel(preferences.get('settings', {name = '', volume = 0.7, music = true}))
    self.model:on('change', function()
        self:apply()
        preferences.set('settings', {name = self.model.fields.name, volume = self.model.fields.volume, music = self.model.fields.music})
        preferences.save()
    end, {owner = self})
    self:apply()

    self.gui = ui.mount(ui.column{
        justify = 'center',
        ui.panel{
            width = 900,
            align = 'center',
            gap = 28,
            ui.label{text = 'Settings', font = 'title', align = 'center'},
            ui.label{text = 'Your name', color = 'textMuted'},
            ui.textField{id = 'name', placeholder = 'Name', maxLength = 24, bind = {value = 'name'}},
            ui.label{text = 'Volume', color = 'textMuted'},
            ui.slider{id = 'volume', min = 0, max = 1, step = 0.05, bind = {value = 'volume'}},
            ui.toggle{id = 'music', text = 'Music', bind = {checked = 'music'}},
            ui.toggle{id = 'fullscreen', text = 'Full screen', checked = window.fullscreen(), onChange = function(event)
                window.setFullscreenAsync(event.checked)
            end},
        },
    }, {owner = self, model = self.model})
    self.gui:command('volume', 'focus')
end

function Settings:apply()
    audio.setBusVolume('master', self.model.fields.volume)
    audio.setBusMuted('music', not self.model.fields.music)
end

scene.push(Settings)
```

- The function `preferences.get(key, default)` returns the default at the first start, and `preferences.save` writes the file.
- A setting belongs in the preferences, and the progress of a game in [a save slot](save-game.md).

Read more in the [UI guide](../ui/ui.md#bind-nodes-to-a-model), the [reference of `haylen.preferences`](../lua-api/preferences.md) and the [buses of the audio guide](../audio/audio.md#buses).
