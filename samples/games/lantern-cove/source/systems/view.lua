-- The camera of the cove: it drifts around the island behind the title, and behind the player it follows the mouse, the fingers and the right stick or, without any of them, turns to where the player goes.
local audio = require('haylen.audio')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local ui = require('haylen.ui')
local window = require('haylen.window')

local config = require('config')
local preferences = require('systems.preferences')

local View = haylen.class('View')

-- The radians that the view turns for a count of the mouse, for a point that a finger or a drag moves and for each second of a stick held all the way.
View.mouseTurn = 0.0024
View.dragTurn = 0.0036
View.stickTurn = 2.7

-- The seconds without a look of the player after which the view turns by itself, and how fast it does.
View.rest = 1.1
View.walkTurn = 0.7
View.boatTurn = 1.6

-- The angles between a walk and the line straight ahead or back, from which the view starts to turn with it and at which it turns the whole way. The walk goes where the view looks, so a view that turned with every walk would bend the way of a player who goes ahead or along a diagonal into a circle.
View.sideways = {from = math.rad(50), whole = math.rad(80)}

-- The meters from the camera to the player on foot and in the boat, and the share of them that a step of zoom takes.
View.footArm = 4.6
View.boatArm = 8
View.zoomStep = 0.1

function View:init(cove)
    self.cove = cove
    self.camera = graphics3d.newCamera({position = m.vec3(20, 9, 40), fieldOfView = math.rad(52), nearPlane = 0.1, farPlane = 520})
    self.arm = View.footArm
    self.control = graphics3d.newFollowControl(self.camera, {
        pivot = m.vec3(0, 1.5, 0),
        distance = View.footArm,
        minDistance = 0.6,
        maxDistance = 9,
        minPitch = -1.15,
        maxPitch = 0.45,
        rotateSpeed = 1,
        zoomSpeed = View.zoomStep,
        margin = 0.25,
        probe = function(ray) return self:probe(ray) end,
    })
    self.shake = graphics3d.newCameraShake({maxAngles = m.vec3(0.03, 0.03, 0.05), maxOffset = m.vec3(0.08, 0.08, 0), decay = 2.2})
    self.idle = 0
    self.turning = 0
    self.time = 0
end

function View:setDetail(rich)
    local camera = self.camera
    camera.resolutionScale = rich and 1 or 0.75
    camera.samples = rich and 4 or 1
    camera.antialiasing = not rich and 'fxaa' or nil
    camera.effects = rich and {'ambientOcclusion'} or {}
    camera.post = {effects = rich and {'bloom'} or {}, bloom = rich and {intensity = 0.06, threshold = 1.2} or nil, toneMapping = 'neutral', grading = {saturation = 1.06, contrast = 1.04}}
end

-- The distance at which the arm of the camera meets the ground, a wall or the surface of the sea.
function View:probe(ray)
    local nearest
    local hit = self.cove.physics:raycast(ray, {mask = {'ground', 'props'}})
    if hit then
        nearest = hit.distance
    end
    local surface = 0.45
    if ray.direction.y < -0.001 and ray.origin.y > surface then
        local toSea = (surface - ray.origin.y) / ray.direction.y
        nearest = math.min(nearest or toSea, toSea)
    end
    return nearest
end

-- Puts the camera behind the player at once, as a voyage starts.
function View:startBehind()
    local player = self.cove.player
    local ahead = player:facing()
    self.camera.position = player.position + m.vec3(0, 2.6, 0) - ahead * 4.6
    self.camera:lookAt(player.position + m.vec3(0, 1.4, 0))
    self.control.target = player.position
    self.control:attach()
    self.idle = 0
end

-- The steps of zoom that ease the arm toward its length on foot or in the boat in this frame.
function View:reach(dt)
    local wanted = self.cove.player.boat and View.boatArm or View.footArm
    local before = self.arm
    self.arm = m.lerp(before, wanted, m.dampFactor(2.5, dt))
    return math.log(self.arm / before) / math.log(1 - View.zoomStep)
end

-- Holds the mouse for the look while the player plays, and lets it go for the menus.
function View:grab(held)
    if held and not self.grip then
        self.grip = window.addMouseMode('locked', {raw = true, owner = self.cove})
    elseif not held and self.grip then
        self.grip:disconnect()
        self.grip = nil
    end
end

-- The turn that the player asked for in this frame, in radians to the right and down.
function View:readLook(dt)
    local x, y = 0, 0
    if window.mouseMode() == 'locked' then
        local dx, dy = input.mouseDelta({raw = window.mouseRaw()})
        x, y = dx * View.mouseTurn, dy * View.mouseTurn
    elseif input.mouseDown('right') and not ui.usingPointer() then
        local dx, dy = input.mouseDelta()
        x, y = dx * View.dragTurn, dy * View.dragTurn
    end
    for _, touch in ipairs(input.touches()) do
        if not ui.usingPointer(touch.id) then
            x, y = x + touch.deltaX * View.dragTurn, y + touch.deltaY * View.dragTurn
        end
    end

    local stickX, stickY = input.vector('look')
    x, y = x + stickX * View.stickTurn * dt, y + stickY * View.stickTurn * 0.7 * dt
    local speed = preferences.get('look')
    if preferences.get('invert') then
        y = -y
    end
    return x * speed, y * speed
end

-- How much the view turns with a walk, from -1 for a walk to the left to 1 for one to the right.
function View.sidewaysShare(walk)
    local angle = math.atan(math.abs(walk.x), math.abs(walk.y))
    return walk.x * m.smoothstep(View.sideways.from, View.sideways.whole, angle)
end

-- The turn of the view by itself: with the sideways walk of the player, and behind the boat as it goes.
function View:turnAlone(dt, walk)
    local player = self.cove.player
    if player.boat then
        if player.boat.speed < 0.8 then
            return 0
        end
        local eye, bow = self.camera.forward, player.boat:forward()
        local apart = m.wrapAngle(math.atan(bow.x, -bow.z) - math.atan(eye.x, -eye.z))
        return apart * m.dampFactor(View.boatTurn, dt)
    end
    self.turning = m.lerp(self.turning, View.sidewaysShare(walk) * View.walkTurn, m.dampFactor(3, dt))
    return self.turning * dt
end

-- Moves the camera behind the player. The vector `walk` is how far the player walks to the right and back on the screen, with a length of up to 1.
function View:update(dt, walk)
    self.control.target = self.cove.player.position
    local x, y = self:readLook(dt)
    if x ~= 0 or y ~= 0 then
        self.idle, self.turning = 0, 0
    else
        self.idle = self.idle + dt
        if self.idle > View.rest then
            x = self:turnAlone(dt, walk)
        end
    end
    self.control:update(dt, {rotate = m.vec2(x, y), zoom = self:reach(dt)})
    self.shake:apply(self.camera, dt)
end

-- Drifts slowly over the water before the island, for the title and the ending.
function View:drift(dt)
    self.time = self.time + dt
    local angle = 0.62 + 0.35 * math.sin(self.time * 0.05)
    self.camera.position = m.vec3(math.sin(angle) * 47, 7.5, math.cos(angle) * 47)
    self.camera:lookAt(m.vec3(-3, 6, 0))
end

function View:knock(amount)
    self.shake:addTrauma(amount)
end

-- Hears from the player, with the ears turned as the camera looks.
function View:listen(position)
    audio.setListener({position = position + m.vec3(0, 1.2, 0), forward = self.camera.forward, up = self.camera.up})
end

-- The right and ahead directions of the view along the ground.
function View:ground()
    local forward = self.camera.forward
    local ahead = m.vec3(forward.x, 0, forward.z):normalized()
    return m.vec3(-ahead.z, 0, ahead.x), ahead
end

return View
