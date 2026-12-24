-- The rider that the player picks, with a button on each side that goes to the next skin.
local ui = require('haylen.ui')

local Riders = require('view.riders')
local preferences = require('systems.preferences')
local sound = require('systems.sound')
local widgets = require('ui.widgets')

local SkinPicker = {}
SkinPicker.__index = SkinPicker

function SkinPicker.new()
    return setmetatable({}, SkinPicker)
end

function SkinPicker:node()
    local skin = Riders.skins[preferences.get('skin')]
    return ui.row{
        justify = 'center',
        gap = 24,
        self:arrow('previousSkin', 'previous', -1),
        ui.stack{
            width = 250,
            height = 250,
            SkinPicker.part('skinBody', skin .. '-body'),
            SkinPicker.part('skinRing', 'ring'),
            SkinPicker.part('skinStripes', 'ring-stripes', Riders.color(1)),
            SkinPicker.part('skinHead', skin .. '-head'),
            SkinPicker.part('skinEyes', 'eyes-open'),
        },
        self:arrow('nextSkin', 'next', 1),
    }
end

function SkinPicker.part(id, name, tint)
    return ui.image{id = id, image = 'riders/' .. name .. '.svg', align = 'stretch', tint = tint}
end

function SkinPicker:arrow(id, icon, step)
    return ui.button{id = id, icon = 'ui/icons/' .. icon .. '.svg', variant = 'icon', align = 'center', accessibilityLabel = widgets.text('start.' .. id), onClick = function()
        sound.play('click')
        self:turn(step)
    end}
end

function SkinPicker:turn(step)
    local index = (preferences.get('skin') - 1 + step) % #Riders.skins + 1
    preferences.set('skin', index)
    preferences.save()
    self.gui:set('skinBody', {image = 'riders/' .. Riders.skins[index] .. '-body.svg'})
    self.gui:set('skinHead', {image = 'riders/' .. Riders.skins[index] .. '-head.svg'})
end

return SkinPicker
