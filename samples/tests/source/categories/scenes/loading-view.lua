-- The loading view of the tests of scenes: a plaque that slides up from the bottom with a title, a bar with round ends in its groove, the percentage and the message of the load.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')

local LoadingView = haylen.class('LoadingView')

function LoadingView:init(title)
    self.title = title
end

function LoadingView:enter()
    self.shown = 0
    self.font = assets.font('text/fonts/lilita-one-regular.ttf')
end

function LoadingView:update(dt, progress, message)
    self.shown = math.min(1, self.shown + dt * 4)
end

function LoadingView:ui(progress, message)
    graphics2d.beginScreen()
    local area = graphics2d.canvasBounds()
    local width = math.min(960, area.width - 96)
    local x, y = area.x + (area.width - width) / 2, area:bottom() - 300 + (1 - self.shown) * 140
    graphics2d.drawRect(area, {0.03, 0.04, 0.08, 0.55 * self.shown})
    graphics2d.drawShape({x, y + 10, width, 230}, {radius = 32, color = '#66000000', softness = 24, layer = 1})
    graphics2d.drawShape({x, y, width, 230}, {radius = 30, color = '#F22F3352', borderWidth = 4, borderColor = '#FFFFC93C', layer = 1})
    graphics2d.drawText(self.font, self.title, x + 40, y + 52, {size = 48, anchor = {0, 0.5}, outlineWidth = 4, outlineColor = '#FF15172A', layer = 2})
    graphics2d.drawText(self.font, string.format('%d%%', math.floor(progress * 100)), x + width - 40, y + 52, {size = 48, color = '#FFFFC93C', anchor = {1, 0.5}, outlineWidth = 4, outlineColor = '#FF15172A', layer = 2})
    local bar = {x + 40, y + 104, width - 80, 34}
    graphics2d.drawShape(bar, {radius = 17, color = '#FF15172A', layer = 2})
    graphics2d.drawShape({bar[1] + 4, bar[2] + 4, math.max(26, (bar[3] - 8) * progress), 26}, {radius = 13, color = '#FF2F86F6', layer = 3})
    graphics2d.drawText(nil, message or '', x + 40, y + 180, {size = 28, color = '#FFB9C0E0', anchor = {0, 0.5}, layer = 2})
end

return LoadingView
