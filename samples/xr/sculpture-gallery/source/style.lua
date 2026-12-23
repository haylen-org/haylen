-- The look of the app as data: the palette of a quiet hall of plaster, oak and brass, the type scale, the spacing scale and the shapes. The theme takes them, and the hall takes its colors. Sizes are UI units, three quarters of a point each on the screen and two millimeters each on the panels of the hall.
local ui = require('haylen.ui')

local Style = {}

Style.color = {
    plaster = '#FFF3EFE8',
    surface = '#FFFCFAF6',
    line = '#FFE2DBD0',
    lineStrong = '#FFCBC2B4',
    ink = '#FF23262B',
    muted = '#FF6E6A64',
    pine = '#FF2F6B5E',
    pineDeep = '#FF23554A',
    oak = '#FFCDB08A',
    brass = '#FFC99A4B',
}

Style.type = {caption = 18, body = 21, label = 20, heading = 28, title = 34}

Style.space = {xs = 8, s = 12, m = 16, l = 24}

Style.radius = {control = 12, card = 20}

function Style.register()
    local color, type, space, radius = Style.color, Style.type, Style.space, Style.radius
    ui.addTheme({
        name = 'gallery',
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
            contentSpacing = space.s,
            shadowSize = 18,
            shadowOffset = 4,
            focusWidth = 3,
        },
        colors = {
            background = color.plaster,
            window = color.plaster,
            panel = color.surface,
            raised = color.surface,
            border = color.line,
            borderStrong = color.lineStrong,
            text = color.ink,
            textMuted = color.muted,
            accent = color.pine,
            accentHover = '#FF3B7E70',
            accentStrong = color.pineDeep,
            onAccent = color.surface,
            accentBackground = '#1F2F6B5E',
            accentText = color.pineDeep,
            selection = '#242F6B5E',
            focus = color.pineDeep,
            caret = color.ink,
            information = color.ink,
            onInformation = color.surface,
            track = color.lineStrong,
            shadow = '#2623262B',
        },
    }, 'light')
end

return Style
