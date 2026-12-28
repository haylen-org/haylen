-- The look of the app as data: one palette, one type scale, one scale of spaces and one of corners. The theme takes them, and every card, control and chart reads them from here. Sizes are UI units of the physical scale, three quarters of a point each.
--
-- Two ideas carry the whole look. What is on or chosen is lit: it takes the warm paper of `lit` with dark ink, as a window with the lamp on. Color carries meaning alone: amber for light and energy, blue for cooling, orange for heating, green for what is safe.
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')
local ui = require('haylen.ui')

local Style = {}

Style.color = {
    page = '#FF0E1114',
    card = '#FF181C21',
    well = '#FF101316',
    raised = '#FF262C33',
    raisedHover = '#FF2E353D',
    raisedPressed = '#FF363E47',
    groove = '#FF3A434D',
    line = '#FF2A3037',
    ink = '#FFF4F6F8',
    muted = '#FFA6B0BA',
    lit = '#FFF6F0E4',
    litHover = '#FFFFFBF3',
    litPressed = '#FFE3DCCD',
    onLit = '#FF1C1913',
    amber = '#FFFFB84D',
    blue = '#FF62B6FF',
    orange = '#FFFF8F66',
    green = '#FF5FD0A5',
    red = '#FFFF7A70',
    violet = '#FFB9A2FF',
}

-- The spaces between things, in steps of four units, for every gap and padding.
Style.space = {xs = 4, s = 8, m = 12, l = 16, xl = 24}

-- The corners: cards hold tiles, and tiles hold controls, each one step rounder than what it holds.
Style.radius = {card = 28, tile = 20, control = 16, full = 999}

-- The type scale. Text is 18 units or larger everywhere but under the icons of the navigation, so a television shows it readable from the sofa.
Style.type = {caption = 18, body = 22, button = 21, heading = 24, title = 34, figure = 44, display = 92}

-- The colors of a tone: a tinted ground, the ink of an icon on it and the fill of a bar or an arc.
Style.tones = {
    amber = {ground = 'accentBackground', ink = 'accentText', fill = Style.color.amber},
    blue = {ground = 'informationBackground', ink = 'informationText', fill = Style.color.blue},
    orange = {ground = 'warningBackground', ink = 'warningText', fill = Style.color.orange},
    green = {ground = 'successBackground', ink = 'successText', fill = Style.color.green},
    neutral = {ground = 'raised', ink = 'text', fill = Style.color.muted},
}

-- The tone and the word of each mode of the climate.
Style.climate = {
    heat = {tone = 'orange', text = 'Heating to'},
    cool = {tone = 'blue', text = 'Cooling to'},
    auto = {tone = 'green', text = 'Keeping at'},
    off = {tone = 'neutral', text = 'Off'},
}

-- A segmented control is a dark groove whose picked segment is lit.
Style.segments = {colors = {raised = Style.color.well, border = Style.color.well, accent = Style.color.lit, text = Style.color.muted}, metrics = {tabPaddingX = Style.space.m}}

-- The style of a text in a size of the scale, for the numbers that stand out of a card.
function Style.text(role, size)
    return {fonts = {[role] = {size = Style.type[size]}}}
end

function Style.components()
    local c = Style.color
    local press = {transition = {duration = 'motion.short', properties = {'background', 'transform', 'color'}}}
    local lit = {
        background = c.lit, color = c.onLit, border = 0,
        hovered = {background = c.litHover}, pressed = {background = c.litPressed, transform = {scale = 0.97}},
        transition = press.transition,
    }
    return {
        button = {
            background = c.raised, border = 0, transition = press.transition,
            hovered = {background = c.raisedHover},
            pressed = {background = c.raisedPressed, transform = {scale = 0.97}},
            checked = {background = c.lit, color = c.onLit},
            ['checked.hovered'] = {background = c.litHover},
            ['checked.pressed'] = {background = c.litPressed},
            variants = {
                primary = lit,
                icon = {radius = Style.radius.full, background = '#00262C33'},
                toolbar = {background = '#00262C33', checked = {background = c.raised, color = c.ink}, ['checked.hovered'] = {background = c.raisedHover}, ['checked.pressed'] = {background = c.raisedPressed}},
            },
        },
        slider = {
            track = {background = c.groove},
            knob = {border = 0, background = c.ink, shadows = {{y = 2, blur = 6, color = '#66000000'}}},
        },
        toggle = {knob = {shadows = {{y = 1, blur = 4, color = '#59000000'}}}},
    }
end

function Style.registerTheme()
    graphics.addFontFamily('figtree', graphics.newFontFamily({regular = assets.font('fonts/figtree-regular.ttf'), bold = assets.font('fonts/figtree-semibold.ttf')}))
    local c, radius, type = Style.color, Style.radius, Style.type
    ui.setTheme(ui.addTheme({
        name = 'atrium',
        imageFilter = 'linear',
        colors = {
            background = c.page, window = c.card, panel = c.card, raised = c.raised, tooltip = c.raised, onTooltip = c.ink,
            border = c.line, borderStrong = c.groove, text = c.ink, textMuted = c.muted, track = c.groove, knob = '#FFFFFFFF',
            accent = c.amber, accentHover = '#FFFFC873', accentStrong = '#FFE8A137', onAccent = c.onLit, accentText = '#FFFFC771', accentBackground = '#2EFFB84D',
            information = c.blue, onInformation = c.onLit, informationText = '#FF8CCAFF', informationBackground = '#2E62B6FF',
            warning = c.orange, onWarning = c.onLit, warningText = '#FFFFAE8F', warningBackground = '#2EFF8F66',
            success = c.green, onSuccess = c.onLit, successText = '#FF84DFBC', successBackground = '#2B5FD0A5',
            danger = c.red, onDanger = c.onLit, dangerText = '#FFFF9C94', dangerBackground = '#2EFF7A70',
            selection = '#33FFB84D', focus = '#FFFFFFFF', hover = '#14FFFFFF', pressed = '#24FFFFFF', shadow = '#80000000',
        },
        metrics = {
            controlHeight = 60, controlRadius = radius.control, controlPaddingX = Style.space.xl, contentSpacing = 10, iconSize = 28,
            panelRadius = radius.card, panelPadding = Style.space.xl, itemSpacing = Style.space.m, borderWidth = 1.34, focusWidth = 3, focusGap = 3,
            sliderTrackHeight = 10, sliderKnobSize = 30, toggleWidth = 68, toggleHeight = 40, toggleKnobInset = 4, progressHeight = 10,
            shadowSize = 24, shadowOffset = 8, toastWidth = 560,
        },
        fonts = {
            caption = {font = 'figtree', size = type.caption}, body = {font = 'figtree', size = type.body},
            button = {font = 'figtree', size = type.button, bold = true}, heading = {font = 'figtree', size = type.heading, bold = true},
            title = {font = 'figtree', size = type.title, bold = true},
        },
        components = Style.components(),
        classes = {
            tile = {radius = radius.tile},
        },
    }, 'dark'))
end

return Style
