-- Reflection probes: two rooms side by side with their fronts open, a red one with a warm lamp and a blue one with a cool lamp, each with a mirror ball on a pedestal and a probe that captures it, and a third ball that the person drags from one room into the other through the door between them. Without the probes every ball mirrors the sky. With them each ball mirrors its room, with the walls where they stand or far away, and the ball in the door passes from one room to the other over the distance that the person sets. The lamps go off while a probe that captures once keeps the light it holds until the person captures again.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')

local ReflectionProbes = haylen.class('ReflectionProbes', Stage3D)

ReflectionProbes.yaw = math.rad(-9)
ReflectionProbes.pitch = math.rad(20)
ReflectionProbes.bounds = m.box3d({-2.6, 0, -1.3}, {2.6, 1.7, 1.2})

-- The inside of a room in meters, the thickness of its walls and the door between the rooms, by its width and height.
ReflectionProbes.room = m.vec3(2.5, 1.7, 2.4)
ReflectionProbes.wall = 0.1
ReflectionProbes.door = m.vec2(1, 1.35)

-- The rooms by the side of the door they stand on, with the color of their walls, of the stripes on them and of their lamp.
ReflectionProbes.rooms = {
    {id = 'red', side = -1, text = 'Red room', wall = '#FFC9402F', stripe = '#FFFFD166', lamp = {r = 1, g = 0.8, b = 0.55, a = 1}},
    {id = 'blue', side = 1, text = 'Blue room', wall = '#FF2F66C9', stripe = '#FFE8F1FF', lamp = {r = 0.75, g = 0.88, b = 1, a = 1}},
}
ReflectionProbes.lampIntensity = 9
ReflectionProbes.lampHeight = 1.5
ReflectionProbes.glowStrength = 12

-- The mirror balls on their pedestals, and the ball that the person drags, whose marker floats this far over its middle, with the way that the marker takes.
ReflectionProbes.ballRadius = 0.34
ReflectionProbes.pedestal = 0.3
ReflectionProbes.guestRadius = 0.24
ReflectionProbes.markerHeight = 0.36
ReflectionProbes.guestBox = m.box3d({-2.1, 0.75, -0.15}, {2.1, 0.75, 0.25})

-- The mirror balls lie in the second layer, which the captures leave out, so no probe captures a ball.
ReflectionProbes.mirrorLayers = 2
ReflectionProbes.captureLayers = 0xFFFFFFFD

ReflectionProbes.updates = {{id = 'once', text = 'Once'}, {id = 'interval', text = 'All the time'}}

ReflectionProbes.code = [[
local room = world:addReflectionProbe({
    position = m.vec3(-1.25, 0.85, 0), size = m.vec3(2.5, 1.7, 2.4),
    resolution = 256, blendDistance = 0.4, boxProjection = true})
room:refresh()]]

function ReflectionProbes:enter()
    self.blend = 0.4
    self.projects = true
    self.mode = 'once'
    self.faces = 0
    self.guest = m.vec3(0.2, 0.75, 0.1)
    self:look({bounds = ReflectionProbes.bounds, yaw = ReflectionProbes.yaw, pitch = ReflectionProbes.pitch})
    self:ground({size = m.vec2(6.2, 3.6)})
    self:light()
    self.lamps = {}
    self.probes = {}
    for _, room in ipairs(ReflectionProbes.rooms) do
        self:buildRoom(room)
    end
    self:buildDoor()
    self:buildGuest()
    self:placeProbes()
    self:frame({
        hint = 'Turn the probes off and every ball mirrors the sky, also inside a room. With them each ball mirrors its room. Turn the view while the reflections meet the walls, and the stripes stay where the walls stand. Drag the small ball through the door to blend one room into the other. A lamp that goes off leaves the reflections of a probe that captures once as they are until you capture again.',
        controls = {
            ui.toggle{id = 'probes', text = 'Reflection probes', checked = true, onChange = function(event) self:showProbes(event.checked) end},
            ui.toggle{id = 'projection', text = 'Meet the walls', checked = true, onChange = function(event)
                self.projects = event.checked
                self:placeProbes()
            end},
            ui.formField{label = 'Blend past the door in meters', ui.slider{id = 'blend', min = 0, max = 1, step = 0.05, value = self.blend, showValue = true, decimals = 2, onChange = function(event)
                self.blend = event.value
                self:placeProbes()
            end}},
            ui.formField{label = 'Captures', ui.stepper{id = 'update', items = ReflectionProbes.updates, selected = self.mode, loop = true, onChange = function(event)
                self.mode = event.selected
                self:placeProbes()
            end}},
            ui.toggle{id = 'red', text = 'Lamp of the red room', checked = true, onChange = function(event) self:switchLamp('red', event.checked) end},
            ui.toggle{id = 'blue', text = 'Lamp of the blue room', checked = true, onChange = function(event) self:switchLamp('blue', event.checked) end},
            ui.button{id = 'capture', text = 'Capture again', variant = 'primary', onClick = function() self:capture() end},
        },
    })
end

-- A bright sky that the balls mirror without a probe, whose ambient light stays low, so the lamps light the rooms.
function ReflectionProbes:light()
    local rig = self:rig()
    rig.sky.visible = false
    rig.sun.intensity = rig.sun.intensity * 0.35
    self:renderWorld().environment = lighting3d.newEnvironment({sky = 'gradient', intensity = 1.6, ambientIntensity = 0.5})
end

-- Adds a block with rounded edges to the world.
function ReflectionProbes:addBlock(size, at, material)
    local mesh = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = size, radius = 0.015, segments = 2}))
    return self:renderWorld():add({mesh = mesh, materials = {material}, transform = m.compose(at)})
end

-- Builds the outer wall, the back wall with its stripes, the pedestal with its mirror ball, the lamp and the probe of a room.
function ReflectionProbes:buildRoom(room)
    local world = self:renderWorld()
    local size, thickness = ReflectionProbes.room, ReflectionProbes.wall
    local middle = room.side * size.x / 2
    local wall = graphics3d.newMaterial({baseColor = room.wall, roughness = 0.8})
    local stripe = graphics3d.newMaterial({baseColor = room.stripe, roughness = 0.7})
    self:addBlock(m.vec3(size.x + thickness, size.y, thickness), m.vec3(middle + room.side * thickness / 2, size.y / 2, -(size.z + thickness) / 2), wall)
    self:addBlock(m.vec3(thickness, size.y, size.z), m.vec3(room.side * (size.x + thickness / 2), size.y / 2, 0), wall)
    for index = -1, 1 do
        self:addBlock(m.vec3(0.22, size.y * 0.8, 0.03), m.vec3(middle + index * 0.7, size.y / 2, -size.z / 2 + 0.01), stripe)
        self:addBlock(m.vec3(0.03, size.y * 0.8, 0.22), m.vec3(room.side * (size.x - 0.01), size.y / 2, index * 0.7), stripe)
    end

    local at = m.vec3(room.side * 1.45, ReflectionProbes.pedestal + ReflectionProbes.ballRadius, -0.35)
    local radius = 0.26
    world:add({mesh = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = radius, bottomRadius = radius, height = ReflectionProbes.pedestal, radialSegments = 48})), materials = {self:material('stone')}, transform = m.compose({at.x, ReflectionProbes.pedestal / 2, at.z})})
    world:add({mesh = self:ballMesh(ReflectionProbes.ballRadius), materials = {self:mirror()}, transform = m.compose(at), layers = ReflectionProbes.mirrorLayers})

    local lampAt = m.vec3(middle, ReflectionProbes.lampHeight, 0.3)
    local glow = graphics3d.newMaterial({baseColor = '#FF202020', emissiveColor = room.lamp, emissiveStrength = ReflectionProbes.glowStrength})
    world:add({mesh = self:ballMesh(0.07), materials = {glow}, transform = m.compose(lampAt), castsShadows = false})
    self.lamps[room.id] = {light = world:addLight({type = 'point', color = room.lamp, intensity = ReflectionProbes.lampIntensity, range = 5, position = lampAt, castsShadows = true}), glow = glow}
    self.probes[room.id] = world:addReflectionProbe({resolution = 256, facesPerFrame = 2, farPlane = 30, captureLayers = ReflectionProbes.captureLayers})
    self:label({text = room.text, at = m.vec3(middle, size.y, -size.z / 2), side = 'above'})
end

-- The wall between the rooms, with the door that leads from one into the other.
function ReflectionProbes:buildDoor()
    local size, door = ReflectionProbes.room, ReflectionProbes.door
    local side = (size.z - door.x) / 2
    local material = self:material('stone')
    for _, way in ipairs({-1, 1}) do
        self:addBlock(m.vec3(ReflectionProbes.wall, size.y, side), m.vec3(0, size.y / 2, way * (door.x + side) / 2), material)
    end
    self:addBlock(m.vec3(ReflectionProbes.wall, size.y - door.y, door.x), m.vec3(0, (size.y + door.y) / 2, 0), material)
end

-- The ball that the person drags from one room into the other by the marker over it.
function ReflectionProbes:buildGuest()
    self.guestBall = self:renderWorld():add({mesh = self:ballMesh(ReflectionProbes.guestRadius), materials = {self:mirror()}, layers = ReflectionProbes.mirrorLayers})
    self:moveGuest(self.guest)
    self:addHandle({id = 'guest', text = 'Ball', box = ReflectionProbes.guestBox, get = function() return self.guest end, set = function(point) self:moveGuest(point) end})
end

function ReflectionProbes:moveGuest(point)
    self.guest = point
    self.guestBall.transform = m.compose(point - m.vec3(0, ReflectionProbes.markerHeight, 0))
end

-- The mesh of a ball of a radius in meters.
function ReflectionProbes:ballMesh(radius)
    return graphics3d.newMesh(graphics3d.primitives.sphere({radius = radius, widthSegments = 96, heightSegments = 48}))
end

-- The material of the balls, a mirror of polished metal, which they share.
function ReflectionProbes:mirror()
    self.mirrorMaterial = self.mirrorMaterial or graphics3d.newMaterial({baseColor = '#FFF4F4F4', metallic = 1, roughness = 0.03})
    return self.mirrorMaterial
end

-- Fits the box of each probe to its room with the settings on screen, so the light of a room fades into the other one past the door.
function ReflectionProbes:placeProbes()
    local size = ReflectionProbes.room
    for _, room in ipairs(ReflectionProbes.rooms) do
        local probe = self.probes[room.id]
        probe.size = size
        probe.position = m.vec3(room.side * size.x / 2, size.y / 2, 0)
        probe.blendDistance = self.blend
        probe.boxProjection = self.projects
        probe.update = self.mode
    end
    self:showCode()
end

function ReflectionProbes:showProbes(visible)
    for _, probe in pairs(self.probes) do
        probe.visible = visible
    end
end

function ReflectionProbes:switchLamp(id, on)
    local lamp = self.lamps[id]
    lamp.light.visible = on
    lamp.glow.emissiveStrength = on and ReflectionProbes.glowStrength or 0
end

function ReflectionProbes:capture()
    for _, probe in pairs(self.probes) do
        probe:refresh()
    end
end

-- The card shows the probe of the red room.
function ReflectionProbes:showCode()
    local probe = self.probes.red
    self:setCode(string.format([[
local room = world:addReflectionProbe({
    position = m.vec3(%.2f, %.2f, 0), size = m.vec3(%.2f, %.2f, %.2f),
    resolution = %d, facesPerFrame = %d, blendDistance = %.2f,
    boxProjection = %s, update = '%s'})
room:refresh()]], probe.position.x, probe.position.y, probe.size.x, probe.size.y, probe.size.z, probe.resolution, probe.facesPerFrame, probe.blendDistance, tostring(probe.boxProjection), probe.update))
end

function ReflectionProbes:update(dt)
    ReflectionProbes.super.update(self, dt)
    self.faces = self.faces + graphics3d.stats().reflectionProbeFaces
    self:status(string.format('%d faces captured, %s', self.faces, self.mode == 'once' and 'each probe keeps its light' or 'the probes take turns to capture'))
end

return ReflectionProbes
