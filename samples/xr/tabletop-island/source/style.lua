-- The look of the app as data: the colors of the land and of the hours, and the palette, the type and the shapes of the interface.
local m = require('haylen.math')
local ui = require('haylen.ui')

local Style = {}

-- A list of colors of sRGB as the colors of linear light that the shaders take.
function Style.linear(colors)
    local result = {}
    for name, color in pairs(colors) do
        local value = m.color(color):linear()
        result[name] = {value.r, value.g, value.b, value.a}
    end
    return result
end

Style.land = Style.linear({
    sand = '#FFF3D58D',
    wetSand = '#FFDDB878',
    straw = '#FFCDB96A',
    grass = '#FF7BC74D',
    lush = '#FF4FA548',
    rock = '#FF8E88A0',
    snow = '#FFFAFCFF',
    soil = '#FF8A5638',
    clay = '#FFC9854F',
    stone = '#FF7F7896',
    shallow = '#FF48C2C8',
    deep = '#FF0F6F9C',
    foam = '#F2FFFFFF',
    depths = '#FF3FA6B4',
    bed = '#FF3E8E86',
})

-- What the light of each hour is made of. The colors of the sky paint the dome, and the ambient and the ground colors light everything from every side.
Style.hours = {
    day = {zenith = '#FF5AAEE8', horizon = '#FFD3EDF5', sea = '#FF7FC3D6', clouds = '#FFFFFFFF', cover = 0.6, stars = 0, ambient = '#FFCFE6FF', ground = '#FFB9A58E', ambientIntensity = 0.72},
    sunrise = {zenith = '#FF7F9BDD', horizon = '#FFFFD3A8', sea = '#FF8E9BC4', clouds = '#FFFFE3D0', cover = 0.6, stars = 0.05, ambient = '#FFE3CFE6', ground = '#FFAE8A7C', ambientIntensity = 0.66},
    sunset = {zenith = '#FF6A5FB4', horizon = '#FFFFA873', sea = '#FF8C6BA6', clouds = '#FFFFB794', cover = 0.65, stars = 0.1, ambient = '#FFDDB2D2', ground = '#FF9A7074', ambientIntensity = 0.62},
    night = {zenith = '#FF1B2250', horizon = '#FF46568F', sea = '#FF26335F', clouds = '#FF45549A', cover = 0.5, stars = 1, ambient = '#FF8E9CDC', ground = '#FF4A4C70', ambientIntensity = 0.62},
}

Style.sun = {color = '#FFFFF0D2', low = '#FFFFB074', intensity = 3.0}
Style.moon = {color = '#FFC0CCFF', intensity = 0.75}

-- The interface: the indigo panels, the white text and the yellow focus of the art of Haylen Island. Sizes are UI units, three quarters of a point each on the screen.
Style.color = {
    panel = '#E62F3352',
    raised = '#FF3D4269',
    line = '#FF1E1B33',
    text = '#FFFFFFFF',
    muted = '#FFC3C8E6',
    blue = '#FF2F86F6',
    blueDeep = '#FF1F62C4',
    yellow = '#FFFFC93C',
}

Style.space = {xs = 6, s = 10, m = 14, l = 22}

function Style.register()
    local color, space = Style.color, Style.space
    ui.addTheme({
        name = 'atoll',
        fonts = {
            body = {size = 21},
            caption = {size = 18},
            button = {size = 19, bold = true},
            heading = {size = 26, bold = true},
            title = {size = 32, bold = true},
        },
        metrics = {
            controlHeight = 56,
            controlRadius = 16,
            controlPaddingX = 18,
            iconSize = 46,
            itemSpacing = space.s,
            panelPadding = space.s,
            panelRadius = 24,
            borderWidth = 2,
            contentSpacing = space.xs,
            shadowSize = 16,
            shadowOffset = 4,
            focusWidth = 4,
        },
        colors = {
            background = '#FFCDEBF5',
            window = color.panel,
            panel = color.panel,
            raised = color.raised,
            border = color.line,
            borderStrong = color.line,
            text = color.text,
            textMuted = color.muted,
            accent = color.blue,
            accentHover = '#FF4C98F8',
            accentStrong = color.blueDeep,
            onAccent = color.text,
            accentBackground = '#402F86F6',
            accentText = color.yellow,
            selection = '#FF2F86F6',
            focus = color.yellow,
            information = color.raised,
            onInformation = color.text,
            track = '#FF1E1B33',
            shadow = '#401E1B33',
        },
    }, 'dark')
end

return Style
