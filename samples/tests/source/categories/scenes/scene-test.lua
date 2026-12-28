-- The base of the scene tests, which push cards, overlays and menus above themselves: the action map that pops them, and a way back that starts from the top: the frame of the test keeps the focus under a card or an overlay that covers only its play area, so the cancel that reaches it closes the scene on top, and only the test itself goes back to the list.
local haylen = require('haylen')
local scene = require('haylen.scene')

local Test = require('harness.test')

local SceneTest = haylen.class('SceneTest', Test)

SceneTest.actions = {actions = {
    {name = 'back', type = 'button', bindings = {'key:escape', 'button:east'}},
    {name = 'pause', type = 'button', bindings = {'key:p', 'button:north'}},
}}

function SceneTest:frame(options)
    self:loadActions(SceneTest.actions)
    SceneTest.super.frame(self, options)
end

function SceneTest:cancel()
    local top = scene.top()
    if top == self then
        SceneTest.super.cancel(self)
    else
        top:close()
    end
end

return SceneTest
