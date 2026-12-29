-- Text on paths: plain and rich text follow an arch of a path, the rim of a closed circle and a curve of a spline, with every glyph turned by the direction of the path at its middle and never bent, while the alignment, the offset and the distance of each path place the text along it and away from it.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local TextTest = require('categories.text.text-test')
local fonts = require('categories.text.fonts')

local TextOnPaths = haylen.class('TextOnPaths', TextTest)

TextOnPaths.code = [[
local arch = graphics2d.newTextPath(graphics2d.newPath():arc(x, y, 220, math.pi, math.pi), {alignment = 'center', distance = 12})
graphics2d.drawTextOnPath(font, 'Harbor Festival', arch, {size = 64, outlineWidth = 4, outlineColor = '#FF2A1600'})
local rim = graphics2d.newTextPath(graphics2d.newPath():arc(x, y, 120, 0, 2 * math.pi):close())
rim.offset = rim.offset + speed * dt
graphics2d.drawRichTextOnPath('[wave]Along[/wave] the [color=#FF7FE3FF]coast[/color] road', road, {family = family, size = 36})]]

TextOnPaths.alignments = {
    {id = 'start', text = 'Start'},
    {id = 'center', text = 'Center'},
    {id = 'end', text = 'End'},
}

function TextOnPaths:init(entry)
    TextOnPaths.super.init(self, entry)
    self.font = fonts.load('lilita')
    self.family = fonts.family('lilita')
    self.alignment = 'center'
    self.distance = 12
    self.running = true
end

function TextOnPaths:enter()
    self:frame{
        code = TextOnPaths.code,
        hint = 'Every glyph sits on its path and turns with it. Move the title along the arch with the alignment and lift it away with the distance.',
        controls = {
            ui.formField{label = 'Alignment of the title', ui.combo{id = 'alignment', items = TextOnPaths.alignments, selected = self.alignment, onChange = function(event) self.alignment = event.selected end}},
            ui.formField{label = 'Distance from the arch', ui.slider{id = 'distance', min = -40, max = 40, step = 1, value = self.distance, showValue = true, decimals = 0, onChange = function(event) self.distance = event.value end}},
            ui.toggle{id = 'running', text = 'Run the text around the circle', checked = self.running, onChange = function(event) self.running = event.checked end},
        },
        focus = 'alignment',
    }
end

function TextOnPaths:update(dt)
    TextOnPaths.super.update(self, dt)
    if self.rim and self.running then
        self.rim.offset = (self.rim.offset + 60 * dt) % self.rim.length
    end
end

-- The paths follow the size of the page, so they are made again only when it changes.
function TextOnPaths:build(width, height)
    if self.built == width .. 'x' .. height then
        return
    end
    self.built = width .. 'x' .. height
    local offset = self.rim and self.rim.offset or 0
    self.archPath = graphics2d.newPath():arc(width * 0.3, height * 0.5, math.min(width * 0.22, height * 0.38), math.pi, math.pi)
    self.arch = graphics2d.newTextPath(self.archPath)
    self.rimPath = graphics2d.newPath():arc(width * 0.76, height * 0.36, math.min(width * 0.13, height * 0.26), 0, 2 * math.pi):close()
    self.rim = graphics2d.newTextPath(self.rimPath, {offset = offset})
    self.roadPoints = {{width * 0.08, height * 0.86}, {width * 0.3, height * 0.7}, {width * 0.55, height * 0.92}, {width * 0.92, height * 0.74}}
    self.road = graphics2d.newTextPath(m.spline2d(self.roadPoints), {alignment = 'center', distance = 8})
    self.roadLine = graphics2d.newPath()
    local line = self.road.length
    for step = 0, 64 do
        local point = self.road:frame(line * step / 64).point
        if step == 0 then
            self.roadLine:moveTo(point.x, point.y)
        else
            self.roadLine:lineTo(point.x, point.y)
        end
    end
end

function TextOnPaths:draw(area)
    local layout = self.layout
    self:build(layout.width, layout.height)
    TextTest.fill('#FF161B28')
    self.arch.alignment = self.alignment
    self.arch.distance = self.distance

    self.archPath:stroke(0, 0, {width = 3, color = '#FF3A4560'})
    graphics2d.drawTextOnPath(self.font, 'Harbor Festival', self.arch, {size = 64, color = '#FFFFD166', outlineWidth = 4, outlineColor = '#FF2A1600'})

    self.rimPath:stroke(0, 0, {width = 3, color = '#FF3A4560'})
    graphics2d.drawTextOnPath(self.font, 'Fresh fish every morning * ', self.rim, {size = 32, color = '#FF9CFF6A'})

    self.roadLine:stroke(0, 0, {width = 18, color = '#FF2A3044', join = 'round', cap = 'round'})
    graphics2d.drawRichTextOnPath('[wave]Along[/wave] the [color=#FF7FE3FF]coast[/color] [u]road[/u]', self.road, {family = self.family, size = 36, color = '#FFE8EAF2'})
end

return TextOnPaths
