-- The first screen: it preloads the menu, whose load brings in what the menus need.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local scene = require('haylen.scene')

local art = require('systems.art')

local boot = {}
boot.__index = boot

function boot.new()
    return setmetatable({logo = art.texture('ui/logo.png')}, boot)
end

function boot:enter()
    haylen.spawn(function()
        self.menu = require('scenes.menu').new()
        local loaded, failure = scene.preloadAsync(self.menu):await()
        if not loaded then
            error(failure, 0)
        end
        scene.replace(self.menu, {duration = 0.8, color = '#FF1B1E2B'})
    end, {owner = self})
end

function boot:render()
    graphics2d.beginScreen()
    local area = graphics2d.canvasBounds()
    local width = 720
    local x = area.x + (area.width - width) / 2
    local y = area.y + area.height * 0.74
    local progress = self.menu and scene.loadProgress(self.menu).value or 0
    graphics2d.drawRect(area, '#FF1E2138')
    graphics2d.draw(self.logo, area.x + area.width / 2, y - 60, {pivotY = 1, scaleX = 0.65, scaleY = 0.65})
    -- The bar is a pill whose fill keeps round ends from its first dot, inset by the same 6 units on every side.
    graphics2d.drawShape({x - 6, y - 6, width + 12, 30}, {radius = 15, color = '#FF15172A'})
    if progress > 0 then
        graphics2d.drawShape({x, y, math.max(width * progress, 18), 18}, {radius = 9, color = '#FF2F86F6', layer = 1})
    end
end

return boot
