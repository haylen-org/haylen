-- The night festival of the village where the particle tests show their effects: a starry sky with a moon, hills and houses with lit windows, strings of paper lanterns that sway, a square of cobbles, and the stalls, braziers, cauldrons and wooden boards that the effects belong to. The village keeps dim colors, so the particles stay the brightest thing in the view.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')
local text = require('haylen.text')

local Cover = require('categories.algorithms.cover')
local ParticleTest = require('categories.particles-2d.particle-test')
local Town = require('categories.lighting-2d.town')

local Festival = haylen.class('Festival')

Festival.atlas = 'particles-2d/festival.json'
Festival.outline = '#FF1E1B33'
Festival.starCount = 110
-- The houses alternate along the square, one every this many units, across the whole canvas.
Festival.houses = {'cottage', 'stone-house', 'cottage'}
Festival.spacing = 380
Festival.night, Festival.floor = '#FF4A5180', '#FF6A6488'
-- The largest cloud of the painted strip of clouds, in its pixels, which brings the rain in its dark tint.
Festival.cloud = {467, 70, 264, 174}
Festival.glows = {['lantern-red'] = '#50FF5A38', ['lantern-yellow'] = '#50FFC24A'}

function Festival:init()
    self.town = Town()
    self.cobbles = Cover('stone')
    self.clouds = assets.texture('camera-2d/clouds.png', {filter = 'linear'})
    self.pieces = assets.load(Festival.atlas, 'spriteAtlas2d', {filter = 'linear'})
    self.time = 0
    local random = m.random(17)
    self.stars = {}
    for index = 1, Festival.starCount do
        self.stars[index] = {x = random:range(-1900, 1900), y = random:range(-540, 120), size = random:range(1.5, 4), phase = random:range(0, m.tau)}
    end
end

function Festival:update(dt)
    self.time = self.time + dt
end

-- Draws the night sky with its twinkling stars.
function Festival:sky()
    ParticleTest.backdrop({0.025, 0.03, 0.1}, {0.17, 0.13, 0.3})
    for _, star in ipairs(self.stars) do
        graphics2d.drawCircle(star.x, star.y, star.size, {1, 0.96, 0.86, 0.45 + 0.35 * math.sin(self.time * 1.6 + star.phase)}, {layer = -9})
    end
end

-- Draws the village under the night sky, with the moon in its left corner, behind a square of cobbles whose edge lies at `ground`.
function Festival:draw(ground)
    local area, spacing = graphics2d.canvasBounds(), Festival.spacing
    self:sky()
    local moonX, moonY = area.x + 180, area.y + 170
    Festival.glow(moonX, moonY, 190, '#38B8C4FF', -9)
    ParticleTest.prop('moon', moonX, moonY, 0.5, {layer = -9, color = '#FFD8DCF4'})
    Town.strip(self.town.hills, ground + 40, 330, -8, '#FF2A3060')
    for index = math.floor(area.x / spacing), math.ceil(area:right() / spacing) do
        self.town:house(Festival.houses[index % 3 + 1], (index + 0.5) * spacing, ground + 6, index % 3 == 1 and 0.44 or 0.42, -7, 0.6, Festival.night, index % 2 == 0)
    end
    self.cobbles:paint(area.x, ground, area.width, area:bottom() - ground, -5, Festival.floor)
    graphics2d.drawRect({area.x, ground - 4, area.width, 8}, Festival.outline, {layer = -4})
end

-- Writes the name of an effect on a dark sign centered under a point, with the option that makes it in a smaller second line when one is given, which wraps within `width` units.
function Festival.caption(content, x, y, option, width)
    local titleWidth = text.measure(nil, content, {size = 40})
    local optionWidth, optionHeight = 0, 0
    if option then
        optionWidth, optionHeight = text.measure(nil, option, {size = 32, maxWidth = width or 0})
    end
    local signWidth, signHeight = math.max(titleWidth, optionWidth) + 48, option and 62 + optionHeight or 66
    graphics2d.drawShape({x - signWidth / 2, y - 8, signWidth, signHeight}, {radius = 18, color = '#D8141428', borderWidth = 3, borderColor = '#FF5A5478', layer = 19})
    ParticleTest.label(content, x, y, option, width)
end

-- Draws a soft round light around a point.
function Festival.glow(x, y, radius, color, layer)
    graphics2d.drawShape({x - radius, y - radius, radius * 2, radius * 2}, {kind = 'ellipse', color = color, softness = radius, layer = layer})
end

-- Draws a piece of the festival, such as a stall or a brazier, `height` units tall, standing on its place unless the options give another pivot.
function Festival:prop(name, x, y, height, options)
    options = options or {}
    local source = self.pieces:source(name)
    options.source, options.width, options.height = source, source.width * height / source.height, height
    options.pivotY = options.pivotY or 1
    options.layer = options.layer or 1
    graphics2d.draw(self.pieces.texture, x, y, options)
end

-- Draws a dark rain cloud whose middle lies at a point.
function Festival:rainCloud(x, y, width, layer)
    local cloud = Festival.cloud
    graphics2d.draw(self.clouds, x, y, {source = cloud, width = width, height = width * cloud[4] / cloud[3], color = '#FF7C84A8', layer = layer})
end

-- Draws a lit paper lantern that hangs from a point and sways.
function Festival:lantern(name, x, y, height, layer, sway)
    local angle = math.sin(self.time * 1.3 + x * 0.01) * (sway or 0.08)
    Festival.glow(x - math.sin(angle) * height * 0.6, y + height * 0.6, height * 1.1, Festival.glows[name], layer)
    self:prop(name, x, y, height, {pivotY = 0, rotation = angle, layer = layer})
end

-- Hangs strings of lanterns across the whole canvas from `y`, which sag by `sag` units between the points that hold them.
function Festival:strings(y, sag, layer)
    local area = graphics2d.canvasBounds()
    local span, steps = 700, 12
    for index = math.floor((area.x + span / 2) / span), math.floor((area:right() + span / 2) / span) do
        local left, points = index * span - span / 2, {}
        for step = 0, steps do
            local along = step / steps
            points[#points + 1] = left + along * span
            points[#points + 1] = y + 4 * along * (1 - along) * sag
        end
        graphics2d.drawStroke(points, {width = 6, color = Festival.outline, layer = layer})
        for step = 2, steps - 2, 2 do
            self:lantern(step % 4 == 0 and 'lantern-red' or 'lantern-yellow', points[step * 2 + 1], points[step * 2 + 2] - 2, 62, layer)
        end
    end
end

-- Draws a wooden post from `top` down to `bottom`.
function Festival.post(x, top, bottom, width, layer)
    graphics2d.drawShape({x - width / 2, top, width, bottom - top}, {radius = width * 0.3, color = '#FF7A4E2C', borderWidth = 5, borderColor = Festival.outline, layer = layer})
    graphics2d.drawRect({x - width * 0.22, top + 8, width * 0.16, bottom - top - 14}, '#60FFD090', {layer = layer})
end

-- Draws a dark board in a wooden frame, such as a window of a show or a sign behind an effect.
function Festival.board(rect, color, layer)
    local x, y, width, height = rect[1], rect[2], rect[3], rect[4]
    graphics2d.drawShape({x - 16, y - 16, width + 32, height + 32}, {radius = 18, color = color, borderWidth = 20, borderColor = Festival.outline, layer = layer})
    graphics2d.drawShape({x - 12, y - 12, width + 24, height + 24}, {radius = 14, color = '#00000000', borderWidth = 12, borderColor = '#FFA8682F', layer = layer})
    graphics2d.drawShape({x - 12, y - 12, width + 24, height + 24}, {radius = 14, color = '#00000000', borderWidth = 4, borderColor = '#FFD9A05F', layer = layer})
end

return Festival
