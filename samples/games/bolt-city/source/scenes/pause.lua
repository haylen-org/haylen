-- The pause menu over the dimmed city. It pauses the engine while it is open and runs only while the engine is paused, so the city below stands still.
local haylen = require('haylen')
local input = require('haylen.input')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Hud = require('ui.hud')
local Map = require('scenes.map')
local Settings = require('scenes.settings')
local sound = require('systems.sound')
local widgets = require('ui.widgets')

local Pause = haylen.class('Pause')

function Pause:init(streets)
    self.streets = streets
    self.transparent = true
    self.processMode = 'whenPaused'
end

-- The weapons by their names, which gives a remote without a button for them a place to change.
function Pause.weapons()
    local items = {}
    for index, name in ipairs(Hud.weaponNames) do
        items[index] = {id = name, text = widgets.text('weapon.' .. name)}
    end
    return items
end

function Pause:arm(picked)
    for index, name in ipairs(Hud.weaponNames) do
        if name == picked then
            self.streets.city.arsenal:select(index)
        end
    end
end

function Pause:enter()
    haylen.setPaused(true)
    self.streets.city:save()
    self.gui = ui.mount(ui.column{
        justify = 'center',
        padding = 64,
        onCancel = function() self:back() end,
        ui.panel{
            width = 640,
            align = 'center',
            gap = 24,
            ui.label{text = widgets.text('pause.title'), font = 'title', textAlign = 'center', align = 'center'},
            widgets.button('resume', 'pause.resume', function() self:close() end),
            ui.segmentedControl{id = 'weapon', align = 'stretch', selected = Hud.weaponNames[self.streets.city.arsenal.index], items = Pause.weapons(), onChange = function(event) self:arm(event.selected) end},
            widgets.button('map', 'pause.map', function() scene.push(Map(self.streets.city)) end, {variant = 'default'}),
            widgets.button('settings', 'pause.settings', function() scene.push(Settings()) end, {variant = 'default'}),
            widgets.button('quit', 'pause.quit', function()
                self.streets:change(self.streets.showTitle)
                self:close()
            end, {variant = 'destructive', sound = 'back'}),
        },
    }, {owner = self})
    self.gui:command('resume', 'focus')
end

function Pause:back()
    sound.play('back')
    self:close()
end

function Pause:close()
    if not self.closing then
        self.closing = true
        scene.pop()
    end
end

function Pause:exit()
    self.gui:close()
    haylen.setPaused(false)
end

function Pause:covered()
    self.gui.visible = false
end

function Pause:uncovered()
    self.gui.visible = true
end

function Pause:update()
    if input.pressed('pause') then
        self:back()
    end
end

return Pause
