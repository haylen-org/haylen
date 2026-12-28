-- Effects of styles over the moving landscape: a photo card whose filter functions follow the sliders, a blurred backdrop and a frosted one, a list that a gradient mask fades at its ends, a tile for each blend mode, and a plain opacity beside one that draws its node as a group.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')
local Scenery = require('categories.effects.scenery')

local Effects = haylen.class('Effects', Test)

Effects.code = [[
ui.card{style = {radius = 16, clip = 'shape', filter = {{brightness = 1.1}, {saturate = 1.4},
    {sepia = 0.3}, {blur = 2}, {dropShadow = {y = 8, blur = 16}}}}, ui.image{image = 'photo.png'}}
ui.panel{style = {backdrop = {{blur = 24}, {saturate = 1.6}}, background = '#40FFFFFF'}}
ui.scroll{style = {mask = {gradient = 'linear', angle = math.pi / 2, stops = {'#00FFFFFF',
    {color = '#FFFFFFFF', at = 0.2}, {color = '#FFFFFFFF', at = 0.8}, '#00FFFFFF'}}}}
ui.panel{style = {blendMode = 'overlay'}}  ui.panel{style = {opacity = 0.5}}]]

-- The sliders of the filter of the photo, each with its key, its label, its range and its decimals.
Effects.sliders = {
    {'brightness', 'Brightness', 0, 2, 2},
    {'contrast', 'Contrast', 0, 2, 2},
    {'saturate', 'Saturation', 0, 3, 2},
    {'grayscale', 'Grayscale', 0, 1, 2},
    {'sepia', 'Sepia', 0, 1, 2},
    {'invert', 'Invert', 0, 1, 2},
    {'hueRotate', 'Hue rotation', 0, 6.28, 2},
    {'blur', 'Blur', 0, 16, 0},
    {'shadow', 'Shadow blur', 0, 32, 0},
}
Effects.blendModes = {'multiply', 'screen', 'overlay', 'softLight', 'difference', 'colorBurn'}
Effects.photo = 'interface/images/landscape.png'
-- The text of each backdrop keeps its contrast over the bright sky: light text on the dark tint and dark text on the white haze.
Effects.blurredCaption = '#CCFFFFFF'
Effects.frostedText = '#FF172033'
Effects.frostedCaption = '#B3172033'
Effects.mask = {gradient = 'linear', angle = math.pi / 2, stops = {'#00FFFFFF', {color = '#FFFFFFFF', at = 0.2}, {color = '#FFFFFFFF', at = 0.8}, '#00FFFFFF'}}
Effects.islands = {'Coral Bay', 'Lantern Rock', 'Gull Point', 'Mossy Cove', 'Tide Pools', 'Old Lighthouse', 'Pine Hollow', 'Sandbar', 'Driftwood Beach', 'Whale Reef', 'Copper Cliffs', 'Fern Valley'}

function Effects:init(entry)
    Effects.super.init(self, entry)
    self.scenery = Scenery()
    self.look = {brightness = 1, contrast = 1, saturate = 1.2, grayscale = 0, sepia = 0.2, invert = 0, hueRotate = 0, blur = 0, shadow = 16}
    self.backdropBlur = 24
    self.opacity = 0.5
end

function Effects:enter()
    local controls = {}
    for _, slider in ipairs(Effects.sliders) do
        local key = slider[1]
        controls[#controls + 1] = ui.formField{label = slider[2], ui.slider{id = key, min = slider[3], max = slider[4], value = self.look[key], showValue = true, decimals = slider[5], onChange = function(event)
            self.look[key] = event.value
            self:apply()
        end}}
    end
    controls[#controls + 1] = ui.formField{label = 'Backdrop blur', ui.slider{id = 'backdropBlur', min = 0, max = 48, value = self.backdropBlur, showValue = true, decimals = 0, onChange = function(event)
        self.backdropBlur = event.value
        self:apply()
    end}}
    controls[#controls + 1] = ui.formField{label = 'Opacity', ui.slider{id = 'opacity', min = 0, max = 1, value = self.opacity, showValue = true, decimals = 2, onChange = function(event)
        self.opacity = event.value
        self:apply()
    end}}
    self:frame{
        hint = 'The sliders change the filter of the photo, the blur of both backdrops and the opacity of the last two cards. The landscape moves behind every card.',
        code = Effects.code,
        view = {1920, 1080},
        focus = 'brightness',
        controls = controls,
    }
    self.overlay = ui.mount(ui.scroll{id = 'effects', anchor = 'stretch', ui.row{wrap = true, gap = 24, lineGap = 24, alignItems = 'start',
        self:photoCard(),
        self:backdrops(),
        self:fadedList(),
        self:blendTiles(),
        self:opacities(),
    }}, {owner = self, layer = 1})
    self:keepInRegion(self.overlay, 'effects', 24)
    self:apply()
end

function Effects:photoCard()
    return ui.card{id = 'photo', width = layout.grown(320), gap = 8, padding = 0,
        ui.image{image = Effects.photo, height = 180, fit = 'cover', align = 'stretch'},
        ui.label{text = 'A filtered photo', font = 'heading', margin = {0, 16}},
        ui.label{id = 'photo-filter', text = '', color = 'textMuted', margin = {0, 16, 16, 16}},
    }
end

function Effects:backdrops()
    return ui.column{gap = 16, width = layout.grown(260),
        ui.panel{id = 'blurred', gap = 4, ui.label{text = 'Blurred backdrop', font = 'heading'}, ui.label{text = 'A blur under a dark tint.', style = {color = Effects.blurredCaption}}},
        ui.panel{id = 'frosted', gap = 4, ui.label{text = 'Frosted backdrop', font = 'heading'}, ui.label{text = 'A blur, a richer color and a white haze.', style = {color = Effects.frostedCaption}}},
    }
end

function Effects:fadedList()
    local rows = {}
    for index, name in ipairs(Effects.islands) do
        rows[index] = ui.label{text = string.format('%d. %s', index, name)}
    end
    return ui.panel{width = layout.grown(240), gap = 8,
        ui.label{text = 'A list that fades', font = 'heading'},
        ui.scroll{height = layout.grown(220), align = 'stretch', style = {mask = Effects.mask}, ui.column{gap = 10, padding = {16, 0}, children = rows}},
    }
end

function Effects:blendTiles()
    local tiles = {}
    for index, mode in ipairs(Effects.blendModes) do
        tiles[index] = ui.column{gap = 4,
            ui.stack{width = layout.grown(120), height = layout.grown(80), style = {radius = 12, clip = 'shape'},
                ui.image{image = Effects.photo, fit = 'cover', align = 'stretch'},
                ui.panel{align = 'stretch', style = {blendMode = mode, background = '#FFE8A33D', radius = 0, border = 0, shadows = {}}},
            },
            ui.label{text = mode, font = 'caption'},
        }
    end
    return ui.panel{gap = 8, width = layout.grown(440), ui.label{text = 'Blend modes', font = 'heading'}, ui.row{wrap = true, gap = 12, lineGap = 12, children = tiles}}
end

-- The labels side by side fade one draw at a time, while the card fades as one image, so its box never shows through its text.
function Effects:opacities()
    return ui.column{gap = 16, width = layout.grown(260),
        ui.column{id = 'plain', gap = 4, ui.label{text = 'Plain opacity', font = 'heading'}, ui.label{text = 'Labels apart fade draw by draw.'}},
        ui.card{id = 'grouped', gap = 4, ui.label{text = 'Grouped opacity', font = 'heading'}, ui.label{text = 'A box under text fades as one image.'}},
    }
end

-- The functions of the filter of the photo in the order they apply, leaving out the ones the sliders leave at rest.
function Effects:makeFilter()
    local look = self.look
    local filter = {}
    for _, slider in ipairs(Effects.sliders) do
        local key = slider[1]
        local rest = (key == 'brightness' or key == 'contrast' or key == 'saturate') and 1 or 0
        if key ~= 'shadow' and look[key] ~= rest then
            filter[#filter + 1] = {[key] = look[key]}
        end
    end
    filter[#filter + 1] = {dropShadow = {y = look.shadow / 2, blur = look.shadow, color = '#80000000'}}
    return filter
end

function Effects:apply()
    local filter = self:makeFilter()
    self.overlay:setStyle('photo', {radius = 16, clip = 'shape', filter = filter})
    self.overlay:setStyle('blurred', {radius = 16, background = '#730E1424', border = {width = 1, color = '#33FFFFFF'}, backdrop = {{blur = self.backdropBlur}}})
    self.overlay:setStyle('frosted', {radius = 16, background = '#40FFFFFF', border = {width = 1, color = '#80FFFFFF'}, color = Effects.frostedText, backdrop = {{blur = self.backdropBlur}, {saturate = 1.6}, {brightness = 1.1}}})
    self.overlay:setStyle('plain', {opacity = self.opacity})
    self.overlay:setStyle('grouped', {opacity = self.opacity})
    local names = {}
    for index, item in ipairs(filter) do
        names[index] = next(item)
    end
    self.overlay:set('photo-filter', {text = 'Filter: ' .. table.concat(names, ', ') .. '.'})
    self:status(string.format('The photo takes %d filter functions, and the backdrops blur over %.0f units.', #filter, self.backdropBlur))
end

function Effects:update(dt)
    Effects.super.update(self, dt)
    self.scenery:update(dt)
end

-- The landscape moves behind the cards, with bright balls that rise and fall, so the backdrops show what lies behind them blurred.
function Effects:draw(area)
    self.scenery:draw()
    local time = self.scenery.time
    for index = 0, 7 do
        graphics2d.drawCircle(-840 + index * 240, -120 + math.sin(time * 1.2 + index) * 260, 70, index % 2 == 0 and '#FFF0473E' or '#FF3FA7E8', {layer = 2})
    end
end

return Effects
