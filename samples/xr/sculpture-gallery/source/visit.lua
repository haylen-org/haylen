-- The visit in a session of XR. In a headset the person stands in the hall: a trigger or a pinch on the floor aims a step and takes it once it lets go, one on a piece starts or stops it, the right stick turns in steps and the left one walks, while the edges of the view darken. Where the device shows the room of the person, a headset with passthrough or a phone, the pieces come to them one at a time, on their own floor and with their shadow on it.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local xr = require('haylen.xr')

local Collection = require('collection')
local Gallery = require('gallery')
local Guide = require('guide')

local Visit = haylen.class('Visit')

-- The features that a session uses where the runtime or a plugin has them.
Visit.features = {'handTracking'}

Visit.eyeHeight = 1.6
Visit.rayLength = 14

-- How much nearer to a piece than its ring the person stands in their own room, in meters.
Visit.closer = 0.6

-- The rays whose place comes from the eyes or from a finger, which aim straight at what the person sees instead of throwing an arc.
Visit.straightRays = {gaze = true, screen = true, transientPointer = true}

-- What the captions tell the person as the visit starts.
Visit.welcome = {
    hall = 'Point at the floor and hold the trigger or a pinch, then let go to stand there. Point at a piece to start or stop it.',
    room = 'The piece stands on your floor. Walk around it, and pick the next one on the board.',
}

-- The actions that a runtime with bindings of its own reads itself, so they exist before a session opens.
function Visit.defineActions()
    input.defineAction({name = 'visitWalk', type = 'vector', bindings = {'<xrLeftHand>/thumbstick'}})
    input.defineAction({name = 'visitTurn', type = 'vector', bindings = {'<xrRightHand>/thumbstick'}})
end

-- The function `go` shows a piece to the person, as the bar of the screen does.
function Visit:init(gallery, owner, go)
    self.gallery = gallery
    self.camera = graphics3d.newCamera({nearPlane = 0.05, farPlane = 40, exposure = Gallery.exposure})
    self.controllers = graphics3d.newXrControllers(gallery.world, {rayLength = Visit.rayLength})
    self.hands = graphics3d.newXrHands(gallery.world)
    self.captions = gallery.world:addCaptions({owner = owner})
    self.turning, self.posture = 'snap', 'standing'
    self.guide = Guide(gallery.world, owner, {
        go = go,
        leave = function() self:leave() end,
        setTurning = function(turning) self.turning, self.rig.turning = turning, turning end,
        setSeated = function(seated) self:sit(seated) end,
    })
    self.guide:setShown(false)
    self.controllers:on('press', function(event) self:press(event) end, {owner = owner})
    self.controllers:on('release', function(event) self:release(event) end, {owner = owner})
end

-- Starts the visit of the piece in the session, which stands the person before it once the runtime tells where their head is. How the person turns and whether they sit stay from one visit to the next, as the guide shows them.
function Visit:begin(session, piece)
    self.session = session
    self.piece = piece
    self.inRoom = session.mode == 'immersiveAr'
    self.rig = xr.newRig({eyeHeight = Visit.eyeHeight, turning = self.turning})
    self.place = Gallery.standing(piece)
    self.started = false
    self.aiming = nil
    self.gallery.teleport:hide()
    self.vignette = nil
    if self.inRoom then
        self.camera.clearColor = m.transparent()
        self.camera.post = {toneMapping = 'none'}
    else
        self.camera.clearColor = m.black()
        self:darken()
    end
end

function Visit:isOver()
    return self.session.state == 'ended'
end

-- Asks the runtime to end the session, which the shell notices once it ended.
function Visit:leave()
    local state = self.session.state
    if state ~= 'stopping' and state ~= 'ended' then
        self.session:close()
    end
end

-- Takes everything of the visit out of the hall once its session ended. A trigger that was still held lets go now, and its step goes nowhere, since nobody stands in the hall any more.
function Visit:finish()
    self.aiming = nil
    self.controllers:update(self.session, self.camera)
    self.hands:update(self.session, self.camera)
    self.captions:clear()
    self.guide:setShown(false)
    self.gallery:showAlone(nil)
    self.gallery.teleport:hide()
end

-- Stands the person before the piece, looking at it. In their own room the piece comes alone.
function Visit:go(piece)
    self.piece = piece
    if not self.started then
        return
    end
    local place = Gallery.standing(piece)
    if self.inRoom then
        place = place - m.vec3(0, 0, Visit.closer)
        self.gallery:showAlone(piece)
    end
    self.rig:recenter(self.session, place, 0, self.inRoom and 'standing' or self.posture)
    self:arrive(place)
end

-- Remembers where the person stands and brings the guide to the piece beside them.
function Visit:arrive(place)
    self.place = place
    self.piece = self.gallery:nearest(place)
    self.guide:stand(Gallery.boardAt(self.piece, -1), Gallery.standing(self.piece))
    self.guide:refresh(self.piece, not self.inRoom)
end

-- A person who sits sees the hall from the height of the eyes of one who stands.
function Visit:sit(seated)
    self.posture = seated and 'seated' or 'standing'
    self.rig:recenter(self.session, self.place, 0, self.posture)
end

-- A press on a piece starts or stops it, and one anywhere else in the hall aims a step until it lets go. A board under the ray takes its presses itself.
function Visit:press(event)
    if event.taken or event.button ~= 'trigger' then
        return
    end
    local piece = event.instance and self.gallery:pieceOf(event.instance)
    if piece then
        Collection.toggle(piece)
    elseif not self.inRoom then
        self.aiming = event.source
    end
end

function Visit:release(event)
    if event.source ~= self.aiming or event.button ~= 'trigger' then
        return
    end
    local landing = self.gallery.teleport.landing
    self.aiming = nil
    self.gallery.teleport:hide()
    if landing then
        self.rig:teleport(self.session, landing)
        self:arrive(landing)
    end
end

-- Follows the ray that holds the aim of a step.
function Visit:aim()
    for _, source in ipairs(self.session.inputSources) do
        if source.id == self.aiming and source.aim.tracked then
            local aim = self.rig:toWorld(source.aim)
            self.gallery.teleport:aim(m.ray3d(aim.position, aim.orientation:rotate(m.forward())), Visit.straightRays[source.targetRayMode])
        end
    end
end

-- Turns and walks the person with the sticks. The walk slides along the walls and around the plinths, by the way that the floor leaves of it.
function Visit:steer(dt)
    local turn = input.vector('visitTurn')
    self.rig:updateTurn(self.session, turn, dt)

    local x, y = input.vector('visitWalk')
    if x ~= 0 or y ~= 0 then
        local from = self:standing()
        self.rig:move(self.session, m.vec2(x, -y), dt)
        local to = self:standing()
        local stop = self.gallery:walk(from, to)
        self.rig.position = self.rig.position + (stop - to)
        self.place = stop
        if self.gallery:nearest(stop) ~= self.piece then
            self:arrive(stop)
        end
    end
    self.rig:update(dt)
    self:darken()
end

-- The place on the floor under the head of the person.
function Visit:standing()
    local head = self.rig:viewer(self.session).position
    return m.vec3(head.x, 0, head.z)
end

-- Darkens the edges of the views while the person moves without walking themselves.
function Visit:darken()
    local vignette = self.rig.vignette
    if vignette == self.vignette then
        return
    end
    self.vignette = vignette
    self.camera.post = {toneMapping = Gallery.toneMapping, effects = {'lens'}, lens = {vignette = vignette, vignetteRoundness = 1, vignetteSmoothness = 0.8}}
end

function Visit:update(dt)
    local session = self.session
    if not session.running or not session.viewer then
        return
    end
    if not self.started then
        self.started = true
        self.guide:setShown(true)
        self:go(self.piece)
        self.captions:show(self.inRoom and Visit.welcome.room or Visit.welcome.hall, {duration = 8})
    end
    if not self.inRoom then
        self:steer(dt)
    end
    self:followRig()
    self.controllers:update(session, self.camera)
    self.hands:update(session, self.camera)
    if self.aiming then
        self:aim()
    end
    -- A step or a board may have moved the rig since, and the views draw from where it stands now.
    self:followRig()
end

function Visit:followRig()
    self.camera.position, self.camera.rotation = self.rig.origin, self.rig.rotation
end

-- Draws the views of the session. The light of the gallery stays on the pieces in the room of the person, so they keep their colors there.
function Visit:render(mirror)
    if self.started and self.session.shown then
        graphics3d.renderSession(self.gallery.world, self.session, self.camera, {lightEstimate = false, mirror = mirror})
    end
end

return Visit
