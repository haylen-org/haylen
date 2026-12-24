-- SVG documents as the pictures of components, rasterized for the pixels they cover so they stay sharp at every size and UI scale, buttons that tint their icons, pictures with rounded corners and theme surfaces drawn from an SVG document.
local haylen = require('haylen')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

local SvgPictures = haylen.class('SvgPictures', Test)

SvgPictures.code = [[
ui.icon{image = 'sprites/vector/heart.svg', size = 96}  -- Drawn again for the pixels it covers.
ui.button{text = 'Tinted', icon = 'sprites/vector/bolt.svg', iconColor = 'accent'}
ui.image{image = 'interface/images/landscape.png', width = 220, height = 140, fit = 'cover', radius = 24}
ui.panel{style = {surfaces = {panel = {image = 'sprites/vector/frame.svg', slice = 28, padding = 18}}}}]]

SvgPictures.icons = {'heart', 'star', 'leaf', 'bolt', 'chat', 'gear'}
SvgPictures.sizes = {16, 24, 32, 48, 64, 96, 128}

function SvgPictures:init(entry)
    SvgPictures.super.init(self, entry)
    self.started = (ui.scale())
end

function SvgPictures.picture(name)
    return 'sprites/vector/' .. name .. '.svg'
end

function SvgPictures.captioned(node, caption)
    return ui.column{gap = 6, alignItems = 'center', node, ui.label{text = caption, font = 'caption', color = 'textMuted'}}
end

function SvgPictures:enter()
    self:frame{
        hint = 'Move the UI scale to see the icons draw again for the size they cover instead of blurring. The buttons tint their icons with "iconColor", the bolt of the list takes the color of the text of its row, and the photo rounds its corners with "radius".',
        code = SvgPictures.code,
        focus = 'scale',
        content = {self:columns()},
    }
end

function SvgPictures:exit()
    ui.setScale(self.started)
    SvgPictures.super.exit(self)
end

function SvgPictures:columns()
    local sizes = {}
    for index, size in ipairs(SvgPictures.sizes) do
        sizes[index] = ui.column{gap = 4, align = 'end', alignItems = 'center', ui.icon{image = SvgPictures.picture('heart'), size = size}, ui.label{text = tostring(size), font = 'caption', color = 'textMuted'}}
    end
    local items = {}
    for index, name in ipairs(SvgPictures.icons) do
        items[index] = {id = name, text = name:sub(1, 1):upper() .. name:sub(2), caption = 'An SVG picture in its own colors', image = SvgPictures.picture(name), iconColor = false}
        -- The bolt is drawn with currentColor and takes the color of the text of its row.
        if name == 'bolt' then
            items[index].caption, items[index].iconColor = 'Tinted like the text of its row', nil
        end
    end
    return layout.columns{
        ui.column{grow = 1, gap = 24,
            layout.section('UI scale', {ui.slider{id = 'scale', accessibilityLabel = 'UI scale', min = 0.5, max = 2, step = 0.25, value = self.started, showValue = true, onChange = function(event) ui.setScale(event.value) end}}),
            layout.section('One document at every size', {ui.row{gap = 24, wrap = true, alignItems = 'end', children = sizes}, ui.label{text = 'The same heart at sizes from 16 to 128 units.', font = 'caption', color = 'textMuted'}}),
            layout.section('Buttons', {ui.row{gap = 12, wrap = true,
                ui.button{id = 'plain', text = 'Own colors', icon = SvgPictures.picture('heart')},
                ui.button{id = 'tinted', text = 'Tinted', icon = SvgPictures.picture('bolt'), iconColor = 'accent'},
                ui.button{id = 'primary', text = 'Primary', icon = SvgPictures.picture('leaf'), variant = 'primary', iconColor = 'onAccent'},
                ui.button{id = 'toolbar', text = 'Toolbar', icon = SvgPictures.picture('gear'), variant = 'toolbar'},
                ui.imageButton{id = 'picture', accessibilityLabel = 'Star', image = SvgPictures.picture('star'), scale = 1.5},
            }}),
        },
        ui.column{grow = 1, gap = 24,
            layout.section('Rounded corners', {ui.row{gap = 16, wrap = true, alignItems = 'end',
                SvgPictures.captioned(ui.image{image = 'interface/images/landscape.png', width = 220, height = 140, fit = 'cover'}, 'Radius 0'),
                SvgPictures.captioned(ui.image{image = 'interface/images/landscape.png', width = 220, height = 140, fit = 'cover', radius = 24}, 'Radius 24'),
                SvgPictures.captioned(ui.image{image = 'interface/images/landscape.png', width = 140, height = 140, fit = 'cover', radius = 70}, 'Radius 70'),
                SvgPictures.captioned(ui.avatar{image = 'interface/images/avatar-ana.png', size = 96}, 'Avatar'),
            }}),
            layout.section('List rows', {ui.list{id = 'rows', items = items}}),
            layout.section('Surfaces', {ui.row{gap = 16, wrap = true, style = {surfaces = {
                panel = {image = SvgPictures.picture('frame'), slice = 28, padding = 18},
                button = {image = SvgPictures.picture('frame'), slice = 28, scale = 0.5, padding = 6},
            }},
                ui.panel{id = 'framed', width = 260, ui.label{text = 'A panel framed by an SVG document', wrap = true, color = 'onAccent'}},
                ui.button{id = 'framedButton', text = 'Framed button'},
            }}),
        },
    }
end

return SvgPictures
