-- The look of the app as data: the palette of a calm showroom of warm paper, ink and clay, the type scale, the spacing scale and the shapes. The theme takes them and every screen reads them. Sizes are UI units of the physical scale, three quarters of a point each.
local graphics = require('haylen.graphics')
local ui = require('haylen.ui')

local Style = {}

Style.color = {
    paper = '#FFF1EDE6',
    surface = '#FFFBF9F5',
    line = '#FFE3DCD1',
    lineStrong = '#FFCDC3B5',
    ink = '#FF2B2724',
    muted = '#FF7A7168',
    clay = '#FFC7744F',
    clayDeep = '#FFA85B39',
    green = '#FF3F6B4E',
}

Style.type = {caption = 18, body = 21, label = 20, heading = 28, title = 38}

Style.space = {xxs = 4, xs = 8, s = 12, m = 16, l = 24, xl = 32}

Style.radius = {control = 12, card = 20}

Style.size = {panel = 440, bar = 76}

-- The width in UI units from which the options sit beside the chair, while a narrower window shows them under it.
Style.wideWidth = 900

-- The share of the height of the safe area that the options take under the chair on a narrow window.
Style.compactShare = 0.48

function Style.register()
    local color, type, space, radius = Style.color, Style.type, Style.space, Style.radius
    ui.addTheme({
        name = 'showroom',
        imageFilter = 'linear',
        fonts = {
            body = {size = type.body},
            caption = {size = type.caption},
            button = {size = type.label, bold = true},
            heading = {size = type.heading, bold = true},
            title = {size = type.title, bold = true},
        },
        metrics = {
            controlHeight = 56,
            controlRadius = radius.control,
            controlPaddingX = space.l,
            itemSpacing = space.s,
            panelPadding = space.l,
            panelRadius = radius.card,
            borderWidth = 1.5,
            iconSize = 26,
            listRowHeight = 72,
            contentSpacing = space.s,
            shadowSize = 18,
            shadowOffset = 4,
            focusWidth = 3,
        },
        colors = {
            background = color.paper,
            window = color.paper,
            panel = color.surface,
            raised = color.surface,
            border = color.line,
            borderStrong = color.lineStrong,
            text = color.ink,
            textMuted = color.muted,
            accent = color.clay,
            accentHover = '#FFD0845F',
            accentStrong = color.clayDeep,
            onAccent = color.surface,
            accentBackground = '#1FC7744F',
            accentText = color.clayDeep,
            selection = '#24C7744F',
            focus = color.clayDeep,
            caret = color.ink,
            success = color.green,
            successText = color.green,
            successBackground = '#1A3F6B4E',
            information = color.ink,
            onInformation = color.surface,
            track = color.lineStrong,
            shadow = '#262B2724',
        },
    }, 'light')
end

-- Gives every choice that shows a color its round swatch, a picture of the UI named after the part and the choice, such as "@swatch-fabric-sand".
function Style.registerSwatches(parts)
    for _, part in ipairs(parts) do
        for _, choice in ipairs(part.choices) do
            if choice.color then
                ui.setImage(Style.swatch(part, choice), graphics.newVectorImage(Style.swatchDocument(choice.color)))
            end
        end
    end
end

function Style.swatch(part, choice)
    return '@swatch-' .. part.id .. '-' .. choice.id
end

-- A disc of the color with a thin ring, from a color written as "#AARRGGBB".
function Style.swatchDocument(argb)
    local rgb = '#' .. argb:sub(4)
    return '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 48 48" width="48" height="48"><circle cx="24" cy="24" r="21" fill="' .. rgb .. '" stroke="#2B2724" stroke-opacity="0.2" stroke-width="1.5"/></svg>'
end

return Style
