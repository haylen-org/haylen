-- The settings over the menu: what the others see, the server, the sound and the language.
local scene = require('haylen.scene')
local ui = require('haylen.ui')
local window = require('haylen.window')

local preferences = require('systems.preferences')
local sound = require('systems.sound')
local widgets = require('ui.widgets')

local Settings = {languages = {{id = 'en', text = 'English'}, {id = 'pt', text = 'Português'}}}
Settings.__index = Settings

function Settings.new(menu)
    return setmetatable({menu = menu, transparent = true}, Settings)
end

function Settings:enter()
    window.setBackLeavesApp(false)
    self.gui = ui.mount(ui.column{
        justify = 'center',
        padding = 48,
        onCancel = function()
            sound.play('back')
            self:close()
        end,
        ui.panel{
            width = 1040,
            gap = 14,
            ui.label{text = widgets.text('settings.title'), font = 'heading', textAlign = 'center', align = 'stretch'},
            ui.settingsForm{
                self:field('name', {maxLength = 14, autocapitalize = 'words', contentType = 'name'}),
                self:field('server', {maxLength = 120, keyboard = 'url', placeholder = widgets.text('settings.noServer')}),
                ui.settingsRow{label = widgets.text('settings.effects'), ui.slider{id = 'effects', value = preferences.get('effects'), width = 480, onChange = function(event)
                    preferences.set('effects', event.value)
                end}},
                ui.settingsRow{label = widgets.text('settings.language'), ui.combo{id = 'language', items = Settings.languages, selected = preferences.get('language'), width = 480, onChange = function(event)
                    preferences.set('language', event.selected)
                end}},
                ui.settingsRow{label = widgets.text('settings.help'), ui.toggle{id = 'help', checked = preferences.get('help'), onChange = function(event)
                    preferences.set('help', event.checked)
                end}},
                ui.settingsRow{label = widgets.text('settings.touch'), ui.toggle{id = 'touch', checked = preferences.get('touch'), onChange = function(event)
                    preferences.set('touch', event.checked)
                end}},
            },
            ui.column{width = 420, align = 'center', widgets.button('back', 'settings.back', function()
                self:close()
            end, {sound = 'back'})},
        },
    }, {owner = self})
    self.gui:command('back', 'focus')
end

-- An empty name keeps the one from before, while an empty address leaves the game without a server.
function Settings:field(key, options)
    options.id, options.value, options.width, options.returnKey = key, preferences.get(key), 480, 'done'
    options.onChange = function(event)
        local value = event.value:match('^%s*(.-)%s*$')
        if value ~= '' or key == 'server' then
            preferences.set(key, value)
        end
    end
    return ui.settingsRow{label = widgets.text('settings.' .. key), ui.textField(options)}
end

function Settings:close()
    if not self.closing then
        self.closing = true
        preferences.save()
        scene.pop()
    end
end

function Settings:update(dt)
    self.menu:update(dt)
end

return Settings
