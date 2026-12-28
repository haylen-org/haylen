-- The plane that the player picks, with a button on each side that goes to the next one.
local ui = require('haylen.ui')

local Planes = require('view.planes')
local preferences = require('systems.preferences')
local sound = require('systems.sound')
local widgets = require('ui.widgets')

local Hangar = {}
Hangar.__index = Hangar

function Hangar.new()
    return setmetatable({}, Hangar)
end

function Hangar:node()
    return ui.row{
        justify = 'center',
        gap = 24,
        self:arrow('previousPlane', 'previous', -1),
        ui.image{id = 'plane', image = Hangar.picture(preferences.get('livery')), width = 230, height = 200},
        self:arrow('nextPlane', 'next', 1),
    }
end

function Hangar.picture(livery)
    return 'ui/planes/' .. Planes.liveries[livery] .. '.webp'
end

function Hangar:arrow(id, icon, step)
    return ui.button{id = id, icon = 'ui/icons/' .. icon .. '.svg', variant = 'icon', align = 'center', accessibilityLabel = widgets.text('start.' .. id), onClick = function()
        sound.play('click')
        self:turn(step)
    end}
end

function Hangar:turn(step)
    local index = (preferences.get('livery') - 1 + step) % #Planes.liveries + 1
    preferences.set('livery', index)
    preferences.save()
    self.gui:set('plane', {image = Hangar.picture(index)})
end

return Hangar
