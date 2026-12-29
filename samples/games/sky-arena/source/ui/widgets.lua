-- Pieces that the screens share, so every button sounds the same and every text on the water has the same outline.
local ui = require('haylen.ui')

local sound = require('systems.sound')

local Widgets = {outline = '#FF1E1B33'}

-- Returns a translation that the UI resolves in every frame, so a language change shows at once.
function Widgets.text(key, arguments)
    return {key = key, arguments = arguments}
end

function Widgets.button(id, key, action, options)
    options = options or {}
    return ui.button{id = id, text = Widgets.text(key), variant = options.variant or 'primary', align = 'stretch', grow = options.grow, width = options.width, enabled = options.enabled, onClick = function()
        sound.play(options.sound or 'click')
        action()
    end}
end

-- White letters with a dark outline, which read over the sea and the islands.
function Widgets.caption(id, font)
    return ui.label{id = id, text = '', visible = false, font = font, color = 'onAccent', outline = Widgets.outline, outlineWidth = 5, textAlign = 'center', align = 'center'}
end

return Widgets
