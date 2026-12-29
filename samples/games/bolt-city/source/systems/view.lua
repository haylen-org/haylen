-- The camera of the city: it swings over the roofs behind the title, follows the mechanic over the shoulder and the car from behind, and tells where the launcher points.
local audio = require('haylen.audio')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local system = require('haylen.system')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')
local window = require('haylen.window')

local Districts = require('world.districts')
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
View.carTurn = 2.6

-- The angles between a walk and the line straight ahead or back, from which the view starts to turn with it and at which it turns the whole way. The walk goes where the view looks, so a view that turned with every walk would bend the way of a player who goes ahead or along a diagonal into a circle.
View.sideways = {from = math.rad(50), whole = math.rad(80)}

-- The meters from the chest of the mechanic within which the launcher, which reaches about as far, points from the chest at the target instead of from the hand beside it.
View.closest = 1

-- The meters from the camera to the mechanic on foot, while the launcher aims and in each car.
View.arms = {foot = 4.4, aim = 2.6, van = 7.6, compact = 6.8, truck = 10}
View.zoomStep = 0.1

-- The point over the feet that the camera turns around.
View.pivot = m.vec3(0, 1.35, 0)

-- How far to the right of the mechanic the view looks while the launcher aims, so the target stands free beside the mechanic, and how much room it keeps to a wall there.
View.shoulder = 0.85
View.shoulderRoom = 0.3

-- The view turns as it moves over the shoulder, so what stood in the middle of the picture stays there: a robot within `within` radians of the middle, or else what the middle shows, at least `least` meters away.
View.focus = {within = 0.35, least = 2.5}

-- The angles of the lens on foot, while the launcher aims and in a car at its full speed.
View.lens = {foot = math.rad(56), aim = math.rad(46), fast = math.rad(70)}

-- How slowly the view turns while the launcher aims.
View.aimTurn = 0.65

-- The angle within which the launcher helps to aim on a television, whose remote turns no view.
View.remoteAssist = 1.2

-- The swing over the roofs behind the title and the ending. The camera circles the square of the district at a radius, at the lowest of the heights from which an arc of `arc` radians is free of towers, and looks at a point over the square at the share `look` of its height, so the skyline fills the picture up to the horizon and never the ground alone. It moves `speed` radians in a second at most, starts from the angle `start` on an open circle and checks `directions` directions for towers, of which `beside` on each side of a tower stay out too.
View.roofs = {radius = 46, heights = {13, 18, 25, 34, 46}, look = 0.62, arc = 0.8, speed = 0.045, start = 0.6, directions = 24, beside = 1}

-- The meters within which the launcher helps to aim, and the seconds for which the crosshair stays on a target that is gone, such as a robot that the shot broke.
View.assistReach = 40
View.sightRest = 0.3

function View:init(city)
    self.city = city
    self.camera = graphics3d.newCamera({position = m.vec3(0, 40, 0), fieldOfView = View.lens.foot, nearPlane = 0.12, farPlane = 1600, clear = 'environment'})
    self.arm = View.arms.foot
    self.aside = 0
    self.focus = config.aim.range
    self.sight = m.vec2(0, 0)
    self.sightLeft = 0
    self.control = graphics3d.newFollowControl(self.camera, {
        pivot = View.pivot,
        distance = View.arms.foot,
        minDistance = 0.6,
        maxDistance = 14,
        minPitch = -1.15,
        maxPitch = 0.6,
        rotateSpeed = 1,
        zoomSpeed = View.zoomStep,
        margin = 0.25,
        followSmoothing = 0.06,
        probe = function(ray) return self:probe(ray) end,
    })
    self.shake = graphics3d.newCameraShake({maxAngles = m.vec3(0.03, 0.03, 0.05), maxOffset = m.vec3(0.08, 0.08, 0), decay = 2.2})
    self.idle = 0
    self.turning = 0
    self.time = 0
    self.assist = system.info().deviceKind == 'tv' and View.remoteAssist or config.aim.assist
end

function View:setDetail(rich)
    local camera = self.camera
    camera.resolutionScale = rich and 1 or 0.75
    camera.samples = rich and 4 or 1
    camera.antialiasing = not rich and 'fxaa' or nil
    camera.effects = rich and {'ambientOcclusion'} or {}
    camera.post = {effects = rich and {'bloom'} or {}, bloom = rich and {intensity = 0.07, threshold = 1.2} or nil, toneMapping = 'neutral', grading = {saturation = 1.06, contrast = 1.04}}
end

-- The distance at which a ray, such as the arm of the camera, meets a wall, the ground or the water within its length.
function View:probe(ray)
    local hit = self.city.physics:raycast(ray, {mask = 'world'})
    local nearest = hit and hit.distance
    local surface = config.sea + 0.5
    if ray.direction.y < -0.001 and ray.origin.y > surface then
        local toSea = (surface - ray.origin.y) / ray.direction.y
        if toSea < ray.length then
            nearest = math.min(nearest or toSea, toSea)
        end
    end
    return nearest
end

-- Puts the camera behind the mechanic at once.
function View:startBehind()
    local player = self.city.player
    self:lookAlong(player.car and player.car:forward() or player:facing())
end

-- Turns the camera at once, so it looks over the mechanic along a direction.
function View:lookAlong(ahead)
    local player = self.city.player
    self.camera.position = player.position + m.vec3(0, 2.4, 0) - ahead * View.arms.foot
    self.camera:lookAt(player.position + m.vec3(0, 1.4, 0))
    self.control.target = player.position
    self.control:attach()
    self.idle = 0
end

function View:wantedArm()
    local player = self.city.player
    if player.car then
        return View.arms[player.car.kind]
    end
    return player:isAiming() and View.arms.aim or View.arms.foot
end

-- The steps of zoom that ease the arm toward its length in this frame.
function View:reach(dt)
    local before = self.arm
    self.arm = m.lerp(before, self:wantedArm(), m.dampFactor(5, dt))
    return math.log(self.arm / before) / math.log(1 - View.zoomStep)
end

-- Holds the mouse for the look while the player plays, and lets it go for the menus.
function View:grab(held)
    if held and not self.grip then
        self.grip = window.addMouseMode('locked', {raw = true, owner = self.city})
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
    end
    for _, touch in ipairs(input.touches()) do
        if not ui.usingPointer(touch.id) then
            x, y = x + touch.deltaX * View.dragTurn, y + touch.deltaY * View.dragTurn
        end
    end

    local stickX, stickY = input.vector('look')
    x, y = x + stickX * View.stickTurn * dt, y + stickY * View.stickTurn * 0.7 * dt
    local speed = preferences.get('look') * (self.city.player:isAiming() and View.aimTurn or 1)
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

-- The turn of the view by itself: with the sideways walk of the mechanic, and behind the car as it goes.
function View:turnAlone(dt, walk)
    local player = self.city.player
    if player:isAiming() then
        return 0
    elseif not player.car then
        self.turning = m.lerp(self.turning, View.sidewaysShare(walk) * View.walkTurn, m.dampFactor(3, dt))
        return self.turning * dt
    elseif player.car.speed < 1.5 then
        return 0
    end
    local eye, bow = self.camera.forward, player.car:forward() * (player.car.ahead < -1 and -1 or 1)
    local apart = m.wrapAngle(math.atan(bow.x, -bow.z) - math.atan(eye.x, -eye.z))
    return apart * m.dampFactor(View.carTurn, dt)
end

-- Moves the camera behind the mechanic. The vector `walk` is how far the mechanic walks to the right and back on the screen, with a length of up to 1.
function View:update(dt, walk)
    local player = self.city.player
    local turn = self:shift(dt)
    self.control.target = player.position + self:ground() * self.aside + m.vec3(0, player.car and 0.4 or 0, 0)
    local x, y = self:readLook(dt)
    if x ~= 0 or y ~= 0 then
        self.idle, self.turning = 0, 0
    else
        self.idle = self.idle + dt
        if self.idle > (player.car and 0.6 or View.rest) then
            x = self:turnAlone(dt, walk)
        end
    end
    self.control:update(dt, {rotate = m.vec2(x + turn, y), zoom = self:reach(dt)})
    self:zoomLens(dt)
    self:moveSight(dt)
    self.shake:apply(self.camera, dt)
end

-- Moves the view over the shoulder while the launcher aims and back after it, and returns the turn that keeps what it looks at in the middle.
function View:shift(dt)
    local aiming = self.city.player:isAiming()
    if aiming and not self.aiming then
        self.focus = self:findFocus()
    end
    self.aiming = aiming
    local before = self.aside
    self.aside = m.lerp(before, aiming and self:shoulderReach() or 0, m.dampFactor(9, dt))
    return math.atan(before / self.focus) - math.atan(self.aside / self.focus)
end

-- The meters to what the player looks at as the launcher rises.
function View:findFocus()
    local camera = self.camera
    local from = camera.position + camera.forward * self.control.armLength
    local robot = self:nearLine(from, camera.forward, View.focus.within)
    return math.max(View.focus.least, (robot or self:look(from)):distance(from))
end

-- How far the view moves over the shoulder before it comes too close to a wall.
function View:shoulderReach()
    local from = self.city.player.position + View.pivot
    local wall = self:probe(m.ray3d(from, self:ground(), View.shoulder + View.shoulderRoom))
    return wall and math.max(0, wall - View.shoulderRoom) or View.shoulder
end

-- Moves the crosshair from the middle of the picture to the target that the launcher helps to aim at, and back a moment after it is gone.
function View:moveSight(dt)
    local camera = self.camera
    local x, y = camera:project(camera.position + camera.forward)
    local middle, wanted = m.vec2(x, y), m.vec2(0, 0)
    self.sightLeft = math.max(0, self.sightLeft - dt)
    if self.sightLeft > 0 then
        local targetX, targetY, depth = camera:project(self.sighted)
        wanted = depth > 0 and m.vec2(targetX, targetY) - middle or wanted
    end
    self.sight = self.sight:lerp(wanted, m.dampFactor(18, dt))
    self.crosshair = middle + self.sight
end

function View:zoomLens(dt)
    local player = self.city.player
    local wanted = player:isAiming() and View.lens.aim or View.lens.foot
    if player.car then
        wanted = m.lerp(View.lens.foot, View.lens.fast, m.smoothstep(6, 26, player.car.speed))
    end
    self.camera.fieldOfView = m.lerp(self.camera.fieldOfView, wanted, m.dampFactor(6, dt))
end

-- Whether a point of the city lies in the picture, whatever stands before it.
function View:shows(point)
    local x, y, depth = self.camera:project(point)
    return depth > 0 and viewport.visibleRect():contains(m.vec2(x, y))
end

-- The angle between a line and the way to a point, or `nil` for a point out of the reach of the help.
function View.angleTo(point, from, direction)
    local way = point - from
    local distance = way:length()
    if distance > 0.5 and distance < View.assistReach then
        return math.acos(m.clamp(way:dot(direction) / distance, -1, 1))
    end
end

-- The middle of the robot or of the stolen truck that is the nearest to a line within an angle and behind no wall, or `nil`.
function View:nearLine(from, direction, within)
    local best, least = nil, within
    for _, robot in ipairs(self.city.robots.robots) do
        if robot.alive then
            local chest = robot:middle()
            local angle = View.angleTo(chest, from, direction)
            if angle and angle < least and self:isFree(from, chest) then
                best, least = chest, angle
            end
        end
    end

    local truck = self.city.missions.runaway
    if truck and truck.alive then
        local middle = truck.position + m.vec3(0, truck.values.lift, 0)
        local angle = View.angleTo(middle, from, direction)
        if angle and angle < least and self:isFree(from, middle) then
            best = middle
        end
    end
    return best
end

-- Whether no wall stands between two points.
function View:isFree(from, to)
    local way = to - from
    return self.city.physics:raycast(m.ray3d(from, way:normalized(), way:length()), {mask = 'world'}) == nil
end

-- The point that the middle of the picture shows, seen from a point on its line.
function View:look(from)
    local reach = config.aim.range
    local ahead = self.camera.forward
    local hit = self.city.physics:raycast(m.ray3d(from, ahead, reach), {mask = {'world', 'props', 'cars', 'robots', 'people'}})
    return hit and hit.point or from + ahead * reach
end

-- The direction from the launcher to what the middle of the picture shows. Every device but the mouse gets some help to aim.
function View:aim()
    local camera, player = self.camera, self.city.player
    local helped
    if input.lastDevice() ~= 'keyboardMouse' or self.assist == View.remoteAssist then
        helped = self:nearLine(player.position + m.vec3(0, 1.1, 0), camera.forward, self.assist)
    end
    if helped then
        self.sighted, self.sightLeft = helped, View.sightRest
    end
    local target = helped or self:look(camera.position + camera.forward * self.control.armLength)
    local near = target:distance(player:chest()) < View.closest
    local direction = target - (near and player:chest() or player:gripToward(camera.forward))
    if direction:length() < 0.01 or direction:dot(camera.forward) <= 0 then
        return camera.forward
    end
    return direction:normalized()
end

-- Starts the slow swing over the roofs, which looks for its open side again once the city stands.
function View:startDrift()
    self.sweep = nil
    self.time = 0
end

-- The place of the camera over the roofs at an angle around a point and at a height.
function View.overRoofs(center, angle, height)
    return m.vec3(center.x + math.sin(angle) * View.roofs.radius, height, center.z + math.cos(angle) * View.roofs.radius)
end

-- The point over the square that the camera looks at from a height.
function View.roofTarget(center, height)
    return m.vec3(center.x, height * View.roofs.look, center.z)
end

-- The widest arc at a height without a tower between the camera and the point that it looks at or close beside that line, as its first angle and its width. Without such a tower it is the whole circle.
function View:findArc(center, height)
    local count, beside = View.roofs.directions, View.roofs.beside
    local step = math.pi * 2 / count
    local target = View.roofTarget(center, height)
    local closed = {}
    for index = 0, count - 1 do
        local way = View.overRoofs(center, index * step, height) - target
        if self:probe(m.ray3d(target, way:normalized(), way:length() + 4)) then
            for offset = -beside, beside do
                closed[(index + offset) % count] = true
            end
        end
    end

    local best, from, run = 0, 0, 0
    for index = 0, count * 2 - 1 do
        run = closed[index % count] and 0 or run + 1
        if run > best then
            best, from = run, index - run + 1
        end
    end
    if best >= count then
        return {from = View.roofs.start, width = math.pi * 2, height = height}
    end
    return {from = from * step, width = math.max(best - 1, 0) * step, height = height}
end

-- The arc at the lowest height that is wide enough, or the one at the highest.
function View:findSweep(center)
    local arc
    for _, height in ipairs(View.roofs.heights) do
        arc = self:findArc(center, height)
        if arc.width >= View.roofs.arc then
            break
        end
    end
    return arc
end

-- Swings slowly over the roofs of the district where the mechanic is, for the title and the ending. It starts at the last angle of its arc and turns around at each end.
function View:drift(dt)
    self.time = self.time + dt
    local center = self.city.missions:mark(Districts.at(self.city.player.position), 'square')
    self.sweep = self.sweep or self:findSweep(center)
    local half = math.max(self.sweep.width / 2, 0.01)
    local angle = self.sweep.from + half * (1 + math.cos(self.time * View.roofs.speed / half))
    self.camera.fieldOfView = View.lens.foot
    self.camera.position = View.overRoofs(center, angle, self.sweep.height)
    self.camera:lookAt(View.roofTarget(center, self.sweep.height))
end

function View:knock(amount)
    self.shake:addTrauma(amount)
end

-- Hears from the mechanic, with the ears turned as the camera looks.
function View:listen()
    audio.setListener({position = self.city.player.position + m.vec3(0, 1.2, 0), forward = self.camera.forward, up = self.camera.up})
end

-- The right and ahead directions of the view along the ground.
function View:ground()
    local forward = self.camera.forward
    local ahead = m.vec3(forward.x, 0, forward.z):normalized()
    return m.vec3(-ahead.z, 0, ahead.x), ahead
end

return View
