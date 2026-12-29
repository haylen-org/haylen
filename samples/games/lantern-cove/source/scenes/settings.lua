-- The settings sheet, shown over the title or the paused voyage. A change applies at once, and the choices reach the storage as the sheet closes.
local haylen = require('haylen')
local scene = require('haylen.scene')
local ui = require('haylen.ui')
local window = require('haylen.window')

local preferences = require('systems.preferences')
local sound = require('systems.sound')
local widgets = require('ui.widgets')

local Settings = haylen.class('Settings')

Settings.languages = {{id = 'en', text = 'English'}, {id = 'pt', text = 'Português'}}

-- Takes the voyage when its title stays below, which this scene keeps moving since only the top scene updates.
function Settings:init(voyage)
    self.voyage = voyage
    self.transparent = true
    self.processMode = 'always'
end

function Settings.row(key, control)
    return ui.settingsRow{label = widgets.text('settings.' .. key), control}
end

function Settings.slider(key, least, most)
    return Settings.row(key, ui.slider{id = key, value = preferences.get(key), min = least, max = most, width = 440, onChange = function(event) preferences.set(key, event.value) end})
end

function Settings.toggle(key)
    return Settings.row(key, ui.toggle{id = key, checked = preferences.get(key), onChange = function(event) preferences.set(key, event.checked) end})
end

function Settings:rows()
    local details = {{id = 'plain', text = widgets.text('settings.plain')}, {id = 'rich', text = widgets.text('settings.rich')}}
    local rows = {
        Settings.slider('music', 0, 1),
        Settings.slider('effects', 0, 1),
        Settings.slider('look', 0.4, 2),
        Settings.toggle('invert'),
        Settings.row('detail', ui.segmentedControl{id = 'detail', items = details, selected = preferences.get('detail'), width = 440, onChange = function(event) preferences.set('detail', event.selected) end}),
        Settings.row('language', ui.combo{id = 'language', items = Settings.languages, selected = preferences.get('language'), width = 440, onChange = function(event) preferences.set('language', event.selected) end}),
        Settings.toggle('touch'),
    }
    if preferences.isDesktop() then
        rows[#rows + 1] = Settings.row('fullscreen', ui.toggle{id = 'fullscreen', checked = window.fullscreen(), onChange = function(event) self:changeFullscreen(event.checked) end})
    end
    return rows
end

-- Asks for the other mode of the window, and shows the mode it has when the system refuses.
function Settings:changeFullscreen(enabled)
    preferences.askFullscreen(enabled, function()
        if not self.closing then
            self.gui:set('fullscreen', {checked = window.fullscreen()})
        end
    end)
end

function Settings:enter()
    window.setBackLeavesApp(false)
    self.gui = ui.mount(ui.column{
        justify = 'center',
        padding = 32,
        onCancel = function()
            sound.play('back')
            self:close()
        end,
        ui.panel{
            width = 1080,
            align = 'center',
            gap = 18,
            ui.label{text = widgets.text('settings.title'), font = 'title', textAlign = 'center', align = 'center'},
            ui.scroll{maxHeight = 660, ui.settingsForm{children = self:rows()}},
            ui.column{width = 420, align = 'center', widgets.button('back', 'settings.back', function() self:close() end, {sound = 'back'})},
        },
    }, {owner = self})
    self.gui:command('back', 'focus')
end

function Settings:close()
    if not self.closing then
        self.closing = true
        preferences.save()
        scene.pop()
    end
end

function Settings:exit()
    self.gui:close()
end

function Settings:fixedUpdate(step)
    if self.voyage then
        self.voyage:fixedUpdate(step)
    end
end

function Settings:update(dt)
    if self.voyage then
        self.voyage:drift(dt)
    end
end

return Settings
