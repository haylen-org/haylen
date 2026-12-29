-- The app of the orientation check of the web: it takes landscape from "haylen.json", the key P locks portrait, the key L locks landscape and the key A lets the screen turn freely, and it counts its frames once a second and tells how its design lies in the window, so `haylen engine test --target web` sees it run on under the turn screen of the page.
local graphics = require('haylen.graphics')
local input = require('haylen.input')
local log = require('haylen.log')
local scene = require('haylen.scene')
local timer = require('haylen.timer')
local viewport = require('haylen.viewport')
local window = require('haylen.window')

log.info('The orientation check is ready.')
log.info(string.format('The capability "mobileGpu" is %s.', graphics.capabilities().mobileGpu))

local frames = 0
timer.every(1, function()
    log.info(string.format('The orientation check drew %d frames with its design in "%s".', frames, viewport.scaling()))
end)

scene.push({
    update = function()
        frames = frames + 1
        if input.keyPressed('p') then
            window.lockOrientationAsync('portrait')
            log.info('The orientation check locked portrait.')
        elseif input.keyPressed('l') then
            window.lockOrientationAsync('landscape')
            log.info('The orientation check locked landscape.')
        elseif input.keyPressed('a') then
            window.lockOrientationAsync('any')
            log.info('The orientation check lets the screen turn.')
        end
    end,
})
