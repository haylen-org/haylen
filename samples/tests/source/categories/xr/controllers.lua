-- Controllers and rays: three targets on the plinth that an immersive session points at, with the controllers of its runtime or the model of Haylen at the grips, the beams of their rays, the targets that a ray meets lit and those that a trigger picked marked, and the actions of the app that the runtime reads itself. A development run reaches the runtime "simulator" without a headset, and a run without a runtime of immersive sessions shows the reason.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local ui = require('haylen.ui')
local xr = require('haylen.xr')

local OrbitView = require('harness.orbit-view')
local Stage3D = require('harness.stage3d')

local Controllers = haylen.class('Controllers', Stage3D)

Controllers.bounds = m.box3d({-1.35, 0, -0.45}, {1.35, 0.85, 0.45})
Controllers.yaw = math.rad(-18)
Controllers.pitch = math.rad(24)

-- The targets on the plinth: the word of each label, the mesh and where its middle stands, in meters.
Controllers.targets = {
    {text = 'Crate', at = m.vec3(-0.9, 0.3, 0), mesh = graphics3d.primitives.roundedBox({size = m.vec3(0.6, 0.6, 0.6), radius = 0.06})},
    {text = 'Ball', at = m.vec3(0, 0.35, 0), mesh = graphics3d.primitives.sphere({radius = 0.35, widthSegments = 48, heightSegments = 24})},
    {text = 'Drum', at = m.vec3(0.9, 0.4, 0), mesh = graphics3d.primitives.cylinder({topRadius = 0.3, bottomRadius = 0.3, height = 0.8, radialSegments = 48})},
}

-- Where the space of the session stands in the world: on the ground 2.6 meters in front of the targets, looking at them.
Controllers.headsetAt = m.vec3(0, 0, 2.6)

-- The actions of the app that the controllers press, which a runtime that keeps bindings of its own reads itself.
Controllers.actions = {
    {name = 'select', type = 'button', bindings = {'<xrLeftHand>/trigger', '<xrRightHand>/trigger'}},
    {name = 'grab', type = 'button', bindings = {'<xrLeftHand>/squeeze', '<xrRightHand>/squeeze'}},
}

Controllers.code = [[
input.defineAction({name = 'select', type = 'button', bindings = {'<xrRightHand>/trigger'}})
local session = xr.requestSessionAsync({mode = 'immersiveVr', space = 'localFloor', owner = self}):await()
local controllers = graphics3d.newXrControllers(world, {rayLength = 6})
controllers:on('press', function(event) self:pick(event.instance) end, {owner = self})
controllers:update(session, camera)
graphics3d.renderSession(world, session, camera)]]

function Controllers:enter()
    self:look({bounds = Controllers.bounds, yaw = Controllers.yaw, pitch = Controllers.pitch})
    self:ground()
    local world = self:renderWorld()
    self.items = {}
    self.labels = {}
    for _, target in ipairs(Controllers.targets) do
        local mesh = graphics3d.newMesh(target.mesh, {pickable = true})
        local instance = world:add({mesh = mesh, materials = {self:material('body')}, transform = m.compose(target.at)})
        self.items[#self.items + 1] = {instance = instance, picked = false, rays = 0}
        self.labels[#self.labels + 1] = self:label({text = target.text, at = target.at + m.vec3(0, 0.45, 0), around = Controllers.bounds})
    end
    self:legend({{'body', 'Waiting'}, {'accent', 'Under a ray'}, {'good', 'Picked'}})

    self.headset = OrbitView.newEye({position = Controllers.headsetAt})
    self.controllers = graphics3d.newXrControllers(world, {rayLength = 6})
    for _, event in ipairs({'enter', 'leave', 'press'}) do
        self.controllers:on(event, function(changed) self:follow(changed) end, {owner = self})
    end

    self:frame({
        hint = 'Open an immersive session and point the controllers at the targets. A target that a ray meets lights up, and the trigger picks it or lets it go. Without a headset, a development run shows the runtime "simulator", whose right controller aims at the mouse and pulls its trigger with the left button.',
        code = Controllers.code,
        actions = Controllers.actions,
        controls = {
            ui.button{id = 'open', text = 'Open an immersive session', variant = 'primary', onClick = function() self:open() end},
            ui.button{id = 'close', text = 'Close the session', onClick = function() self:close() end},
            ui.label{id = 'answer', text = 'Asking the runtimes.', color = 'textMuted', font = 'caption'},
        },
    })
    haylen.spawn(function()
        local answer = xr.sessionSupportAsync('immersiveVr', {owner = self}):await()
        self.support = answer
        self:set('answer', {text = Controllers.describeSupport(answer)})
    end, {owner = self})
end

function Controllers.describeSupport(answer)
    if answer.state == 'granted' or answer.state == 'prompt' then
        return string.format('Immersive sessions are "%s".', answer.state)
    end
    return string.format('Immersive sessions are "%s". %s', answer.state, answer.message or '')
end

function Controllers:open()
    if self.session and self.session.state ~= 'ended' then
        self:set('answer', {text = 'The session is open already.'})
        return
    end
    haylen.spawn(function()
        local session, message = xr.requestSessionAsync({mode = 'immersiveVr', space = 'localFloor', owner = self}):await()
        self.session = session
        self:set('answer', {text = message or ('The session runs on the runtime "' .. session.runtime .. '".')})
    end, {owner = self})
end

function Controllers:close()
    if not self.session or self.session.state == 'ended' then
        self:set('answer', {text = 'No session is open.'})
        return
    end
    self.session:close()
end

-- A ray that meets a target lights it, and a trigger pressed on a target picks it or lets it go.
function Controllers:follow(event)
    local item = self:findItem(event.instance)
    if not item then
        return
    end
    if event.type == 'enter' then
        item.rays = item.rays + 1
    elseif event.type == 'leave' then
        item.rays = math.max(item.rays - 1, 0)
    elseif event.button == 'trigger' then
        item.picked = not item.picked
    end
    self:paint(item)
end

function Controllers:findItem(instance)
    for _, item in ipairs(self.items) do
        if item.instance == instance then
            return item
        end
    end
    return nil
end

function Controllers:paint(item)
    local name = item.picked and 'good' or 'body'
    if item.rays > 0 then
        name = 'accent'
    end
    item.instance.materials = {self:material(name)}
end

-- The session takes the place of the stage while the person sees it, so the labels of the stage, which the camera of the stage places, hide meanwhile.
function Controllers:update(dt)
    Controllers.super.update(self, dt)
    local session = self.session
    local running = session ~= nil and session.state ~= 'ended'

    -- The controllers follow a session that ended too, so their models and rays leave the stage with it.
    if session then
        self.controllers:update(session, self.headset)
    end
    local seen = running and session.shown
    for _, label in ipairs(self.labels) do
        Stage3D.showLabel(label, not seen)
    end
    if not running then
        self:status('No immersive session is open.')
        return
    end
    local pointing = 0
    for _, ray in ipairs(self.controllers.rays) do
        if ray.hit then
            pointing = pointing + 1
        end
    end
    self:status(string.format('The session is "%s" with %d views and %d sources of input, %d rays on a target, "select" %s and "grab" %s.', session.state, #session.views, #session.inputSources, pointing, input.down('select') and 'down' or 'up', input.down('grab') and 'down' or 'up'))
end

function Controllers:drawViews()
    local session = self.session
    if session and session.state ~= 'ended' and session.shown then
        graphics3d.renderSession(self:renderWorld(), session, self.headset)
        return
    end
    self.orbit:render(self.stage)
end

return Controllers
