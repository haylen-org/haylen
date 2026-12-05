local graphics = require('haylen.graphics')
local ui = require('haylen.ui')

local Style = {}

Style.color = {
    background = '#FF1C2029',
    rail = '#FF1F2430',
    panel = '#FF232732',
    raised = '#FF2E3443',
    line = '#FF3C4559',
    ink = '#FFF1F5FF',
    muted = '#FFABB6C9',
    accent = '#FF62CEF8',
    teal = '#FF43E4CD',
    coral = '#FFFF699D',
    sky = '#FF41BFFE',
    violet = '#FFC58AFF',
    orange = '#FFFFAF5B',
    lime = '#FFA8F66A',
}

Style.card = {colors = {panel = Style.color.panel}, metrics = {panelRadius = 26}}
Style.rail = {colors = {panel = Style.color.rail}, metrics = {panelRadius = 24}}
Style.inset = {colors = {panel = '#FF1A1E28'}, metrics = {panelRadius = 20}}
Style.group = {colors = {panel = '#FF171B23'}, metrics = {panelRadius = 31}}

function Style.texture(gradient, width, height)
    local image = graphics.newImage(width, height)
    image:fillGradient(gradient)
    return graphics.newTexture(image, {filter = 'linear'})
end

function Style.load()
    return {
        shade = Style.texture({angle = math.pi * 0.5, stops = {{0, '#000A0D17'}, {0.48, '#000A0D17'}, {0.73, '#2F101520'}, {0.92, '#E0161A26'}, {1, '#FC181C27'}}}, 4, 256),
        backdrop = Style.texture({angle = math.pi * 0.29, colors = {'#FF282C38', '#FF20242E', '#FF171B24'}}, 256, 256),
    }
end

function Style.registerTheme()
    local c = Style.color
    ui.setTheme(ui.addTheme({
        name = 'atrium',
        imageFilter = 'linear',
        colors = {
            background = c.background, window = c.background, panel = c.panel, raised = c.raised,
            border = c.line, borderStrong = '#FF64738E', text = c.ink, textMuted = c.muted,
            accent = c.accent, accentHover = '#FF92E1FF', accentStrong = '#FF1EAAE6',
            accentText = c.accent, accentBackground = '#FF203B54', onAccent = '#FF0E2537',
            selection = '#FF263E57', track = '#FF384256', focus = '#FF9ADCFF', hover = '#2BA6C9F8', pressed = '#48ABCFFF',
            success = c.teal, warning = c.orange, danger = '#FFFF8BA2',
        },
        metrics = {controlHeight = 54, controlRadius = 14, panelRadius = 26, panelPadding = 22, contentSpacing = 8, iconSize = 25, controlPaddingX = 14, borderWidth = 1.3},
        fonts = {caption = {size = 17}, body = {size = 21}, button = {size = 20}, heading = {size = 27}, title = {size = 40}},
    }, 'dark'))
end

return Style
