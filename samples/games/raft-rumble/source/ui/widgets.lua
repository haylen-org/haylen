-- Pieces that the screens share, so every button sounds the same and every text on the water has the same outline.
local ui = require('haylen.ui')

local sound = require('systems.sound')

local Widgets = {outline = '#FF1E1B33'}

-- Returns a translation that the UI resolves in every frame, so a language change shows at once.
function Widgets.text(key, arguments)
    return {key = key, args = arguments}
end

function Widgets.button(id, key, action, options)
    options = options or {}
    return ui.button{id = id, text = Widgets.text(key), variant = options.variant or 'primary', align = 'stretch', grow = options.grow, width = options.width, onClick = function()
        sound.play(options.sound or 'click')
        action()
    end}
end

-- White letters with a dark outline, which read over the water and the raft.
function Widgets.caption(id, font)
    return ui.label{id = id, text = '', font = font, color = 'onAccent', outline = Widgets.outline, outlineWidth = 5, textAlign = 'center', align = 'center'}
end

-- Letters larger than any text of the theme, for the name of the game and the news of a match.
function Widgets.banner(id, text, color)
    return ui.label{id = id, text = text, font = 'title', color = color, outline = Widgets.outline, outlineWidth = 10, textAlign = 'center', align = 'center', style = {fonts = {title = {font = 'lilita', size = 128}}}}
end

return Widgets
