-- The moving water: two copies of one tile that drift across each other, the upper one larger and faint, so the marks of the waves come and go.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')

local Water = {far = 1.7}
Water.__index = Water

function Water.new()
    return setmetatable({picture = assets.texture('art/sea.webp', {filter = 'linear', wrap = 'repeat', mipmaps = true}), time = 0}, Water)
end

function Water:update(dt)
    self.time = self.time + dt
end

-- Covers a rectangle of the canvas, whose place on the map moves the waves with it.
function Water:draw(view)
    local time, far = self.time, Water.far
    local near = {view.x + time * 9, view.y + time * 5, view.width, view.height}
    graphics2d.draw(self.picture, view.x, view.y, {source = near, pivotX = 0, pivotY = 0})
    local large = {view.x / far - time * 11 + 300, view.y / far + time * 6 + 500, view.width / far, view.height / far}
    graphics2d.draw(self.picture, view.x, view.y, {source = large, width = view.width, height = view.height, pivotX = 0, pivotY = 0, color = '#59FFFFFF'})
end

return Water
