-- Comfort in XR: the rig that carries the space of a session through a world larger than the room, with the five ways that spare a person the sickness of a world that moves while the body stays still. The person teleports along an arc, turns in steps or smoothly, walks with a stick while a vignette darkens the edges of the view, stands or sits, and comes back to the start. The stage shows the person, the way they look and the room of the session from outside, and a picture beside it what the person sees. A session of the runtime "inline" drives it in every window, and an immersive one in a headset.
local animation3d = require('haylen.animation3d')
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')
local xr = require('haylen.xr')

local NodeMeshes = require('categories.animation-3d.node-meshes')
local OrbitView = require('harness.orbit-view')
local Puppet = require('categories.animation-3d.puppet')
local Results = require('harness.results')
local Stage3D = require('harness.stage3d')

local Comfort = haylen.class('Comfort', Stage3D)

Comfort.yaw = math.rad(-20)
Comfort.pitch = math.rad(34)
Comfort.bounds = m.box3d({-3.1, 0, -2.1}, {3.1, 1.9, 2.1})

-- The floor that the person stands on, the pool and the column on it, in meters, and the height of the top of the floor.
Comfort.floor = m.vec3(6.2, 0.04, 4.2)
Comfort.floorTop = 0.02
Comfort.pool = {at = m.vec3(1.9, 0, -0.1), radius = 0.6, height = 0.36}
Comfort.column = {at = m.vec3(0.9, 0, -1.35), radius = 0.24, height = 1.7}

-- Where the person starts and looks, and the places that the tour teleports to. From each of them the person sees the pool and the column, before and after the turn of the tour.
Comfort.start = m.vec3(-2.1, Comfort.floorTop, 1.1)
Comfort.startFacing = math.rad(-72)
Comfort.goals = {m.vec3(-0.7, Comfort.floorTop, 1.5), m.vec3(-2.3, Comfort.floorTop, 0.3)}
Comfort.goalBox = m.box3d({-2.8, Comfort.floorTop, -1.8}, {2.8, Comfort.floorTop, 1.8})

-- The room of the session that the rig carries, in meters, and the height of the eyes of the wooden puppet that stands for the person.
Comfort.room = m.vec2(2.2, 1.7)
Comfort.roomLine = 0.045
Comfort.puppetEyes = 1.73

-- The wedge on the floor before the person that shows where they look, from its near edge to its far one in meters, and half of its angle.
Comfort.wedge = {near = 0.36, far = 0.8, half = math.rad(26)}

-- The layer of what only the stage shows: the person and their room, which their own eyes do not see.
Comfort.outsideLayer = 2

-- The throw of the arc in meters per second, its segments and the radius of its beads, and where the hand is from the eyes.
Comfort.throwSpeed = 6
Comfort.segments = 24
Comfort.beadRadius = 0.022
Comfort.hand = m.vec3(0.24, -0.5, -0.3)

-- How long the buttons push the stick that turns and the one that walks, in seconds, so the same push turns one step or smoothly.
Comfort.turnPush = 0.7
Comfort.walkPush = 1.2

-- What the test does by itself until the person takes over, and the seconds between two steps.
Comfort.tour = {'aim', 'teleport', 'left', 'walk', 'aim', 'teleport', 'right', 'walk', 'recenter'}
Comfort.tourTime = 1.7

-- The picture of what the person sees, in pixels, and the shares of the play area that it takes, of the width on any screen and of the height at most. A wide screen, such as that of a phone, crops the picture at its top and bottom.
Comfort.pictureSize = m.vec2(800, 500)
Comfort.pictureShare = m.vec2(0.35, 0.66)

Comfort.colors = {good = '#FF3BB88F', bad = '#FFF0473E', room = '#FFFFC93C', look = '#FF9B6FE0'}
Comfort.turnItems = {{id = 'snap', text = 'In steps'}, {id = 'smooth', text = 'Smooth'}}
Comfort.postureItems = {{id = 'standing', text = 'Standing'}, {id = 'seated', text = 'Seated'}}

-- The sticks and the trigger of the controllers of a headset, which do what the buttons do.
Comfort.actions = {
    {name = 'comfortTurn', type = 'vector', bindings = {'<xrRightHand>/thumbstick'}},
    {name = 'comfortWalk', type = 'vector', bindings = {'<xrLeftHand>/thumbstick'}},
    {name = 'comfortStep', type = 'button', bindings = {'<xrRightHand>/trigger'}},
}

function Comfort:enter()
    self.results = Results(self.entry.code)
    self.carrier = xr.newRig({eyeHeight = 1.6, moveSpeed = 1.2, vignetteStrength = 0.7})
    self.posture = 'standing'
    self.feet, self.facing = Comfort.start, Comfort.startFacing
    self.goal, self.goalIndex = Comfort.goals[1], 1
    self.touring, self.tourStep, self.tourLeft = true, 1, 0.6
    self.turnPush, self.turnLeft, self.walkLeft = 0, 0, 0

    local world = self:renderWorld()
    self:look({bounds = Comfort.bounds})
    self:ground()
    self:makePlace(world)
    self:makePerson(world)
    self:makeArc(world)
    self:makeViews()

    local handle = self:addHandle({id = 'landing', text = 'Aim', box = Comfort.goalBox, color = Comfort.colors.good, get = function() return self.goal end, set = function(point) self.touring = false self.goal = point end})
    handle.marker.layers = Comfort.outsideLayer
    self:label({text = 'Person', node = self.person, box = m.box3d({-0.3, 0, -0.3}, {0.3, 1.9, 0.3}), side = 'above'})
    self:legend({{Comfort.colors.look, 'Where the person looks'}, {Comfort.colors.room, 'Room of the session'}, {Comfort.colors.good, 'Lands there'}, {Comfort.colors.bad, 'No place to stand'}})
    self:frame({
        hint = 'The rig carries the room of the session through the world, always around the head. Teleport to where the arc lands, give the stick the same push with turns in steps and with smooth ones, and walk to see the edges of the view darken while the world moves. In a headset, the trigger of the right controller aims and steps, and the sticks turn and walk.',
        act = 'Step to where you point',
        actions = Comfort.actions,
        code = self:source(),
        overlay = {ui.panel{id = 'seenPanel', anchor = 'bottomRight', anchorTo = 'parent', margin = 16, padding = 10, gap = 6, ui.label{text = 'What the person sees', font = 'caption'}, ui.image{id = 'seen', image = '@comfort-view', width = Comfort.pictureSize.x * 0.65, height = Comfort.pictureSize.y * 0.65, fit = 'cover', radius = 10}}},
        controls = {
            ui.button{id = 'teleport', text = 'Teleport to the landing', variant = 'primary', onClick = function() self.touring = false self:teleport() end},
            ui.formField{label = 'Turns', ui.stepper{id = 'turning', items = Comfort.turnItems, selected = self.carrier.turning, wrap = true, onChange = function(event) self.carrier.turning = event.value self:setCode(self:source()) end}},
            ui.button{id = 'left', text = 'Push the stick to the left', onClick = function() self.touring = false self:pushTurn(-1) end},
            ui.button{id = 'right', text = 'Push the stick to the right', onClick = function() self.touring = false self:pushTurn(1) end},
            ui.button{id = 'walk', text = 'Walk ahead', onClick = function() self.touring = false self.walkLeft = Comfort.walkPush end},
            ui.formField{label = 'Vignette while moving', ui.slider{id = 'vignette', min = 0, max = 1, step = 0.05, value = self.carrier.vignetteStrength, showValue = true, decimals = 2, onChange = function(event) self.carrier.vignetteStrength = event.value self:setCode(self:source()) end}},
            ui.formField{label = 'Posture', ui.stepper{id = 'posture', items = Comfort.postureItems, selected = self.posture, wrap = true, onChange = function(event) self.posture = event.value self:recenter(self.feet, self.facing) self:setCode(self:source()) end}},
            ui.formField{label = 'Height of the eyes', ui.slider{id = 'eyes', min = 1, max = 2, step = 0.05, value = self.carrier.eyeHeight, showValue = true, decimals = 2, onChange = function(event) self.carrier.eyeHeight = event.value self:recenter(self.feet, self.facing) self:setCode(self:source()) end}},
            ui.button{id = 'recenter', text = 'Recenter at the start', onClick = function() self.touring = false self:recenter(Comfort.start, Comfort.startFacing) end},
            ui.sectionTitle{text = 'Headset'},
            ui.button{id = 'open', text = 'Open an immersive session', onClick = function() self:open() end},
            ui.button{id = 'close', text = 'Close the session', onClick = function() self:close() end},
            ui.label{id = 'answer', text = 'The runtime "inline" shows the comforts in this window.', color = 'textMuted', font = 'caption'},
        },
    })

    haylen.spawn(function()
        local session, message = xr.requestSessionAsync({mode = 'inline', space = 'local', owner = self}):await()
        self.inline, self.failure = session, message
    end, {owner = self})
end

-- The floor with a pool and a column that nobody stands on, and the navigation mesh of the rest, which the landings and the walks keep to. The top of the pool is smaller than the least region of the mesh, so nobody lands on it.
function Comfort:makePlace(world)
    local primitives = graphics3d.primitives
    local floor, pool, column = Comfort.floor, Comfort.pool, Comfort.column
    world:add({mesh = graphics3d.newMesh(primitives.roundedBox({size = floor, radius = 0.015, segments = 2}), {pickable = true}), materials = {self:material('ground')}})
    world:add({mesh = graphics3d.newMesh(primitives.cylinder({topRadius = pool.radius, bottomRadius = pool.radius, height = pool.height, radialSegments = 64}), {pickable = true}), materials = {self:material('stone')}, transform = m.compose(pool.at + m.vec3(0, pool.height / 2, 0))})
    world:add({mesh = graphics3d.newMesh(primitives.cylinder({topRadius = pool.radius - 0.08, bottomRadius = pool.radius - 0.08, height = 0.02, radialSegments = 64})), materials = {self:material('body')}, transform = m.compose(pool.at + m.vec3(0, pool.height, 0)), castsShadows = false})
    world:add({mesh = graphics3d.newMesh(primitives.cylinder({topRadius = column.radius * 0.85, bottomRadius = column.radius, height = column.height, radialSegments = 48}), {pickable = true}), materials = {self:material('stone')}, transform = m.compose(column.at + m.vec3(0, column.height / 2, 0))})
    world:add({mesh = graphics3d.newMesh(primitives.sphere({radius = column.radius, widthSegments = 48, heightSegments = 24})), materials = {self:material('body')}, transform = m.compose(column.at + m.vec3(0, column.height + 0.12, 0))})

    local plan = navigation3d.newSourceGeometry()
    plan:addBox(m.obb3d(m.vec3(0, 0, 0), nil, floor / 2))
    for _, block in ipairs({pool, column}) do
        plan:addCylinder(block.at, block.at + m.vec3(0, block.height, 0), block.radius)
    end
    self.walkable = navigation3d.buildNavMesh(plan, {agentRadius = 0.25, agentHeight = 1.8, agentMaxClimb = 0.1, cellSize = 0.08, cellHeight = 0.04})
end

-- The person, the wedge where they look and the lines of the room with an arrow at its front, all on a layer of their own that the eyes of the person leave out.
function Comfort:makePerson(world)
    local skeleton = Puppet.skeleton()
    self.person = nodes3d.tree(scene.world(self)):add({name = 'Person', position = self.feet})
    local animator = animation3d.animator(self.person:addComponent('animator3d'))
    animator.skeleton = skeleton
    animator:addClip(Puppet.gaitClip('rest'))
    animator.clip = 'rest'
    self.meshes = NodeMeshes(world)
    Puppet.dress(self.person, self.meshes, skeleton, {})

    local size, line = Comfort.room, Comfort.roomLine
    local bar = graphics3d.newMesh(graphics3d.primitives.box({size = m.vec3(1, 1, 1)}))
    local cone = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = 0, bottomRadius = 0.12, height = 0.26, radialSegments = 32}))
    self.roomParts = {
        {mesh = bar, place = m.compose({0, 0, -size.y / 2}, nil, {size.x + line, 0.012, line})},
        {mesh = bar, place = m.compose({0, 0, size.y / 2}, nil, {size.x + line, 0.012, line})},
        {mesh = bar, place = m.compose({-size.x / 2, 0, 0}, nil, {line, 0.012, size.y - line})},
        {mesh = bar, place = m.compose({size.x / 2, 0, 0}, nil, {line, 0.012, size.y - line})},
        {mesh = cone, place = m.compose({0, 0, -size.y / 2 - 0.16}, m.fromAxisAngle(m.right(), -math.pi / 2), {1, 1, 0.12})},
    }
    for _, part in ipairs(self.roomParts) do
        part.instance = world:add({mesh = part.mesh, materials = {self:material('accent', {emissive = 1})}, castsShadows = false, layers = Comfort.outsideLayer})
    end
    local wedge = Comfort.wedge
    local sector = graphics3d.primitives.ring({innerRadius = wedge.near, outerRadius = wedge.far, thetaStart = -wedge.half, thetaLength = wedge.half * 2, thetaSegments = 32})
    self.wedge = world:add({mesh = graphics3d.newMesh(sector), materials = {self:material('soft', {emissive = 1})}, castsShadows = false, layers = Comfort.outsideLayer})
    for _, piece in ipairs(self.meshes.pieces) do
        piece.instance.layers = Comfort.outsideLayer
    end
end

-- The beads of the arc of the teleport and the ring where it lands.
function Comfort:makeArc(world)
    self.arc = navigation3d.newTeleportArc({speed = Comfort.throwSpeed, segments = Comfort.segments, maxSlope = 0.3, meshDistance = 0.3})
    local bead = graphics3d.newMesh(graphics3d.primitives.sphere({radius = Comfort.beadRadius, widthSegments = 16, heightSegments = 10}))
    self.beads = {}
    for index = 1, Comfort.segments + 1 do
        self.beads[index] = world:add({mesh = bead, materials = {self:material('good', {emissive = 1.5})}, castsShadows = false, visible = false})
    end
    self.ring = world:add({mesh = graphics3d.newMesh(graphics3d.primitives.ring({innerRadius = 0.24, outerRadius = 0.31, thetaSegments = 64})), materials = {self:material('good', {emissive = 1.5})}, castsShadows = false, visible = false})
end

-- The camera that carries the views of a headset, and the one that draws what the person sees into the picture beside the stage. Neither sees the layer of the person.
function Comfort:makeViews()
    local seen = 1
    self.headset = OrbitView.newEye({layers = seen, nearPlane = 0.05})
    self.eyes = OrbitView.newEye({layers = seen, nearPlane = 0.05, fieldOfView = math.rad(75)})
    self.picture = graphics.newRenderTarget(Comfort.pictureSize.x, Comfort.pictureSize.y, {filter = 'linear'})
    ui.setImage('@comfort-view', self.picture)
end

function Comfort:exit()
    ui.removeImage('@comfort-view')
    Comfort.super.exit(self)
end

function Comfort:open()
    if self.immersive and self.immersive.state ~= 'ended' then
        self:set('answer', {text = 'The session is open already.'})
        return
    end
    self.touring = false
    haylen.spawn(function()
        local session, message = xr.requestSessionAsync({mode = 'immersiveVr', space = 'localFloor', owner = self}):await()
        self.immersive = session
        self:set('answer', {text = message or ('The session runs on the runtime "' .. session.runtime .. '".')})
    end, {owner = self})
end

function Comfort:close()
    if not self.immersive or self.immersive.state == 'ended' then
        self:set('answer', {text = 'No immersive session is open.'})
        return
    end
    self.immersive:close()
end

-- The session that the rig carries: the immersive one while a headset shows it, and the one of this window otherwise. The rig moves around the head, which a session knows from its first frame on.
function Comfort:findSession()
    for _, session in ipairs({self.immersive or false, self.inline or false}) do
        if session and session.running and session.viewer then
            return session
        end
    end
    return nil
end

-- A push of the stick lasts as long for a turn in steps as for a smooth one, so the two turns compare.
function Comfort:pushTurn(axis)
    self.turnPush, self.turnLeft = axis, Comfort.turnPush
end

function Comfort:recenter(point, facing)
    if self.session then
        self.carrier:recenter(self.session, point, facing, self.posture)
        self:readPerson()
    end
end

-- Steps to where the arc of this frame lands, and keeps the way that the person looks.
function Comfort:teleport()
    if self.session and self.landing then
        self.carrier:teleport(self.session, self.landing)
        self:readPerson()
    end
end

-- A tap aims at the floor and steps there at once.
function Comfort:act(ray)
    local hit = ray:cast(m.plane3dFromPoint(m.up(), Comfort.start))
    if hit and self.session then
        self.touring = false
        local box = Comfort.goalBox
        self.goal = m.vec3(m.clamp(hit.point.x, box.min.x, box.max.x), box.min.y, m.clamp(hit.point.z, box.min.z, box.max.z))
        self:aim()
        self:teleport()
    end
end

-- Where the feet of the person stand and the yaw that the head looks along, which the rig keeps when the session changes.
function Comfort:readPerson()
    local head = self.carrier:viewer(self.session)
    local ahead = head.orientation:rotate(m.forward())
    self.head = head
    self.feet = m.vec3(head.position.x, Comfort.floorTop, head.position.z)
    self.facing = math.atan(-ahead.x, -ahead.z)
end

-- The sticks of a headset and the pushes of the buttons turn and walk the person. A walk slides along the edges of the floor and of what stands on it.
function Comfort:steer(dt)
    local rig, session = self.carrier, self.session
    local turn = input.vector('comfortTurn')
    if self.turnLeft > 0 then
        self.turnLeft = self.turnLeft - dt
        turn = self.turnPush
    end
    rig:updateTurn(session, turn, dt)

    local x, y = input.vector('comfortWalk')
    if self.walkLeft > 0 then
        self.walkLeft = self.walkLeft - dt
        x, y = 0, -1
    end
    if x ~= 0 or y ~= 0 then
        self:readPerson()
        local from = self.feet
        rig:move(session, m.vec2(x, -y), dt)
        self:readPerson()
        local stop = self.walkable:moveAlongSurface(from, self.feet)
        if stop then
            rig.position = rig.position + m.vec3(stop.position.x - self.feet.x, 0, stop.position.z - self.feet.z)
        end
    end
    rig:update(dt)
    self:readPerson()
end

-- The ray that throws the arc: the aim of the right controller in a headset, and otherwise a throw from the hand of the person that comes down where the handle stands.
function Comfort:aimRay()
    if self.session == self.immersive then
        for _, source in ipairs(self.session.inputSources) do
            if source.handedness == 'right' and source.aim.tracked then
                local aim = self.carrier:toWorld(source.aim)
                return m.ray3d(aim.position, aim.orientation:rotate(m.forward()))
            end
        end
        return nil
    end
    local hand = self.head.position + self.head.orientation:rotate(Comfort.hand)
    return m.ray3d(hand, Comfort.throwAt(hand, self.goal, self.arc.speed, self.arc.gravity))
end

-- The direction of the flat throw of the speed that comes down on the point, or the throw that carries farthest when the point lies out of its reach.
function Comfort.throwAt(from, to, speed, gravity)
    local flat = m.vec3(to.x - from.x, 0, to.z - from.z)
    local distance = flat:length()
    if distance < 0.01 then
        return m.vec3(0, -1, 0)
    end
    local square = speed * speed
    local left = square * square - gravity * (gravity * distance * distance + 2 * (to.y - from.y) * square)
    local angle = left < 0 and math.pi / 4 or math.atan(square - math.sqrt(left), gravity * distance)
    return flat / distance * math.cos(angle) + m.vec3(0, math.sin(angle), 0)
end

-- Throws the arc, and shows its beads and its ring in green where the person can land and in red where nobody could stand.
function Comfort:aim()
    local ray = self:aimRay()
    local lands = ray and self.arc:trace(ray, self:renderWorld(), {navMesh = self.walkable})
    self.landing = lands and m.vec3(self.arc.landing.x, Comfort.floorTop, self.arc.landing.z) or nil
    local points = ray and self.arc.points or {}
    local material = self:material(lands and 'good' or 'bad', {emissive = 1.5})
    for index, bead in ipairs(self.beads) do
        local point = points[index]
        bead.visible = point ~= nil
        if point then
            bead.transform = m.compose(point)
            bead.materials = {material}
        end
    end
    self.ring.visible = lands == true
    if lands then
        self.ring.transform = m.compose(self.landing + m.vec3(0, 0.012, 0))
    end
end

-- Aims, teleports, turns, walks and recenters by itself until the person takes over.
function Comfort:followTour(dt)
    if not self.touring then
        return
    end
    self.tourLeft = self.tourLeft - dt
    if self.tourLeft > 0 then
        return
    end
    self.tourLeft = Comfort.tourTime
    local step = Comfort.tour[self.tourStep]
    self.tourStep = self.tourStep % #Comfort.tour + 1
    if step == 'aim' then
        self.goal = Comfort.goals[self.goalIndex]
        self.goalIndex = self.goalIndex % #Comfort.goals + 1
    elseif step == 'teleport' then
        self:teleport()
    elseif step == 'left' or step == 'right' then
        self:pushTurn(step == 'left' and -1 or 1)
    elseif step == 'recenter' then
        self:recenter(Comfort.start, Comfort.startFacing)
    else
        self.walkLeft = Comfort.walkPush
    end
end

-- The rig puts the head where the comforts promise, which the test checks once as the first session starts, and then starts the visit.
function Comfort:checkRig()
    local rig, session = self.carrier, self.session
    self.checked = true
    self:recenter(Comfort.start, Comfort.startFacing)
    local eyes = self.head.position
    local centered = (eyes - Comfort.start - m.vec3(0, rig.eyeHeight, 0)):length() < 0.001 and math.abs(self.facing - Comfort.startFacing) < 0.001
    self.results:set('recenter', centered and 'pass' or 'fail', 'Recentering puts the feet on the point and the eyes at their height', string.format('The eyes are at (%.2f, %.2f, %.2f) and look along %.1f degrees.', eyes.x, eyes.y, eyes.z, math.deg(self.facing)))

    rig:turn(session, rig.snapAngle)
    self:readPerson()
    local moved = (self.head.position - eyes):length()
    local turned = math.abs(self.facing - Comfort.startFacing - rig.snapAngle) < 0.001 and moved < 0.001
    self.results:set('turn', turned and 'pass' or 'fail', 'A turn keeps the head where it is', string.format('A step turned the head by %.1f degrees and moved it by %.1f mm.', math.deg(self.facing - Comfort.startFacing), moved * 1000))

    local goal = Comfort.goals[1]
    rig:teleport(session, goal)
    self:readPerson()
    local missed = (self.feet - goal):length()
    self.results:set('teleport', missed < 0.001 and 'pass' or 'fail', 'A teleport puts the feet on the landing', string.format('The feet stand %.1f mm from the point.', missed * 1000))
    self:recenter(Comfort.start, Comfort.startFacing)
end

-- The calls of the rig with the choices of the controls.
function Comfort:source()
    local rig = self.carrier
    local lines = {
        string.format("local rig = xr.newRig({turning = '%s', eyeHeight = %.2f, vignetteStrength = %.2f})", rig.turning, rig.eyeHeight, rig.vignetteStrength),
        string.format("rig:recenter(session, start, math.rad(%.0f), '%s')", math.deg(Comfort.startFacing), self.posture),
        'if arc:trace(ray, world, {navMesh = mesh}) then rig:teleport(session, arc.landing) end',
        'rig:updateTurn(session, turnStick, dt)',
        'rig:move(session, walkStick, dt)',
        'rig:update(dt)  -- Eases "rig.vignette" toward the motion of the frame.',
        'camera.position, camera.rotation = rig.origin, rig.rotation',
        "camera.post = {effects = {'lens'}, lens = {vignette = rig.vignette, vignetteRoundness = 1, vignetteSmoothness = 0.8}}",
    }
    return table.concat(lines, '\n')
end

-- Places the person and their room where the rig carries them, and the cameras of their eyes.
function Comfort:showPerson()
    local rig, head = self.carrier, self.head
    local size = (head.position.y - Comfort.floorTop) / Comfort.puppetEyes
    self.person.position = self.feet
    self.person.rotation = m.fromAxisAngle(m.up(), self.facing + math.pi)
    self.person.scale = m.vec3(size, size, size)
    self.wedge.transform = m.compose(self.feet + m.vec3(0, 0.01, 0), self.person.rotation)
    local room = m.compose(m.vec3(rig.position.x, Comfort.floorTop + 0.008, rig.position.z), rig.rotation)
    for _, part in ipairs(self.roomParts) do
        part.instance.transform = room * part.place
    end

    self.eyes.position, self.eyes.rotation = head.position, head.orientation
    self.headset.position, self.headset.rotation = rig.origin, rig.rotation
    if rig.vignette ~= self.vignette then
        self.vignette = rig.vignette
        for _, camera in ipairs({self.eyes, self.headset}) do
            Stage3D.changePost(camera, {effects = {'lens'}, lens = {vignette = self.vignette, vignetteRoundness = 1, vignetteSmoothness = 0.8}})
        end
    end
end

-- Keeps the picture of what the person sees at its share of the play area on every screen.
function Comfort:fitPicture()
    local area = self.gui:bounds('stage')
    if not area or self.areaWidth == area.width and self.areaHeight == area.height then
        return
    end
    self.areaWidth, self.areaHeight = area.width, area.height
    local _, unit = ui.scale()
    local width = area.width * Comfort.pictureShare.x
    local height = math.min(width * Comfort.pictureSize.y / Comfort.pictureSize.x, area.height * Comfort.pictureShare.y)
    self:set('seen', {width = math.floor(width / unit), height = math.floor(height / unit)})
end

function Comfort:update(dt)
    self:fitPicture()
    Comfort.super.update(self, dt)
    local session = self:findSession()
    if not session then
        self:status(self.failure or 'The session shows its first frame soon.')
        return
    end
    if session ~= self.session then
        self.session = session
        if not self.checked then
            self:checkRig()
        else
            self:recenter(self.feet, self.facing)
        end
    end

    self:followTour(dt)
    self:steer(dt)
    self:aim()
    if input.released('comfortStep') then
        self:teleport()
        self:aim()
    end
    self:showPerson()
    self:status(string.format('The %s session looks along %.0f degrees from a height of %.2f m, lifted by %.2f m. The vignette is %.2f. %s', session.mode, math.deg(self.facing), self.head.position.y - Comfort.floorTop, self.carrier.heightOffset, self.carrier.vignette, self.landing and 'The arc lands.' or 'The arc finds no place to stand.'))
end

-- The automatic run waits for the first frame of the session, which the checks of the rig need.
function Comfort:hasPendingSteps()
    return not self.checked and not self.failure
end

function Comfort:drawViews()
    local world = self:renderWorld()
    if self.session then
        graphics.beginCapture(self.picture)
        graphics3d.render(world, self.eyes)
        graphics.endCapture()
    end
    if self.session and self.session == self.immersive and self.session.shown then
        graphics3d.renderSession(world, self.session, self.headset)
        return
    end
    self.orbit:render(self.stage)
end

-- The attachments place the limbs in the late phase, after the scenes updated, so the meshes follow them just before the frame draws.
function Comfort:render()
    self.meshes:place()
    Comfort.super.render(self)
end

return Comfort
