-- The app of the XR check of the web: it asks which immersive sessions the browser runs, asks for one at its start, which the browser refuses without an input of the person, and again at the key V, draws a green room into the eyes of the session and logs its states, where the head is, the trigger of the right controller, whose motor it then runs, and its end, while `haylen engine test --target web` drives the device that the page sees.
local async = require('async')
local events = require('haylen.events')
local graphics3d = require('haylen.graphics3d')
local input = require('haylen.input')
local log = require('haylen.log')
local scene = require('haylen.scene')
local xr = require('haylen.xr')

local XrCheck = {}

function XrCheck:enter()
    self.world = graphics3d.renderWorld(scene.world(self))
    self.camera = graphics3d.newCamera({clearColor = {r = 0.05, g = 0.8, b = 0.05, a = 1}, post = {toneMapping = 'none'}})
    self.head = nil
    events.on('xrSessionStateChanged', function(change) log.info(string.format('The session of the mode "%s" is "%s".', change.mode, change.state)) end, {owner = self})

    async.spawn(function()
        for _, mode in ipairs({'immersiveVr', 'immersiveAr'}) do
            local support = xr.sessionSupportAsync(mode, {owner = self}):await()
            log.info(string.format('The mode "%s" is "%s". %s', mode, support.state, support.message or ''))
        end
        self:open('without an input of the person')
    end)
end

function XrCheck:open(when)
    async.spawn(function()
        local session, message, failure = xr.requestSessionAsync({mode = 'immersiveVr', space = 'localFloor', owner = self}):await()
        if failure then
            log.info(string.format('The session asked for %s failed with the code "%s": %s', when, failure.code, message))
            return
        end
        self.session = session
        log.info(string.format('The session asked for %s runs on "%s" in the space "%s".', when, session.runtime, session.space))
    end)
end

-- Logs the views and the place of the head whenever the head moved by a tenth of a meter.
function XrCheck:followHead()
    local viewer = self.session.viewer
    if not viewer then
        return
    end
    local head = string.format('The head is at %.1f, %.1f, %.1f with %d views of %d by %d pixels.', viewer.position.x, viewer.position.y, viewer.position.z, #self.session.views, self.session.views[1].width, self.session.views[1].height)
    if head ~= self.head then
        self.head = head
        log.info(head)
    end
end

function XrCheck:followTrigger()
    if not input.controlPressed('<xrRightHand>/trigger') then
        return
    end
    for _, source in ipairs(self.session.inputSources) do
        log.info(string.format('The trigger of the "%s" hand of the controller "%s" is pressed.', source.handedness, source.profile))
        input.rumbleDevice(source.device, {low = 0.5, high = 0.5, duration = 0.2})
    end
end

function XrCheck:update()
    if input.keyPressed('v') then
        self:open('after a key of the person')
    end
    if self.session and self.session.shown then
        self:followHead()
        self:followTrigger()
    end
end

function XrCheck:render()
    if self.session and self.session.shown then
        graphics3d.renderSession(self.world, self.session, self.camera)
    else
        graphics3d.render(self.world, self.camera)
    end
end

scene.push(XrCheck)
