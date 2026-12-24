-- Augmented reality: a crate and a floor lamp on the plinth, which a session of augmented reality places in a room that the runtime "nativeDemo" of the plugin "native-demo" makes up, seen through the camera of a phone that sways in the hands of the person. The image of the camera shows behind the world, the depth of the room hides the foot of the lamp behind the sideboard, the light of the room tints the crates and lights them from its window, and a ring follows the hits of a ray through the point the person aims at, where a tap or the action places a crate on an anchor.
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')
local window = require('haylen.window')
local xr = require('haylen.xr')
local demo = require('native-demo')

local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local runner = require('harness.runner')

local AugmentedReality = haylen.class('AugmentedReality', Stage3D)

AugmentedReality.bounds = m.box3d({-0.85, 0, -0.35}, {0.75, 1.75, 0.35})
AugmentedReality.yaw = math.rad(-20)
AugmentedReality.pitch = math.rad(18)

-- The features that the session asks for, each where the runtime has it.
AugmentedReality.features = {'hitTest', 'planeDetection', 'lightEstimation', 'depthSensing', 'cameraAccess'}

-- The camera of the room shows a surface white under 516 lux, so the camera of the session takes the exposure that shows such a surface white, and the ring glows white under it.
AugmentedReality.exposure = math.pi / 516
AugmentedReality.glow = 516 / math.pi

-- The crate, in meters, the most crates that stand in the room at once, the turn between two crates and the size of the contact shadow under each.
AugmentedReality.crateSize = 0.4
AugmentedReality.mostCrates = 8
AugmentedReality.crateTurn = math.rad(23)
AugmentedReality.crateShadow = 0.62

-- The floor lamp: where it stands in the space of the session, 45 centimeters behind the sideboard of the room, the parts of its mesh with their heights and the size of its contact shadow.
AugmentedReality.lampAt = m.vec3(0.2, 0, -2.85)
AugmentedReality.lampShadow = 0.5
AugmentedReality.lampParts = {
    {palette = 'rubber', height = 0.015, mesh = graphics3d.primitives.cylinder({topRadius = 0.15, bottomRadius = 0.16, height = 0.03, radialSegments = 48})},
    {palette = 'metal', height = 0.74, mesh = graphics3d.primitives.cylinder({topRadius = 0.012, bottomRadius = 0.012, height = 1.42, radialSegments = 16})},
    {palette = 'stone', height = 1.58, mesh = graphics3d.primitives.cylinder({topRadius = 0.13, bottomRadius = 0.2, height = 0.26, radialSegments = 48})},
}

-- Where the crate and the lamp stand on the plinth before the session opens.
AugmentedReality.crateOnStage = m.vec3(-0.45, 0, 0)
AugmentedReality.lampOnStage = m.vec3(0.45, 0, 0)

-- The light that the crates take where the runtime estimates none, from the front left and above, in lux.
AugmentedReality.restingSun = 300

-- The point of the view that the automatic run aims at, from 0 at its top left to 1 at its bottom right, which meets the floor in front of the sideboard.
AugmentedReality.tourAim = m.vec2(0.5, 0.85)

-- The pixels across the texture of the contact shadows.
AugmentedReality.shadowTexels = 64

-- The names of the checks that the session settles once it published what each one checks.
AugmentedReality.checkNames = {
    camera = 'The image of the camera shows behind the world',
    depth = 'The depth of the room reaches the app',
    light = 'The light of the room reaches the app',
    planes = 'The planes of the room reach the app',
    hits = 'A hit test meets a plane of the room',
    crate = 'A crate stands on its anchor',
}

AugmentedReality.crateMesh = graphics3d.primitives.roundedBox({size = m.vec3(AugmentedReality.crateSize, AugmentedReality.crateSize, AugmentedReality.crateSize), radius = 0.03})
AugmentedReality.reticleMesh = graphics3d.primitives.ring({innerRadius = 0.075, outerRadius = 0.1, thetaSegments = 64})
AugmentedReality.shadowMesh = graphics3d.primitives.plane({size = m.vec2(1, 1)})

AugmentedReality.code = [[
demo.addArRuntimeAsync():await()
local session = xr.requestSessionAsync({mode = 'immersiveAr', space = 'localFloor', optional = {'hitTest', 'planeDetection', 'lightEstimation', 'depthSensing', 'cameraAccess'}, owner = self}):await()
self.aim = session:addHitTest({direction = m.vec3(x, y, -1), owner = self})
local anchor = session:addAnchor({position = self.aim.hits[1].position, owner = self})
sun.direction, sun.intensity = session.light.mainDirection, session.light.mainIntensity
local camera = graphics3d.newCamera({exposure = math.pi / 516, post = {toneMapping = 'none'}})
graphics3d.renderSession(world, session, camera)]]

function AugmentedReality:init(entry)
    AugmentedReality.super.init(self, entry)
    self.results = Results(entry.code)
    self.crates = {}
    self.placed = 0
end

function AugmentedReality:enter()
    self:look({bounds = AugmentedReality.bounds, yaw = AugmentedReality.yaw, pitch = AugmentedReality.pitch})
    self:ground()
    local stageWorld = self:renderWorld()
    local crateMesh = graphics3d.newMesh(AugmentedReality.crateMesh)
    stageWorld:add({mesh = crateMesh, materials = {self:material('wood')}, transform = m.compose(AugmentedReality.crateOnStage + m.vec3(0, AugmentedReality.crateSize / 2, 0))})
    self:addLamp(stageWorld, AugmentedReality.lampOnStage)
    self.labels = {
        self:label({text = 'Crate, placed where you tap', at = AugmentedReality.crateOnStage + m.vec3(0, 0.45, 0), around = AugmentedReality.bounds}),
        self:label({text = 'Lamp, behind the sideboard', at = AugmentedReality.lampOnStage + m.vec3(0, 1.75, 0), around = AugmentedReality.bounds}),
    }
    self:legend({{'wood', 'Placed on an anchor'}, {'good', 'Ring on a level surface'}, {'bad', 'Ring on a wall or a side'}})

    self:buildRoom(crateMesh)
    self:frame({
        hint = 'Open the session to see a room that the plugin "native-demo" makes up, through the camera of a phone that sways in the hands. A ring follows the surface you aim at, green on the floor and the top of the sideboard. The lamp stands behind the sideboard, which hides its foot, and the crates take the light of the room from its window.',
        act = 'Place a crate on the ring',
        code = AugmentedReality.code,
        controls = {
            ui.button{id = 'open', text = 'Open the session', variant = 'primary', onClick = function() self:openRoom() end},
            ui.button{id = 'close', text = 'Close the session', onClick = function() self:closeRoom() end},
            ui.label{id = 'answer', text = 'Adding the runtime of the plugin.', color = 'textMuted', font = 'caption'},
        },
    })
    haylen.spawn(function()
        local added, _, failure = demo.addArRuntimeAsync():await()
        if failure then
            self.results:failure('runtime', 'The plugin adds its runtime of XR', failure)
            self:set('answer', {text = failure.message})
            return
        end
        self.results:set('runtime', 'pass', 'The plugin adds its runtime of XR', string.format('The runtime "%s" of %s runs before the runtimes of the platform.', added.runtime, added.language))
        self.runtimeAdded = true
        local support = xr.sessionSupportAsync('immersiveAr', {owner = self}):await()
        self:set('answer', {text = string.format('Augmented reality is "%s". %s', support.state, support.message or '')})
    end, {owner = self})
end

-- The world of the session holds the crates and the lamp in the space of the session, the ring of the aim and a sun that follows the light of the room. Its camera stands at the origin of that space.
function AugmentedReality:buildRoom(crateMesh)
    local place = nodes.newWorld({owner = self})
    local room = graphics3d.renderWorld(place)
    self.room = room
    self.crateMeshGpu = crateMesh
    self.sun = room:addLight({type = 'directional', intensity = AugmentedReality.restingSun, direction = m.vec3(0.45, -0.75, -0.35)})
    self.shadowMaterial = graphics3d.newMaterial({model = 'unlit', baseColor = m.color(0, 0, 0, 1), baseColorTexture = AugmentedReality.shadowTexture(), alphaMode = 'blend', depthWrite = 'never'})
    self.shadowMeshGpu = graphics3d.newMesh(AugmentedReality.shadowMesh)
    self.levelRing = self:material('good', {emissive = AugmentedReality.glow})
    self.steepRing = self:material('bad', {emissive = AugmentedReality.glow})
    self.reticle = room:add({mesh = graphics3d.newMesh(AugmentedReality.reticleMesh), materials = {self.levelRing}, castsShadows = false, visible = false})
    self:addLamp(room, AugmentedReality.lampAt)
    self:addShadow(AugmentedReality.lampAt, m.quat(), AugmentedReality.lampShadow)
    self.eyeOfRoom = graphics3d.newCamera({exposure = AugmentedReality.exposure, post = {toneMapping = 'none'}})
end

function AugmentedReality:addLamp(world, at)
    for _, part in ipairs(AugmentedReality.lampParts) do
        world:add({mesh = graphics3d.newMesh(part.mesh), materials = {self:material(part.palette)}, transform = m.compose(at + m.vec3(0, part.height, 0))})
    end
end

-- A contact shadow lies on the surface under what stands there, a few millimeters above it, so the depth of the room never hides it.
function AugmentedReality:addShadow(at, orientation, size)
    local lifted = at + orientation:rotate(m.vec3(0, 0.004, 0))
    return self.room:add({mesh = self.shadowMeshGpu, materials = {self.shadowMaterial}, transform = m.compose(lifted, orientation, {size, 1, size}), castsShadows = false})
end

-- The texture of the contact shadows: black whose alpha fades from the middle to nothing at the edge.
function AugmentedReality.shadowTexture()
    local size = AugmentedReality.shadowTexels
    local bytes = {}
    for y = 0, size - 1 do
        for x = 0, size - 1 do
            local u = (x + 0.5) / size * 2 - 1
            local v = (y + 0.5) / size * 2 - 1
            local fade = math.max(0, 1 - math.sqrt(u * u + v * v))
            bytes[#bytes + 1] = string.char(0, 0, 0, math.floor(fade * fade * 150 + 0.5))
        end
    end
    return graphics.newTexture(size, size, {pixels = table.concat(bytes), filter = 'linear'})
end

function AugmentedReality:openRoom()
    if not self.runtimeAdded then
        self:set('answer', {text = 'The runtime of the plugin is not added yet.'})
        return
    end
    if self.session and self.session.state ~= 'ended' then
        self:set('answer', {text = 'The session is open already.'})
        return
    end
    self.settled = {}
    for _, key in ipairs({'camera', 'depth', 'light', 'planes', 'hits', 'crate'}) do
        self.results:set(key, 'waiting', AugmentedReality.checkNames[key], 'Waiting for the session.')
    end
    haylen.spawn(function()
        local session, message, failure = xr.requestSessionAsync({mode = 'immersiveAr', space = 'localFloor', optional = AugmentedReality.features, owner = self}):await()
        if failure then
            self.results:failure('session', 'The session of augmented reality opens', failure)
            self:set('answer', {text = message})
            return
        end
        self.session = session
        self.aim, self.aimView = nil, nil
        self:clearCrates()
        self.results:set('session', 'pass', 'The session of augmented reality opens', string.format('The session runs on the runtime "%s" with %s.', session.runtime, table.concat(session.features, ', ')))
        self:set('answer', {text = 'The session runs on the runtime "' .. session.runtime .. '".'})
    end, {owner = self})
end

-- The crates of a session that ended leave with it, since their anchors left with it.
function AugmentedReality:clearCrates()
    for _, crate in ipairs(self.crates) do
        self.room:remove(crate.box)
        self.room:remove(crate.shadow)
    end
    self.crates = {}
end

function AugmentedReality:closeRoom()
    if not self.session or self.session.state == 'ended' then
        self:set('answer', {text = 'No session is open.'})
        return
    end
    self.session:close()
end

-- The point of the view under a point of the screen, from 0 at its top left to 1 at its bottom right, since the view of the session fills the window.
function AugmentedReality.toView(x, y)
    local px, py = viewport.toFramebuffer(x, y)
    local width, height = window.framebufferSize()
    return m.vec2(px / width, py / height)
end

-- Casts the ray of the aim through a point of the view, along the field of view of the view, in place of the ray before it, whose hits arrive from the next frame on.
function AugmentedReality:aimThrough(at)
    local session = self.session
    local view = session.views[1]
    if not view or (self.aimView and (self.aimView - at):length() < 0.002) then
        return
    end
    local left, right = math.tan(view.fov.left), math.tan(view.fov.right)
    local top, bottom = math.tan(view.fov.top), math.tan(view.fov.bottom)
    local direction = m.vec3(left + (right - left) * at.x, top + (bottom - top) * at.y, -1)
    if self.aim then
        self.aim:remove()
    end
    self.aim = session:addHitTest({direction = direction, owner = self})
    self.aimView = at
    self.aimFrames = 0
end

function AugmentedReality.isLevel(hit)
    return hit.orientation:rotate(m.up()).y > 0.9
end

-- A press of the mouse or a finger aims while the session shows, and places a crate where it lifts.
function AugmentedReality:press(ray, pane, phase, x, y)
    if not self:isShowingRoom() then
        return false
    end
    self:aimThrough(AugmentedReality.toView(x, y))
    if phase == 'ended' then
        self.placing = true
    end
    return true
end

function AugmentedReality:act(ray, pane)
    if not self:isShowingRoom() then
        self:set('answer', {text = 'Open the session to place crates in the room.'})
        return
    end
    self.placing = true
end

function AugmentedReality:isShowingRoom()
    return self.session ~= nil and self.session.running and self.session.shown
end

-- Places a crate on an anchor where the ring stands on a level surface, turned a little from the crate before it, and takes the oldest crate away once the room holds the most.
function AugmentedReality:placeCrate(hit)
    if not hit or not AugmentedReality.isLevel(hit) then
        self:set('answer', {text = 'The ring meets no level surface there. Aim at the floor or the top of the sideboard.'})
        return
    end
    if #self.crates == AugmentedReality.mostCrates then
        local oldest = table.remove(self.crates, 1)
        oldest.anchor:remove()
        self.room:remove(oldest.box)
        self.room:remove(oldest.shadow)
    end
    self.placed = self.placed + 1
    local facing = m.fromAxisAngle(m.up(), self.placed * AugmentedReality.crateTurn)
    local anchor = self.session:addAnchor({position = hit.position, orientation = facing, owner = self})
    local box = self.room:add({mesh = self.crateMeshGpu, materials = {self:material('wood')}})
    local shadow = self:addShadow(hit.position, facing, AugmentedReality.crateShadow)
    self.crates[#self.crates + 1] = {anchor = anchor, box = box, shadow = shadow}
end

-- The session takes the place of the stage while the person sees it, so the labels of the stage, which the camera of the stage places, hide meanwhile.
function AugmentedReality:update(dt)
    AugmentedReality.super.update(self, dt)
    local session = self.session
    local running = session ~= nil and session.running
    for _, label in ipairs(self.labels) do
        Stage3D.showLabel(label, not (running and session.shown))
    end
    if runner.current == self and self.runtimeAdded and not self.toured then
        self.toured = true
        self:openRoom()
    end
    if not running then
        self.reticle.visible = false
        self:status(session and string.format('The session is "%s".', session.state) or 'No session is open.')
        return
    end

    self:followAim()
    self:followRoom(session)
    self:checkRoom(session)
    local light = session.light
    local depth = session:depthAt(0.5, 0.5) or 0
    self:status(string.format('The room gives %.0f lux around and %.0f lux from its window, the middle of the view lies %.2f m away and %d crates stand on their anchors.', light and light.ambientIntensity or 0, light and light.mainIntensity or 0, depth, #self.crates))
end

-- The aim follows the aim cursor of the stage, which the keys, the sticks and the remote move, the presses of the mouse and the fingers, or the point of the automatic run.
function AugmentedReality:followAim()
    if runner.current == self then
        self:aimThrough(AugmentedReality.tourAim)
    else
        local cursor = self.input:aimPoint()
        if not self.aimView or not self.cursorAt or (self.cursorAt - cursor):length() > 0.5 then
            self:aimThrough(AugmentedReality.toView(cursor.x, cursor.y))
        end
        self.cursorAt = cursor
    end
    if not self.aim then
        return
    end
    self.aimFrames = self.aimFrames + 1
    local hit = self.aim.hits[1]
    if self.placing and (hit or self.aimFrames > 2) then
        self.placing = false
        self:placeCrate(hit)
    end
    if runner.current == self and hit and #self.crates == 0 and AugmentedReality.isLevel(hit) then
        self:placeCrate(hit)
    end
end

-- The ring lies on the surface that the aim meets, the crates stand on their anchors and the sun of the world shines as the strongest light of the room.
function AugmentedReality:followRoom(session)
    local hit = self.aim and self.aim.hits[1]
    self.reticle.visible = hit ~= nil
    if hit then
        self.reticle.transform = m.compose(hit.position + hit.orientation:rotate(m.vec3(0, 0.006, 0)), hit.orientation)
        self.reticle.materials = {AugmentedReality.isLevel(hit) and self.levelRing or self.steepRing}
    end
    for _, crate in ipairs(self.crates) do
        local anchor = crate.anchor
        crate.box.transform = m.compose(anchor.position + anchor.orientation:rotate(m.vec3(0, AugmentedReality.crateSize / 2, 0)), anchor.orientation)
    end
    local light = session.light
    if light and light.mainIntensity > 0 then
        self.sun.direction = light.mainDirection
        self.sun.intensity = light.mainIntensity
        self.sun.color = light.mainColor
    end
end

-- Settles each check once the session published what it checks, and only once, so a check that passed stays as it was.
function AugmentedReality:checkRoom(session)
    if #session.cameras > 0 then
        self:settle('camera', string.format('The runtime publishes the image of the camera of %d view.', #session.cameras))
    end
    local depth = session:depthAt(0.5, 0.5)
    if depth and depth > 0 then
        self:settle('depth', string.format('The middle of the view lies %.2f m away.', depth))
    end
    local light = session.light
    if light and light.ambientIntensity > 0 then
        self:settle('light', string.format('The room gives %.0f lux around, with %d harmonics.', light.ambientIntensity, light.harmonics and #light.harmonics or 0))
    end
    if #session.planes > 0 and not self.settled.planes then
        local labels = {}
        for index, plane in ipairs(session.planes) do
            labels[index] = plane.label
        end
        self:settle('planes', string.format('The runtime publishes %d planes: %s.', #session.planes, table.concat(labels, ', ')))
    end
    local hit = self.aim and self.aim.hits[1]
    if hit and hit.kind == 'plane' then
        self:settle('hits', string.format('The ray meets the plane %d at %.2f m.', hit.plane, hit.distance))
    end
    local crate = self.crates[1]
    if crate and crate.anchor.tracked then
        local at = crate.anchor.position
        self:settle('crate', string.format('The anchor holds the crate at (%.2f, %.2f, %.2f).', at.x, at.y, at.z))
    end
end

function AugmentedReality:settle(key, detail)
    if self.settled[key] then
        return
    end
    self.settled[key] = true
    self.results:set(key, 'pass', AugmentedReality.checkNames[key], detail)
end

-- The automatic run waits until the session opened and settled every check, or until the runtime or the session failed.
function AugmentedReality:hasPendingSteps()
    if runner.current ~= self then
        return false
    end
    if self.results:count('fail') > 0 or self.results:count('skip') > 0 then
        return false
    end
    return self.results:count('waiting') > 0 or not self.session
end

function AugmentedReality:drawViews()
    if self:isShowingRoom() then
        graphics3d.renderSession(self.room, self.session, self.eyeOfRoom)
        return
    end
    self.orbit:render(self.stage)
end

-- The runtime of the plugin comes before the runtimes of the platform only while the test runs, so the other tests see the runtimes of the platform. The bridge answers the calls of the plugin in order, so the removal follows an addition that is still on its way.
function AugmentedReality:exit()
    AugmentedReality.super.exit(self)
    if self.session and self.session.state ~= 'ended' then
        self.session:close()
    end
    demo.removeArRuntimeAsync()
end

return AugmentedReality
