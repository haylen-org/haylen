-- The app of the context loss check of the web: it clears the canvas to magenta, shows a green circle that it draws into a render target once, and fills a corner with a blue texture that it makes from pixels, so `haylen engine test --target web` sees that the app goes on with its state on the context that the browser restored, with its texture back and its render target drawn again.
local events = require('haylen.events')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local log = require('haylen.log')
local scene = require('haylen.scene')

local size = 256
local target = graphics.newRenderTarget(size, size)
local corner = graphics.newTexture(32, 32, {pixels = string.rep('\0\0\255\255', 32 * 32)})
local camera = graphics2d.newCamera()
camera.x = size / 2
camera.y = size / 2
local drawn = false

local Check = {}

function Check.holds(list, value)
    for _, item in ipairs(list) do
        if item == value then
            return true
        end
    end
    return false
end

log.info('The context loss check is ready.')

events.on('graphicsRestored', function(restored)
    drawn = false
    log.info(string.format('The app goes on: render target empty %s, texture empty %s.', Check.holds(restored.renderTargets, target), Check.holds(restored.textures, corner)))
end)

scene.push({
    render = function()
        if not drawn then
            graphics2d.beginTarget(target, camera, {clear = '#FFFF00FF'})
            graphics2d.drawCircle(size / 2, size / 2, size / 2, '#FF00FF00')
            drawn = true
        end

        graphics2d.beginScreen()
        local bounds = graphics2d.canvasBounds()
        graphics2d.draw(target.texture, bounds.x + bounds.width / 2, bounds.y + bounds.height / 2)
        graphics2d.draw(corner, bounds.x, bounds.y, {pivotX = 0, pivotY = 0})
    end,
})
