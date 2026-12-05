local graphics = require('haylen.graphics')
local ui = require('haylen.ui')

local Style = {}

Style.color = {
    background = '#FF141720',
    rail = '#FF181C27',
    panel = '#FF202532',
    raised = '#FF292F40',
    line = '#FF383F52',
    ink = '#FFF7F8F2',
    muted = '#FFB3BED1',
    accent = '#FFF4C17B',
    teal = '#FF85DEC5',
    coral = '#FFFFA881',
    sky = '#FF87CEFB',
    violet = '#FFD1BEFA',
}

Style.card = {colors = {panel = Style.color.panel}, metrics = {panelRadius = 27}}
Style.rail = {colors = {panel = Style.color.rail}, metrics = {panelRadius = 0}}
Style.inset = {colors = {panel = '#FF191E2A'}, metrics = {panelRadius = 17}}

function Style.load()
    local image = graphics.newImage(4, 256)
    image:fillGradient({angle = math.pi * 0.5, stops = {{0, '#000A0D18'}, {0.40, '#010A0D18'}, {0.65, '#440A0D18'}, {0.83, '#C6111521'}, {1, '#F7111521'}}})
    return graphics.newTexture(image, {filter = 'linear'})
end

function Style.registerTheme()
    local c = Style.color
    ui.setTheme(ui.addTheme({
        name = 'atrium',
        imageFilter = 'linear',
        colors = {
            background = c.background, window = c.background, panel = c.panel, raised = c.raised,
            border = c.line, borderStrong = '#FF606D88', text = c.ink, textMuted = c.muted,
            accent = c.accent, accentHover = '#FFFFD398', accentStrong = '#FFE2AA62',
            accentText = c.accent, accentBackground = '#FF3D3428', onAccent = '#FF261B10',
            selection = '#FF2C3E58', track = '#FF384257', focus = '#FFB6DCFF', hover = '#2BADC6EF', pressed = '#47ADC6EF',
            success = c.teal, warning = c.accent, danger = '#FFE19284',
        },
        metrics = {controlHeight = 57, controlRadius = 15, panelRadius = 25, panelPadding = 26, contentSpacing = 10, iconSize = 28, controlPaddingX = 17, borderWidth = 1.3},
        fonts = {caption = {size = 19}, body = {size = 23}, button = {size = 22}, heading = {size = 30}, title = {size = 41}},
    }, 'dark'))
end

return Style
