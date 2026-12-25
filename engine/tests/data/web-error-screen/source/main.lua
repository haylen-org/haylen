-- The app of the error screen check of the web: it clears the canvas to magenta, reads a texture back from the GPU once the key G is pressed and stops with an error once the key E is pressed, while `haylen engine test --target web` copies the report of the error screen and restarts the app from it.
local async = require('async')
local graphics = require('haylen.graphics')
local input = require('haylen.input')
local log = require('haylen.log')
local scene = require('haylen.scene')

local Check = {}

function Check.readBack()
    local target = graphics.newRenderTarget(4, 4)
    target.texture:readAsync():await()
    log.info('The error screen check read a texture back from the GPU.')
end

log.info('The error screen check is ready.')

scene.push({
    update = function()
        if input.keyPressed('e') then
            error('The error screen check stops the app.')
        elseif input.keyPressed('g') then
            async.spawn(Check.readBack)
        end
    end,
})
