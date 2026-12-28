-- The harbor that the tests of a match share: a pool of painted sea in a wooden frame for each machine, with the boats of the players, their wakes, the pale boats of what a machine only knows from another one, the buoys with their lamps and the beach ball, so both screens of a match read at a glance.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')

local Art = require('categories.algorithms.art')
local Cover = require('categories.algorithms.cover')
local Props = require('categories.algorithms.props')
local Test = require('harness.test')

local Harbor = haylen.class('Harbor')

-- The boat of its image, whose bow points up, and the beach ball of the atlas of the playroom.
Harbor.boatSource = {77, 14, 103, 228}
Harbor.ballSource = {152, 152, 128, 128}
-- The looks of the boats, each with the tint of its sail and its hull and the light on the water around it.
Harbor.looks = {
    blue = {tint = '#FF9CC8FF', light = m.color('#FF1F6FE0')},
    orange = {tint = '#FFFFC078', light = m.color('#FFFF8A1E')},
    green = {tint = '#FFB0FFC0', light = m.color('#FF1FA050')},
}
Harbor.ghost = '#80E8F6FF'
-- How fast a boat turns toward its way, and the speed in units per second under which it stands still.
Harbor.turnRate = 15
Harbor.still = 24
Harbor.jump = 60

function Harbor:init()
    local linear = {filter = 'linear', mipmaps = true}
    self.boats = assets.texture('interface/images/boat-top.png', linear)
    self.toys = assets.texture('stress/playroom/playroom.png', linear)
    self.sea = Cover('water')
    self.props = Props()
    self.boatOptions = {source = Harbor.boatSource, width = 0, height = 0, rotation = 0, color = nil, layer = 0}
end

-- Draws the pool of a machine with its title over it.
function Harbor:pool(left, top, width, height, title, color)
    Test.caption(title, left + width / 2, top - 22, {size = 28, color = color or Test.ink, anchor = {0.5, 1}, maxWidth = width, wrap = false, minScale = 0.6})
    self.sea:paint(left, top, width, height, 0, '#FFC8DCE8')
    Art.frame({left, top, width, height}, 2000)
end

-- Follows a boat to its new place and returns the angle that its bow points along, which `track`, a table that the test keeps for each boat, holds from frame to frame, over the seconds `dt` since the last one. A jump longer than a move of a boat, such as one of a correction, leaves the bow as it is.
function Harbor.steer(track, x, y, dt)
    local dx, dy = x - (track.x or x), y - (track.y or y)
    local moved = math.sqrt(dx * dx + dy * dy)
    track.angle = track.angle or 0
    if moved > Harbor.still * dt and moved < Harbor.jump then
        local turn = (math.atan(dy, dx) - track.angle + math.pi) % m.tau - math.pi
        track.angle = track.angle + turn * m.dampFactor(Harbor.turnRate, dt)
    end
    track.x, track.y = x, y
    return track.angle
end

-- Draws a boat `length` units long with its middle at `x`, `y`, in one of the `looks` and with a white ring around the one that the machine steers itself.
function Harbor:boat(x, y, length, angle, look, layer, own)
    local options = self.boatOptions
    graphics2d.drawCircle(x, y, length * 0.62, look.light:withAlpha(0.45), {layer = layer - 1})
    options.width, options.height = length * Harbor.boatSource[3] / Harbor.boatSource[4], length
    options.rotation, options.layer = angle + math.pi / 2, layer
    if own then
        graphics2d.drawRing(x, y, length * 0.62, 5, '#FFFFFFFF', {layer = layer - 1})
    end
    options.color = '#50001428'
    graphics2d.draw(self.boats, x + 5, y + 8, options)
    options.color = look.tint
    graphics2d.draw(self.boats, x, y, options)
end

-- Draws the pale boat of a place that a machine only heard of, inside a ring of a color.
function Harbor:ghostBoat(x, y, length, angle, color, layer)
    local options = self.boatOptions
    options.width, options.height = length * Harbor.boatSource[3] / Harbor.boatSource[4], length
    options.rotation, options.layer, options.color = angle + math.pi / 2, layer, Harbor.ghost
    graphics2d.draw(self.boats, x, y, options)
    graphics2d.drawRing(x, y, length * 0.62, 4, color, {layer = layer})
end

-- Draws a name over the sea with a dark edge that keeps it readable, above `y` with a `side` of -1 and below it with 1, faded by `alpha`.
function Harbor.name(text, x, y, side, alpha, color)
    local ink, edge = m.color(color or Test.ink), m.color('#FF0E3A52')
    graphics2d.drawText(nil, text, x, y, {size = 27, color = ink:withAlpha(alpha or 1), anchor = {0.5, side < 0 and 1 or 0}, outlineWidth = 4, outlineColor = edge:withAlpha(alpha or 1), layer = 12})
end

-- Draws a buoy with a lamp in the color of its signal, floating around `x`, `y`.
function Harbor:buoy(x, y, height, signal, layer)
    graphics2d.drawEllipse(x, y + height * 0.36, height * 0.4, height * 0.13, '#70FFFFFF', {layer = layer - 1})
    self.props:draw('buoy', x, y + height * 0.42, height, layer)
    graphics2d.drawCircle(x, y - height * 0.2, height * 0.3, m.color(signal):withAlpha(0.35), {layer = layer + 1})
    graphics2d.drawCircle(x, y - height * 0.2, height * 0.15, signal, {layer = layer + 1})
end

function Harbor:ghostBuoy(x, y, height, layer)
    self.props:draw('buoy', x, y + height * 0.42, height, layer, false, '#58E8F6FF')
end

function Harbor:ball(x, y, radius, turn, layer)
    graphics2d.drawEllipse(x + 4, y + radius * 0.7, radius, radius * 0.45, '#50001428', {layer = layer - 1})
    graphics2d.draw(self.toys, x, y, {source = Harbor.ballSource, width = radius * 2.2, height = radius * 2.2, rotation = turn, layer = layer})
end

return Harbor
