local graphics = require('haylen.graphics')
local ui = require('haylen.ui')

local Style = {}

Style.color = {
    background = '#FF10191C',
    rail = '#FF142024',
    panel = '#FF19282D',
    raised = '#FF22343A',
    line = '#FF32464D',
    ink = '#FFF7F8F2',
    muted = '#FFB5C3C4',
    accent = '#FFF4C17B',
    teal = '#FF85DEC5',
    coral = '#FFFFA881',
    sky = '#FF87CEFB',
    violet = '#FFD1BEFA',
}

Style.card = {colors = {panel = Style.color.panel}, metrics = {panelRadius = 25}}
Style.rail = {colors = {panel = Style.color.rail}, metrics = {panelRadius = 0}}
Style.inset = {colors = {panel = '#FF142125'}, metrics = {panelRadius = 15}}

function Style.load()
    local image = graphics.newImage(4, 256)
    image:fillGradient({angle = math.pi * 0.5, stops = {{0, '#00071014'}, {0.34, '#06071014'}, {0.57, '#78071014'}, {0.8, '#C90A1316'}, {1, '#FA0A1316'}}})
    return graphics.newTexture(image, {filter = 'linear'})
end

function Style.registerTheme()
    local c = Style.color
    ui.setTheme(ui.addTheme({
        name = 'atrium',
        imageFilter = 'linear',
        colors = {
            background = c.background, window = c.background, panel = c.panel, raised = c.raised,
            border = c.line, borderStrong = '#FF4F6D74', text = c.ink, textMuted = c.muted,
            accent = c.accent, accentHover = '#FFFFD398', accentStrong = '#FFE2AA62',
            accentText = c.accent, accentBackground = '#FF3D3428', onAccent = '#FF261B10',
            selection = '#FF29433F', track = '#FF30454B', focus = '#FFFFD8A6', hover = '#2B99C9BD', pressed = '#4799C9BD',
            success = c.teal, warning = c.accent, info = c.sky, danger = '#FFE19284',
        },
        metrics = {controlHeight = 57, controlRadius = 15, panelRadius = 25, panelPadding = 26, contentSpacing = 10, iconSize = 28, controlPaddingX = 17, borderWidth = 1.3},
        fonts = {caption = {size = 18}, body = {size = 22}, button = {size = 21}, heading = {size = 28}, title = {size = 41}},
    }, 'dark'))
end

return Style
