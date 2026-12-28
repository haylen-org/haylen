-- The island in a session of XR. On the terrace of a headset the person stands at the table, walks around it with a stick or in steps, and turns with the other stick. In the room of the person the island stands on their own table. Hands and controllers hold the same things in both: a pinch takes what lies between its fingers, and a ray what it meets.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local xr = require('haylen.xr')

local Grip = require('hands.grip')
local Marker = require('view.marker')
local Placement = require('hands.placement')
local Sign = require('ui.sign')
local TouchSheet = require('view.touch-sheet')
local config = require('config')

local Visit = haylen.class('Visit')

-- The features that a session uses where the runtime or a plugin has them.
Visit.features = {'handTracking', 'planeDetection', 'hitTest', 'anchors'}

Visit.eyeHeight = 1.6
Visit.rayLength = 4

-- Where the person stands as the visit starts, in front of the table.
Visit.start = m.vec3(0, config.stand.floor, 0.82)

-- The rays whose place comes from the eyes or from a finger, which aim straight at what the person sees instead of throwing an arc.
Visit.straightRays = {gaze = true, screen = true, transientPointer = true}

Visit.welcome = {
    terrace = 'Hold the land and lift it',
    room = 'Look at a table and press to put the island there',
    ahead = 'Press to keep the island here',
}

-- The actions that a runtime with bindings of its own reads itself, so they exist before a session opens.
function Visit.defineActions()
    input.defineAction({name = 'visitWalk', type = 'vector', bindings = {'<xrLeftHand>/thumbstick'}})
    input.defineAction({name = 'visitTurn', type = 'vector', bindings = {'<xrRightHand>/thumbstick'}})
end

-- The captions lie low and beyond the table, under what the person looks at.
function Visit.captions(owner)
    return {distance = 1.4, elevation = 0.62, width = 0.6, layers = 1, owner = owner}
end

function Visit:init(view, owner)
    self.view, self.owner = view, owner
    self.camera = view.eyes
    self.sheet = TouchSheet(view.world, view.island.land)
    self.controllers = graphics3d.newXrControllers(view.world, {rayLength = Visit.rayLength, layers = 1})
    self.hands = graphics3d.newXrHands(view.world, {layers = 1})
    self.captions = view.world:addCaptions(Visit.captions(owner))
    self.placement = Placement(view.world)
    self.turning, self.posture = 'snap', 'standing'
    self.grips, self.idle = {}, {}
    self.sign = Sign(view.world, owner, {
        met = view.island.residents.met,
        setTurning = function(turning) self.turning, self.rig.turning = turning, turning end,
        setSeated = function(seated) self:sit(seated) end,
        move = function() self.placement:begin(self.session) end,
        leave = function() self:leave() end,
    })
    self.controllers:on('press', function(event) self:press(event) end, {owner = owner})
    self.controllers:on('release', function(event) self:release(event) end, {owner = owner})
end

function Visit:begin(session)
    self.session = session
    self.inRoom = session.mode == 'immersiveAr'
    self.rig = xr.newRig({eyeHeight = Visit.eyeHeight, turning = self.turning})
    self.place, self.started, self.aiming, self.vignette = Visit.start, false, nil, nil
    self.view:setInRoom(self.inRoom)
    self.sign:setInRoom(self.inRoom)
    self.camera.exposure = self.view.exposure
    if self.inRoom then
        self.camera.clearColor = m.transparent()
        self.camera.post = {toneMapping = 'none'}
    else
        self:darken()
    end
end

function Visit:isOver()
    return self.session.state == 'ended'
end

-- Asks the runtime to end the session, which the scene notices once it ended.
function Visit:leave()
    local state = self.session.state
    if state ~= 'stopping' and state ~= 'ended' then
        self.session:close()
    end
end

-- Takes everything of the visit out of the world once its session ended, and lets go of what the hands held.
function Visit:finish()
    self.aiming = nil
    for _, hold in pairs(self.grips) do
        hold.grip:release()
        hold.marker:hide()
    end
    self.controllers:update(self.session, self.camera)
    self.hands:update(self.session, self.camera)
    self.captions:clear()
    self.placement:finish()
    self.sign:setShown(false)
    self.view.teleport:hide()
    self.view:setInRoom(false)
end

-- A person who sits sees the table from the height of the eyes of one who stands.
function Visit:sit(seated)
    self.posture = seated and 'seated' or 'standing'
    self.rig:recenter(self.session, self.place, 0, self.posture)
end

-- The hold of a source of input, with a marker of its own. A source that leaves gives its hold to the next one, since some devices make a new source for every pinch.
function Visit:holdOf(id)
    if not self.grips[id] then
        self.grips[id] = table.remove(self.idle) or {grip = Grip(self.view.island, self.view.cloud, self.view.on), marker = Marker(self.view.world, self.view.block.heightField)}
    end
    return self.grips[id]
end

-- The point between the thumb and the index finger of a tracked hand in the world, or the tip of a controller.
function Visit:touchOf(source)
    if source.hand then
        for _, hand in ipairs(self.session.hands) do
            if hand.handedness == source.handedness and hand.tracked then
                local middle = (hand.joints.thumbTip.position + hand.joints.indexTip.position) / 2
                return self.rig:toWorld({position = middle, orientation = m.quat()}).position
            end
        end
    end
    return source.grip and self.rig:toWorld(source.aim).position or nil
end

function Visit:rayOf(source)
    local aim = self.rig:toWorld(source.aim)
    return m.ray3d(aim.position, aim.orientation:rotate(m.forward()))
end

-- Takes what the hand touches, or else what its ray meets. A press on nothing aims a step across the terrace. A panel under the ray takes its presses itself.
function Visit:press(event)
    if event.taken or event.button ~= 'trigger' or not self.started then
        return
    end
    if self.placement.isActive then
        self.placement:put()
        return
    end
    for _, source in ipairs(self.session.inputSources) do
        if source.id == event.source then
            self:take(source)
        end
    end
end

function Visit:take(source)
    local hold = self:holdOf(source.id)
    local touch = self:touchOf(source)
    local near = touch and self.view.things:near(touch)
    hold.isNear = near ~= nil
    local thing = near or self.view.things:alongRay(self:rayOf(source))
    if thing then
        hold.grip:grab(thing, 'pull', self:aimOf(source, hold))
    elseif not self.inRoom then
        self.aiming = source.id
    end
end

function Visit:aimOf(source, hold)
    return hold.isNear and {point = self:touchOf(source)} or {ray = self:rayOf(source)}
end

function Visit:release(event)
    if event.button ~= 'trigger' then
        return
    end
    if event.source == self.aiming then
        local landing = self.view.teleport.landing
        self.aiming = nil
        self.view.teleport:hide()
        if landing then
            self.rig:teleport(self.session, landing)
            self.place = landing
        end
    elseif self.grips[event.source] then
        self.grips[event.source].grip:release()
    end
end

-- Moves what every hand holds, and shows where each one would act.
function Visit:follow(dt)
    local seen = {}
    for _, source in ipairs(self.session.inputSources) do
        if source.aim.tracked then
            seen[source.id] = true
            local hold = self:holdOf(source.id)
            if source.id == self.aiming then
                self.view.teleport:aim(self:rayOf(source), Visit.straightRays[source.targetRayMode])
            elseif hold.grip.kind then
                hold.grip:move(self:aimOf(source, hold), dt)
            end
            self:mark(source, hold)
        end
    end
    for id, hold in pairs(self.grips) do
        if not seen[id] then
            hold.grip:release()
            hold.marker:hide()
            self.grips[id] = nil
            self.idle[#self.idle + 1] = hold
        end
    end
end

function Visit:mark(source, hold)
    local grip, at, tool = hold.grip, nil, 'pull'
    if grip.kind == 'pull' then
        at = grip.at
    elseif grip.kind == 'bowl' then
        at, tool = grip.over, 'plant'
    elseif not grip.kind and source.id ~= self.aiming and not self.placement.isActive then
        local touch = self:touchOf(source)
        local thing = touch and self.view.things:near(touch) or self.view.things:alongRay(self:rayOf(source))
        at = thing and thing.kind == 'land' and thing.point or nil
    end
    hold.marker:showRing(at, tool, tool == 'plant' and 0.016 or Grip.radius * 0.86)
    hold.marker:showSeed(grip.kind == 'bowl' and grip.at or nil)
end

-- Turns and walks the person with the sticks. The walk slides along the rim of the terrace and around the table.
function Visit:steer(dt)
    local turn = input.vector('visitTurn')
    self.rig:updateTurn(self.session, turn, dt)
    local x, y = input.vector('visitWalk')
    if x ~= 0 or y ~= 0 then
        local from = self:standing()
        self.rig:move(self.session, m.vec2(x, -y), dt)
        local to = self:standing()
        local stop = self.view.teleport:walk(from, to)
        self.rig.position = self.rig.position + (stop - to)
        self.place = stop
    end
    self.rig:update(dt)
    self:darken()
end

-- The place on the floor under the head of the person.
function Visit:standing()
    local head = self.rig:viewer(self.session).position
    return m.vec3(head.x, config.stand.floor, head.z)
end

-- Where the person looks from in the world.
function Visit:eye()
    local viewer = self.session.viewer and self.rig:viewer(self.session)
    return viewer and viewer.position or Visit.start
end

-- Darkens the edges of the views while the person moves without walking themselves.
function Visit:darken()
    local vignette = self.rig.vignette
    if vignette ~= self.vignette then
        self.vignette = vignette
        self.camera.post = {toneMapping = self.view.toneMapping, effects = {'lens'}, lens = {vignette = vignette, vignetteRoundness = 1, vignetteSmoothness = 0.8}}
    end
end

function Visit:update(dt)
    local session = self.session
    if not session.running or not session.viewer then
        return
    end
    if not self.started then
        self.started = true
        self.sign:setShown(true)
        if self.inRoom then
            self.placement:begin(session)
            self.captions:show(self.placement:seesSurfaces() and Visit.welcome.room or Visit.welcome.ahead, {duration = 8})
        else
            self.rig:recenter(session, Visit.start, 0, self.posture)
            self.captions:show(Visit.welcome.terrace, {duration = 8})
        end
    end
    if self.inRoom then
        self.placement:update(self.rig)
    else
        self:steer(dt)
    end
    self:followRig()
    self.sheet:update(dt)
    self.controllers:update(session, self.camera)
    self.hands:update(session, self.camera)
    self:follow(dt)
    -- A step may have moved the rig since, and the views draw from where it stands now.
    self:followRig()
end

function Visit:followRig()
    self.camera.position, self.camera.rotation = self.rig.origin, self.rig.rotation
end

-- Draws the views of the session. In the room of the person the island keeps the light of its own hour.
function Visit:render(mirror)
    if self.started and self.session.shown then
        graphics3d.renderSession(self.view.world, self.session, self.camera, {lightEstimate = false, mirror = mirror})
    end
end

return Visit
