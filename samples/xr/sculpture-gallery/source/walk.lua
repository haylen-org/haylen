-- The visit on a flat screen: a camera at the height of the eyes that a drag or the right stick turns and the keys or the left stick walk over the floor of the hall. A click or a tap on the floor walks there, one on a piece starts or stops it, and the bar of the screen glides from piece to piece, which a remote needs alone.
local accessibility = require('haylen.accessibility')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local viewport = require('haylen.viewport')

local Collection = require('collection')
local Gallery = require('gallery')

local Walk = haylen.class('Walk')

Walk.eyeHeight = 1.6
Walk.speed = 2.2

-- The angle that the camera sees along the vertical of a wide view and along the horizontal of a tall one, such as a phone held upright.
Walk.wideView = math.rad(58)
Walk.tallView = math.rad(52)

-- The seconds of a glide: the least, and what each meter and each radian of turn add to it.
Walk.glide = {least = 0.35, perMeter = 0.13, perRadian = 0.25}

-- The input of a frame in which the keys and the sticks belong to the bar, so the camera only eases on.
Walk.still = {}

function Walk:init(gallery, piece)
    self.gallery = gallery
    self.camera = graphics3d.newCamera({position = Gallery.standing(piece) + m.vec3(0, Walk.eyeHeight, 0), nearPlane = 0.05, farPlane = 40, exposure = Gallery.exposure, post = {toneMapping = Gallery.toneMapping}, effects = {'ambientOcclusion'}})
    self.control = graphics3d.newFlyControl(self.camera, {mode = 'firstPerson', speed = Walk.speed, fastFactor = 1.8, minPitch = -1.1, maxPitch = 1.1, zoomSpeed = 0})
    self.place = Gallery.standing(piece)
end

-- Goes to the ring before the piece and looks at it.
function Walk:go(piece)
    self:glideTo(Gallery.standing(piece), m.quat())
end

-- Glides around the plinths to a place on the floor while the camera turns, or arrives at once while the system asks for less motion.
function Walk:glideTo(place, rotation)
    local from = self.camera.rotation
    local limits = Walk.glide
    local corners = self.gallery:route(self.place, place)
    local length = 0
    for index = 2, #corners do
        length = length + (corners[index] - corners[index - 1]):length()
    end
    local seconds = limits.least + length * limits.perMeter + from:angleTo(rotation) * limits.perRadian
    self.motion = {corners = corners, length = length, to = place, turnFrom = from, turnTo = rotation, seconds = seconds, time = 0}
    if accessibility.settings().reducedMotion then
        self.motion.time = seconds
    end
    self.gallery.teleport:mark(place)
end

-- The place that lies `distance` meters along the way through the corners.
function Walk.placeAlong(corners, distance)
    for index = 2, #corners do
        local from, to = corners[index - 1], corners[index]
        local length = (to - from):length()
        if distance < length then
            return from:lerp(to, distance / length)
        end
        distance = distance - length
    end
    return corners[#corners]
end

function Walk:followMotion(dt)
    local motion = self.motion
    motion.time = math.min(motion.time + dt, motion.seconds)
    local share = motion.time / motion.seconds
    local eased = share * share * (3 - 2 * share)
    self.place = share < 1 and Walk.placeAlong(motion.corners, eased * motion.length) or motion.to
    self.camera.position = self.place + m.vec3(0, Walk.eyeHeight, 0)
    self.camera.rotation = motion.turnFrom:slerp(motion.turnTo, eased)
    if share >= 1 then
        self.motion = nil
        self.control:attach()
        self.gallery.teleport:mark(nil)
    end
end

-- Moves the camera over the floor, from the devices while the hall holds them.
function Walk:update(dt, steering)
    local visible = viewport.visibleRect()
    local tall = visible.height > visible.width
    self.camera.fovAxis = tall and 'horizontal' or 'vertical'
    self.camera.fieldOfView = tall and Walk.tallView or Walk.wideView
    if self.motion then
        self:followMotion(dt)
        return
    end

    if steering then
        self.control:update(dt)
    else
        self.control:update(dt, Walk.still)
    end
    local eyes = self.control.position
    self.place = self.gallery:walk(self.place, m.vec3(eyes.x, 0, eyes.z))
    self.control.position = self.place + m.vec3(0, Walk.eyeHeight, 0)
end

-- Takes the taps of the frame that the bar left to the hall.
function Walk:followTaps(isOnBar)
    for _, gesture in ipairs(input.gestures()) do
        if gesture.type == 'tap' and not isOnBar(gesture.x, gesture.y) then
            self:tap(gesture.x, gesture.y)
        end
    end
end

-- A tap on a piece starts or stops it, and one on the floor walks there with the camera as it looks. A label that the tap meets first takes it itself.
function Walk:tap(x, y)
    local ray = self.camera:ray(x, y)
    local hit = self.gallery.world:raycast(ray)
    local label = self.gallery:labelDistance(ray)
    if not hit or (label and label < hit.distance) then
        return
    end
    local piece = self.gallery:pieceOf(hit.instance)
    if piece then
        Collection.toggle(piece)
        return
    end
    local place = self.gallery.teleport:aim(ray, true)
    self.gallery.teleport:hide()
    if place then
        self:glideTo(place, self.camera.rotation)
    end
end

-- Goes on from the place where a visit in a headset ended.
function Walk:resume(place)
    self.motion = nil
    self.place = place
    self.camera.position = place + m.vec3(0, Walk.eyeHeight, 0)
    self.camera.rotation = m.quat()
    self.control:attach()
end

function Walk:render()
    graphics3d.render(self.gallery.world, self.camera)
end

return Walk
