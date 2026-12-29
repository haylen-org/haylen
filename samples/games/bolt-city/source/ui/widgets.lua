-- Building blocks shared by the screens, so every button sounds the same and every caption over the city has the same outline.
local storage = require('haylen.storage')
local ui = require('haylen.ui')

local sound = require('systems.sound')

local Widgets = {}

-- The dark of every outline and of the fades between the screens.
Widgets.ink = '#FF1E1B33'

function Widgets.icon(name)
    return 'ui/icons/' .. name .. '.svg'
end

-- Returns a translation that the UI resolves every frame, so a language change shows at once.
function Widgets.text(key, arguments)
    return {key = key, arguments = arguments}
end

function Widgets.button(id, key, action, options)
    options = options or {}
    return ui.button{id = id, text = Widgets.text(key), variant = options.variant or 'primary', align = 'stretch', onClick = function()
        sound.play(options.sound or 'click')
        action()
    end}
end

-- White text with a dark outline, readable over the city.
function Widgets.caption(id, text, font)
    return ui.label{id = id, text = text, font = font or 'heading', color = 'onAccent', outline = Widgets.ink, outlineWidth = 4, textAlign = 'center', align = 'center'}
end

-- The name of the game in the colors of a bolt, under its bolt, at one size since it is already the largest text of the screen.
function Widgets.logo()
    return ui.column{
        align = 'center',
        gap = 0,
        ui.icon{image = Widgets.icon('bolt'), size = 128, align = 'center'},
        ui.label{text = Widgets.text('title'), maxTextScale = 1, textAlign = 'center', align = 'center', gradient = {colors = {'#FFFFF0B8', '#FFFFB436'}}, outline = Widgets.ink, outlineWidth = 9, style = {font = 'title', size = 128}},
    }
end

-- Tells the player once that the game keeps nothing in this visit, as in a second tab of a browser, whose first one holds the saves.
function Widgets.tellUnsaved()
    if storage.refusal() and not Widgets.toldUnsaved then
        Widgets.toldUnsaved = true
        ui.showMessage{text = Widgets.text('menu.unsaved'), tone = 'warning', indicator = 'icon', duration = 10, owner = Widgets}
    end
end

return Widgets
