local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local text = require('haylen.text')
local ui = require('haylen.ui')

local Style = {}

Style.color = {
    night = '#FF020712',
    text = '#FFF3F6FF',
    muted = '#FFC0CBEA',
    faint = '#FF4D668A',
    cyan = '#FF06D7FF',
    green = '#FF00F19F',
    amber = '#FFFFCD27',
    orange = '#FFFF8D2C',
}

function Style.gradient(width, height, options)
    local image = graphics.newImage(width, height)
    image:fillGradient(options)
    return graphics.newTexture(image, {filter = 'linear'})
end

function Style.load()
    local vertical = math.pi * 0.5
    Style.backdrop = Style.gradient(4, 256, {angle = vertical, stops = {{0, '#FF050A18'}, {0.42, '#FF020A15'}, {0.79, '#FF020610'}, {1, '#FF050D1B'}}})
    Style.panel = {texture = Style.gradient(64, 128, {angle = 1.05, stops = {{0, '#FF163754'}, {0.24, '#FF071D34'}, {0.57, '#FF061424'}, {1, '#FF101A30'}}}), borderWidth = 1.7, borderColor = '#FF205485'}
    Style.energyPanel = {texture = Style.gradient(64, 128, {angle = 1.1, stops = {{0, '#FF0A2938'}, {0.28, '#FF05202B'}, {0.6, '#FF061624'}, {1, '#FF102C3F'}}}), borderWidth = 1.7, borderColor = '#FF155969'}
    Style.consolePanel = {texture = Style.gradient(96, 128, {angle = 1.28, stops = {{0, '#FF153F64'}, {0.24, '#FF0A253F'}, {0.72, '#FF061323'}, {1, '#FF121D36'}}}), borderWidth = 1.8, borderColor = '#FF286797'}
    Style.routePanel = {texture = Style.gradient(64, 128, {angle = vertical, stops = {{0, '#FF0C3054'}, {0.34, '#FF06213E'}, {1, '#FF08192F'}}}), borderWidth = 1.7, borderColor = '#FF195D99'}
    Style.mapShade = {texture = Style.gradient(4, 64, {angle = vertical, stops = {{0, '#FF0A2744'}, {0.42, '#EE092643'}, {1, '#00092643'}}})}
    Style.tripPanel = {texture = Style.gradient(64, 128, {angle = vertical, stops = {{0, '#FF08233D'}, {0.54, '#FF071529'}, {1, '#FF172852'}}}), borderWidth = 1.7, borderColor = '#FF3677BD'}
    Style.glow = {kind = 'ellipse', texture = Style.gradient(128, 128, {kind = 'radial', stops = {{0, '#FF396FC7'}, {0.5, '#77396FC7'}, {1, '#00396FC7'}}})}
    Style.glowCyan = {kind = 'ellipse', texture = Style.gradient(96, 96, {kind = 'radial', stops = {{0, '#C400F4FF'}, {0.42, '#5100BEFF'}, {1, '#0003AFFF'}}})}
    Style.glowMagenta = {kind = 'ellipse', texture = Style.gradient(96, 96, {kind = 'radial', stops = {{0, '#ADF935FF'}, {0.46, '#50BA25E9'}, {1, '#00BA25E9'}}})}
    Style.face = {kind = 'ellipse', texture = Style.gradient(128, 128, {kind = 'radial', stops = {{0, '#FF020610'}, {0.43, '#FF030815'}, {0.75, '#FF041020'}, {1, '#FF0B1631'}}})}
    Style.battery = {texture = Style.gradient(128, 4, {stops = {{0, '#FF00F17B'}, {1, '#FF00F3D0'}}})}
    Style.marker = {kind = 'ellipse', texture = Style.gradient(4, 64, {angle = vertical, stops = {{0, '#FF00B6FF'}, {0.52, '#FF0576EF'}, {1, '#FF004CBF'}}}), borderWidth = 1.5, borderColor = '#FF199DFF'}
    Style.selection = {texture = Style.gradient(96, 96, {kind = 'radial', center = {0.5, 0.85}, stops = {{0, '#FF9229E8'}, {0.36, '#FF492987'}, {1, '#FF172246'}}}), borderWidth = 1.5, borderColor = '#FF6460BC'}
end

function Style.registerTheme()
    ui.addTheme({
        name = 'cockpit',
        imageFilter = 'linear',
        colors = {
            background = Style.color.night,
            window = Style.color.night,
            panel = '#FF0B1B30',
            raised = '#FF14253E',
            border = '#FF245481',
            borderStrong = '#FF376696',
            text = Style.color.text,
            textMuted = Style.color.muted,
            hover = '#25AFCFFF',
            pressed = '#46AFCFFF',
            accent = '#FF15608C',
            accentHover = '#FF2375A1',
            accentStrong = '#FF12486A',
            accentText = '#FF76E1FF',
            selection = '#FF173B56',
            onAccent = '#FFFFFFFF',
            focus = Style.color.cyan,
        },
        metrics = {controlHeight = 48, controlRadius = 15, panelRadius = 25, iconSize = 30, controlPaddingX = 12, contentSpacing = 7},
        fonts = {body = {size = 21}, caption = {size = 17}, button = {size = 18}, heading = {size = 25}, title = {size = 31}},
    })
    ui.setTheme('cockpit')
end

local rect = {0, 0, 0, 0}
local shape = {}

function Style.drawShape(x, y, width, height, radius, color, options)
    rect[1], rect[2], rect[3], rect[4] = x, y, width, height
    shape.kind = options and options.kind or 'rectangle'
    shape.radius = radius
    shape.color = color
    shape.borderWidth = options and options.borderWidth or 0
    shape.borderColor = options and options.borderColor or '#00000000'
    shape.softness = options and options.softness or 0
    shape.texture = options and options.texture or nil
    graphics2d.drawShape(rect, shape)
end

function Style.drawCard(card, surface)
    Style.drawShape(card.x, card.y, card.width, card.height, 29, '#FFFFFFFF', surface)
end

local textStyle = {anchor = {0, 0}}
local vectorOptions = {pivotX = 0.5, pivotY = 0.5}

function Style.drawText(text, x, y, size, color, anchorX, anchorY, bold)
    textStyle.size = size
    textStyle.color = color
    textStyle.anchor[1], textStyle.anchor[2] = anchorX or 0, anchorY or 0
    textStyle.bold = bold or false
    graphics2d.drawText(nil, text, x, y, textStyle)
end

local readingText = {size = 0, bold = true}
local readingUnit = {size = 0}

function Style.drawReading(value, unit, x, y, size, unitSize, align)
    readingText.size, readingUnit.size = size, unitSize
    local numberWidth = text.measure(nil, value, readingText)
    local unitWidth = text.measure(nil, unit, readingUnit)
    local gap = 5
    local start = x - (numberWidth + gap + unitWidth) * align
    Style.drawText(value, start, y, size, Style.color.text, 0, 0.5, true)
    Style.drawText(unit, start + numberWidth + gap, y + (size - unitSize) * 0.22, unitSize, Style.color.muted, 0, 0.5)
end

function Style.drawIcon(icon, x, y, size, color)
    vectorOptions.width, vectorOptions.height = size, size
    vectorOptions.color = color
    graphics2d.drawVector(icon, x, y, vectorOptions)
end

return Style
