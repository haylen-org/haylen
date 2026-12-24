-- Light that follows the world: two rooms with a sliding door between them, one with a lamp and a red wall and one without a lamp, whose light a grid of probes captured once on the left and follows with rays on the right, where the person may also light it by a volume of voxels around the rooms instead. The door opens by itself once both grids hold the light of the closed rooms, so the second room fills with the light that comes through the door on the right alone. The person opens and closes the door, moves the lamp, switches it off, and sets how quickly the probes take new light.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local Test = require('harness.test')

local LiveLight = haylen.class('LiveLight', Stage3D)

LiveLight.panes = 2
LiveLight.yaw = math.rad(16)
LiveLight.pitch = math.rad(9)

-- The inside of the two rooms together and how thick their walls stand, in meters.
LiveLight.size = m.vec3(6, 2.6, 4)
LiveLight.wall = 0.12

-- The opening between the rooms along the depth and its height, the door that covers it with the places of its middle while it is closed and open, in meters, and the seconds that it slides.
LiveLight.opening = {back = 0.2, front = 1.6, height = 2.1}
LiveLight.door = {length = 1.5, thickness = 0.12, closed = 0.9, open = -0.62, seconds = 1.2}

-- The lamp: the radius of its bulb, its light in candela, its color and the part of the first room that it hangs in.
LiveLight.lamp = {radius = 0.11, intensity = 16, color = {r = 1, g = 0.92, b = 0.78, a = 1}, room = m.box3d({-2.6, 0.5, -1.4}, {-0.6, 2.3, 1.4})}

LiveLight.captured = {size = m.vec3(5.6, 2.2, 3.6), counts = {8, 4, 5}, position = m.vec3(0, 1.3, 0), normalBias = 0.3, probesPerFrame = 8, bounces = 4}

-- What lights the right view, and the volume of voxels, whose voxels are smaller than the walls and the door are thick, so no light leaks through them, in meters.
LiveLight.sources = {{id = 'probes', text = 'Grid of probes'}, {id = 'voxels', text = 'Voxels'}}
LiveLight.volume = {voxelSize = 0.1, distance = 12}

-- The seconds that the automatic run waits for the light at most.
LiveLight.patience = 20

LiveLight.code = [[
world:addLightProbeGrid({
    position = m.vec3(0, 1.3, 0), size = m.vec3(5.6, 2.2, 3.6), counts = {8, 4, 5},
    update = 'live', hysteresis = 0.90,
})]]

LiveLight.voxelCode = [[
local voxels = graphics3d.newVoxelGlobalIllumination({
    voxelSize = 0.1, distance = 12,
    centerDistance = 14.0,
})
graphics3d.addEffect('roomVoxels', voxels, {owner = self})
camera.effects = {'ambientOcclusion', 'roomVoxels'}]]

function LiveLight:enter()
    local half = LiveLight.size * 0.5
    self:look({bounds = m.box3d({-half.x, 0, -half.z}, {half.x, LiveLight.size.y, half.z}), yaw = LiveLight.yaw, pitch = LiveLight.pitch})
    self.lampPoint = m.vec3(-1.5, 1.7, 0.4)
    self.doorShare, self.doorGoal = 0, 0
    self.waited = 0
    local features = graphics3d.capabilities().features
    self.capturing, self.shown = false, features.lightProbeGrids.state == 'unsupported'
    self.rooms = {self:build(1), self:build(2)}
    self:title(1, 'Captured once')
    self:title(2, 'Follows the world')

    self:renderWorld(1):addLightProbeGrid(LiveLight.captured)
    local live = {update = 'live', updateInterval = 0.5}
    for key, value in pairs(LiveLight.captured) do
        live[key] = value
    end
    self.grid = self:renderWorld(2):addLightProbeGrid(live)
    self.hysteresis = 0.9
    self.source = 'probes'
    self.voxels = graphics3d.newVoxelGlobalIllumination(LiveLight.volume)
    graphics3d.addEffect('roomVoxels', self.voxels, {owner = self})
    self.reasons = {probes = features.lightProbeGridRays.reason, voxels = self.voxels:support().reason}

    self:addHandle({id = 'lamp', text = 'Lamp', pane = 2, box = LiveLight.lamp.room, color = Test.warm, size = LiveLight.lamp.radius, get = function() return self.lampPoint end, set = function(point) self:moveLamp(point) end})
    self:frame({
        hint = 'Only the room on the left of each view has a lamp. Both views captured the light while the door was closed. On the right the light goes through the open door and around its corner into the second room, and it leaves the walls when the lamp goes out, while on the left the walls keep the light of the closed rooms. The right view takes this light from its grid of probes or from the voxels around the rooms.',
        act = 'Open or close the door',
        controls = {
            ui.toggle{id = 'lampOn', text = 'Lamp on', checked = true, onChange = function(event) self:switchLamp(event.checked) end},
            ui.toggle{id = 'doorOpen', text = 'Door open', checked = false, onChange = function(event) self:slide(event.checked) end},
            ui.formField{label = 'Light of the right view', ui.stepper{id = 'source', items = LiveLight.sources, selected = 'probes', wrap = true, onChange = function(event) self:lightBy(event.value) end}},
            ui.formField{label = 'Light kept by each pass', ui.slider{id = 'hysteresis', min = 0.5, max = 0.98, step = 0.02, value = 0.9, showValue = true, decimals = 2, onChange = function(event) self:keep(event.value) end}},
        },
    })
end

-- Builds the rooms in the world of a pane, lit by the lamp alone, and returns what moves in them.
function LiveLight:build(pane)
    local rig = self:rig(pane)
    rig.sun.visible = false
    rig.sky.visible = false

    local world = self:renderWorld(pane)
    local white = graphics3d.newMaterial({baseColor = {r = 0.88, g = 0.86, b = 0.82, a = 1}, roughness = 0.9})
    local red = graphics3d.newMaterial({baseColor = {r = 0.86, g = 0.22, b = 0.17, a = 1}, roughness = 0.9})
    local size, wall, opening = LiveLight.size, LiveLight.wall, LiveLight.opening
    local half = size * 0.5
    local slab = graphics3d.newMesh(graphics3d.primitives.box({size = m.vec3(1, 1, 1)}))
    local slabs = {
        {white, {0, -wall / 2, 0}, {size.x + wall * 2, wall, size.z}},
        {white, {0, size.y + wall / 2, 0}, {size.x + wall * 2, wall, size.z}},
        {white, {0, half.y, -half.z - wall / 2}, {size.x + wall * 2, size.y + wall * 2, wall}},
        {red, {-half.x - wall / 2, half.y, 0}, {wall, size.y, size.z}},
        {white, {half.x + wall / 2, half.y, 0}, {wall, size.y, size.z}},

        -- The wall between the rooms: behind the opening, in front of it and over it.
        {white, {0, half.y, (opening.back - half.z) / 2}, {wall, size.y, opening.back + half.z}},
        {white, {0, half.y, (opening.front + half.z) / 2}, {wall, size.y, half.z - opening.front}},
        {white, {0, (opening.height + size.y) / 2, (opening.back + opening.front) / 2}, {wall, size.y - opening.height, opening.front - opening.back}},
    }
    for _, part in ipairs(slabs) do
        world:add({mesh = slab, materials = {part[1]}, transform = m.compose(part[2], nil, part[3])})
    end

    -- A crate stands in the lit room, and a ball on a stand in the other one shows from which side the light comes.
    local crate = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(0.8, 0.8, 0.8), radius = 0.04, segments = 3}))
    world:add({mesh = crate, materials = {self:material('wood')}, transform = m.compose({-2.1, 0.4, -1.1}, m.fromAxisAngle(m.up(), math.rad(20)))})
    local stand = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(0.7, 0.6, 0.7), radius = 0.03, segments = 3}))
    world:add({mesh = stand, materials = {white}, transform = m.compose({1.8, 0.3, -0.5})})
    local ball = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 0.4, widthSegments = 64, heightSegments = 32}))
    world:add({mesh = ball, materials = {white}, transform = m.compose({1.8, 1, -0.5})})

    local lamp = LiveLight.lamp
    local bulb = graphics3d.newMesh(graphics3d.primitives.sphere({radius = lamp.radius}))
    local glow = graphics3d.newMaterial({model = 'unlit', baseColor = lamp.color})
    return {
        bulb = world:add({mesh = bulb, materials = {glow}, castsShadows = false, transform = m.compose(self.lampPoint)}),
        light = world:addLight({type = 'point', color = lamp.color, intensity = lamp.intensity, range = 12, position = self.lampPoint, castsShadows = true}),
        door = world:add({mesh = slab, materials = {self:material('body')}, transform = self:placeDoor()}),
    }
end

-- The door slides along the wall between the rooms, on the side of the room without a lamp.
function LiveLight:placeDoor()
    local door, height = LiveLight.door, LiveLight.opening.height + 0.05
    local place = m.lerp(door.closed, door.open, m.smoothstep(0, 1, self.doorShare))
    return m.compose({LiveLight.wall / 2 + door.thickness / 2, height / 2, place}, nil, {door.thickness, height, door.length})
end

function LiveLight:slide(open)
    self.doorGoal = open and 1 or 0
    self.waited = 0
end

function LiveLight:moveLamp(point)
    self.lampPoint = point
    for _, room in ipairs(self.rooms) do
        room.light.position = point
        room.bulb.transform = m.compose(point)
    end
end

function LiveLight:switchLamp(on)
    for _, room in ipairs(self.rooms) do
        room.light.visible = on
        room.bulb.visible = on
    end
end

-- Sets the share of its light that a probe keeps in each pass.
function LiveLight:keep(value)
    self.hysteresis = value
    self.grid.hysteresis = value
    self:showCode()
end

-- Lights the right view by its grid of probes or by the voxels, never by both, so the person compares them.
function LiveLight:lightBy(source)
    self.source = source
    self.grid.visible = source == 'probes'
    self:eye(2).effects = source == 'voxels' and {'ambientOcclusion', 'roomVoxels'} or {'ambientOcclusion'}
    self:showCode()
end

-- The volume keeps its small voxels around the rooms while the camera orbits them and moves closer and farther.
function LiveLight:centerVoxels()
    local eye = self:eye(2)
    local distance = math.max((m.vec3(0, LiveLight.size.y / 2, 0) - eye.position):dot(eye.forward), 0)
    if math.abs(distance - self.voxels.centerDistance) > 0.1 then
        self.voxels.centerDistance = distance
        self:showCode()
    end
end

function LiveLight:showCode()
    if self.source == 'voxels' then
        self:setCode((LiveLight.voxelCode:gsub('centerDistance = [%d.]+', string.format('centerDistance = %.1f', self.voxels.centerDistance))))
    else
        self:setCode((LiveLight.code:gsub('hysteresis = [%d.]+', string.format('hysteresis = %.2f', self.hysteresis))))
    end
end

function LiveLight:act()
    local open = self.doorGoal == 0
    self:set('doorOpen', {checked = open})
    self:slide(open)
end

-- The automatic run waits until the door opened and the light rests, within a bound that a slow GPU ends.
function LiveLight:hasPendingSteps()
    return self.waited < LiveLight.patience and (not self.shown or self.doorShare ~= self.doorGoal or graphics3d.stats().lightProbeRays > 0)
end

function LiveLight:update(dt)
    LiveLight.super.update(self, dt)
    self.waited = self.waited + dt
    self:centerVoxels()
    local stats = graphics3d.stats()

    -- The grid that captures once ends with the first frame that draws no face of a capture after those that did.
    if not self.shown then
        self.shown = self.capturing and stats.lightProbeFaces == 0
        self.capturing = self.capturing or stats.lightProbeFaces > 0
        if self.shown and self.doorGoal == 0 then
            self:act()
        end
    end

    if self.doorShare ~= self.doorGoal then
        local step = dt / LiveLight.door.seconds
        self.doorShare = m.clamp(self.doorGoal, self.doorShare - step, self.doorShare + step)
        for _, room in ipairs(self.rooms) do
            room.door.transform = self:placeDoor()
        end
    end

    if self.reasons[self.source] ~= '' then
        self:status(self.reasons[self.source])
    elseif self.source == 'voxels' then
        self:status(string.format('Voxels of %.2f meters hold the light of the rooms', self.voxels.voxelSize))
    elseif stats.lightProbeRays > 0 then
        self:status(string.format('The probes send %d rays in this frame', stats.lightProbeRays))
    else
        self:status('The light rests, and the probes send no rays')
    end
end

return LiveLight
