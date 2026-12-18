-- The app of the context loss check of the web: it clears the canvas to magenta and draws a green circle into a render target, which it shows in the middle of the screen, so `haylen engine test --target web` sees the textures, render targets and programs of a new GPU device draw once the browser restored a lost WebGL2 context.
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local log = require('haylen.log')
local scene = require('haylen.scene')

local size = 256
local target = graphics.newRenderTarget(size, size)
local camera = graphics2d.newCamera()
camera.x = size / 2
camera.y = size / 2

log.info('The context loss check is ready.')

scene.push({
    render = function()
        graphics2d.beginTarget(target, camera, {clear = '#FFFF00FF'})
        graphics2d.drawCircle(size / 2, size / 2, size / 2, '#FF00FF00')

        graphics2d.beginScreen()
        local bounds = graphics2d.canvasBounds()
        graphics2d.draw(target.texture, bounds.x + bounds.width / 2, bounds.y + bounds.height / 2)
    end,
})
