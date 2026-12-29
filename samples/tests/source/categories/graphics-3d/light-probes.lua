-- Light probes: a white room with its front open, whose left wall is red and whose right wall is green, under a lamp that lights the floor and the walls. A grid of light probes captures the room, so the walls color the white things beside them, and the ball that the person drags takes the light of each place. The small balls stand where the probes of the grid are and show the light that each one holds. The lamp moves while a grid that captures once keeps the light it holds until the person captures again.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')

local LightProbes = haylen.class('LightProbes', Stage3D)

LightProbes.yaw = 0
LightProbes.pitch = math.rad(14)
LightProbes.bounds = m.box3d({-1.7, 0, -1.4}, {1.7, 2.3, 1.3})

-- The inside of the room in meters and the thickness of its walls, of which the floor is one.
LightProbes.room = m.vec3(3.2, 2.1, 2.6)
LightProbes.wall = 0.1

-- The lamp under the ceiling, whose ball glows, with the way that its marker takes.
LightProbes.lampIntensity = 14
LightProbes.lampRadius = 0.09
LightProbes.glowStrength = 10
LightProbes.lampBox = m.box3d({-1.2, 1.9, -0.9}, {1.2, 1.9, 0.9})

-- The ball that the person drags, whose marker floats this far over its middle, with the way that the marker takes.
LightProbes.ballRadius = 0.28
LightProbes.markerHeight = 0.42
LightProbes.ballBox = m.box3d({-1.25, 0.82, 0.2}, {1.25, 1.6, 1})

-- The grid stands this far inside the walls, and the balls that show its probes are this large.
LightProbes.margin = 0.12
LightProbes.counts = m.vec3(6, 4, 5)
LightProbes.probeRadius = 0.045

-- What moves and the balls of the probes lie in layers of their own, which the captures leave out, and the lamp leaves out the balls of the probes, so they show the light of the grid alone.
LightProbes.captureLayers = 1
LightProbes.movingLayers = 2
LightProbes.probeLayers = 4
LightProbes.lampLayers = 3

-- The seconds without a new face after which a capture counts as done.
LightProbes.settleTime = 0.4

LightProbes.updates = {{id = 'once', text = 'Once'}, {id = 'interval', text = 'All the time'}}
LightProbes.bounceItems = {{id = '1', text = '1'}, {id = '2', text = '2'}, {id = '3', text = '3'}, {id = '4', text = '4'}}

LightProbes.code = [[
local grid = world:addLightProbeGrid({
    position = m.vec3(0, 1.15, 0), size = m.vec3(2.96, 1.86, 2.36),
    counts = m.vec3(6, 4, 5), bounces = 3})
grid:refresh()]]

function LightProbes:enter()
    self:startCapture()
    self.ballAt = m.vec3(-0.7, 0.82, 0.6)
    self:look({bounds = LightProbes.bounds, yaw = LightProbes.yaw, pitch = LightProbes.pitch})
    self:ground({size = m.vec2(4.6, 3.8)})
    self:light()
    self:buildRoom()
    self:buildThings()
    self:buildGrid()
    self:showCode()
    self:frame({
        hint = 'Turn the grid off and every white thing takes the same gray light from the sky. With it, the red wall colors what stands on the left and the green wall what stands on the right. Drag the ball across the room and its color follows. Show the probes to see the light that each one holds. Drag the lamp, and a grid that captures once keeps its light until you capture again.',
        controls = {
            ui.toggle{id = 'grid', text = 'Light probes', checked = true, onChange = function(event) self.grid.visible = event.checked end},
            ui.toggle{id = 'probes', text = 'Show the probes', checked = false, onChange = function(event) self:showProbes(event.checked) end},
            ui.formField{label = 'Bounces of the light', ui.stepper{id = 'bounces', items = LightProbes.bounceItems, selected = tostring(self.grid.bounces), loop = true, onChange = function(event) self:setBounces(tonumber(event.selected)) end}},
            ui.formField{label = 'Strength of the light', ui.slider{id = 'intensity', min = 0, max = 3, step = 0.1, value = self.grid.intensity, showValue = true, decimals = 1, onChange = function(event) self:setGrid('intensity', event.value) end}},
            ui.formField{label = 'Captures', ui.stepper{id = 'update', items = LightProbes.updates, selected = self.grid.update, loop = true, onChange = function(event) self:setGrid('update', event.selected) end}},
            ui.toggle{id = 'lamp', text = 'Lamp', checked = true, onChange = function(event) self:switchLamp(event.checked) end},
            ui.button{id = 'capture', text = 'Capture again', variant = 'primary', onClick = function() self:captureAgain() end},
        },
    })
end

-- A plain sky whose ambient light stays low, so the lamp lights the room.
function LightProbes:light()
    local rig = self:rig()
    rig.sky.visible = false
    rig.sun.visible = false
    self:renderWorld().environment = lighting3d.newEnvironment({color = '#FF9DB4C8', ambientIntensity = 0.35, reflectionIntensity = 0.35})
end

-- Adds a block with rounded edges to the world, turned around the vertical by an angle.
function LightProbes:addBlock(size, at, material, turn)
    local mesh = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = size, radius = 0.015, segments = 2}))
    return self:renderWorld():add({mesh = mesh, materials = {material}, transform = m.compose(at, m.fromAxisAngle(m.up(), turn or 0))})
end

-- The floor, the ceiling and the walls, and the lamp with its marker.
function LightProbes:buildRoom()
    local size, thickness = LightProbes.room, LightProbes.wall
    local plaster = graphics3d.newMaterial({baseColor = '#FFE6E2DA', roughness = 0.9})
    local red = graphics3d.newMaterial({baseColor = '#FFD2352B', roughness = 0.85})
    local green = graphics3d.newMaterial({baseColor = '#FF35A84E', roughness = 0.85})
    local across = size.x + thickness * 2
    local middle = thickness + size.y / 2
    self:addBlock(m.vec3(across, thickness, size.z), m.vec3(0, thickness / 2, 0), plaster)
    self:addBlock(m.vec3(across, thickness, size.z), m.vec3(0, thickness * 1.5 + size.y, 0), plaster)
    self:addBlock(m.vec3(across, size.y + thickness * 2, thickness), m.vec3(0, middle, -(size.z + thickness) / 2), plaster)
    self:addBlock(m.vec3(thickness, size.y, size.z), m.vec3(-(size.x + thickness) / 2, middle, 0), red)
    self:addBlock(m.vec3(thickness, size.y, size.z), m.vec3((size.x + thickness) / 2, middle, 0), green)

    local world = self:renderWorld()
    self.glow = graphics3d.newMaterial({baseColor = '#FF202020', emissiveColor = '#FFFFF1DC', emissiveStrength = LightProbes.glowStrength})
    self.bulb = world:add({mesh = self:ballMesh(LightProbes.lampRadius), materials = {self.glow}, castsShadows = false, layers = LightProbes.movingLayers})
    self.lamp = world:addLight({type = 'point', color = '#FFFFF1DC', intensity = LightProbes.lampIntensity, range = 8, sourceRadius = LightProbes.lampRadius, castsShadows = true, layers = LightProbes.lampLayers})
    self:moveLamp(m.vec3(0, 1.9, 0.1))
    self:addHandle({id = 'lamp', text = 'Lamp', box = LightProbes.lampBox, size = LightProbes.lampRadius, get = function() return self.lamp.position end, set = function(point) self:moveLamp(point) end})
end

function LightProbes:moveLamp(point)
    self.lamp.position = point
    self.bulb.transform = m.compose(point)
end

function LightProbes:switchLamp(on)
    self.lamp.visible = on
    self.glow.emissiveStrength = on and LightProbes.glowStrength or 0
end

-- The white things of the room: a tall block by the red wall, a low one by the green wall and the ball that the person drags.
function LightProbes:buildThings()
    local white = graphics3d.newMaterial({baseColor = '#FFF0EEEA', roughness = 0.9})
    local floor = LightProbes.wall
    self:addBlock(m.vec3(0.6, 1.2, 0.6), m.vec3(-0.75, floor + 0.6, -0.5), white, 0.3)
    self:addBlock(m.vec3(0.7, 0.6, 0.7), m.vec3(0.8, floor + 0.3, -0.35), white, -0.35)
    self.ball = self:renderWorld():add({mesh = self:ballMesh(LightProbes.ballRadius), materials = {white}, layers = LightProbes.movingLayers})
    self:moveBall(self.ballAt)
    self:addHandle({id = 'ball', text = 'Ball', box = LightProbes.ballBox, get = function() return self.ballAt end, set = function(point) self:moveBall(point) end})
end

function LightProbes:moveBall(point)
    self.ballAt = point
    self.ball.transform = m.compose(point - m.vec3(0, LightProbes.markerHeight, 0))
end

-- The mesh of a ball of a radius in meters.
function LightProbes:ballMesh(radius)
    return graphics3d.newMesh(graphics3d.primitives.sphere({radius = radius, widthSegments = 64, heightSegments = 32}))
end

-- The grid inside the walls, and a small ball at each of its probes, which takes the light of the grid there and none of the lamp.
function LightProbes:buildGrid()
    local world = self:renderWorld()
    local room, counts, margin = LightProbes.room, LightProbes.counts, LightProbes.margin
    local size = m.vec3(room.x - margin * 2, room.y - margin * 2, room.z - margin * 2)
    local middle = m.vec3(0, LightProbes.wall + room.y / 2, 0)
    self.grid = world:addLightProbeGrid({position = middle, size = size, counts = counts, bounces = 3, probesPerFrame = 2, normalBias = 0.05, blendDistance = 0.3, farPlane = 20, captureLayers = LightProbes.captureLayers})

    local mesh = graphics3d.newMesh(graphics3d.primitives.sphere({radius = LightProbes.probeRadius, widthSegments = 16, heightSegments = 8}))
    local material = graphics3d.newMaterial({baseColor = '#FFFFFFFF', roughness = 1, specular = 0})
    self.probes = {}
    for index = 0, counts.x * counts.y * counts.z - 1 do
        local x, y, z = index % counts.x, index // counts.x % counts.y, index // (counts.x * counts.y)
        local share = m.vec3(x / (counts.x - 1) - 0.5, y / (counts.y - 1) - 0.5, z / (counts.z - 1) - 0.5)
        local at = middle + m.vec3(share.x * size.x, share.y * size.y, share.z * size.z)
        self.probes[#self.probes + 1] = world:add({mesh = mesh, materials = {material}, transform = m.compose(at), castsShadows = false, visible = false, layers = LightProbes.probeLayers})
    end
end

function LightProbes:showProbes(visible)
    for _, probe in ipairs(self.probes) do
        probe.visible = visible
    end
end

function LightProbes:setGrid(key, value)
    self.grid[key] = value
    self:showCode()
end

-- Another count of bounces makes the grid capture from the start.
function LightProbes:setBounces(count)
    self:setGrid('bounces', count)
    self:startCapture()
end

function LightProbes:captureAgain()
    self.grid:refresh()
    self:startCapture()
end

function LightProbes:startCapture()
    self.faces, self.idle, self.settled = 0, 0, false
end

-- The card shows the grid as the controls set it.
function LightProbes:showCode()
    local grid = self.grid
    self:setCode(string.format([[
local grid = world:addLightProbeGrid({
    position = m.vec3(0, %.2f, 0), size = m.vec3(%.2f, %.2f, %.2f),
    counts = m.vec3(%d, %d, %d), bounces = %d, intensity = %.1f,
    update = '%s'})
grid:refresh()]], grid.position.y, grid.size.x, grid.size.y, grid.size.z, grid.counts.x, grid.counts.y, grid.counts.z, grid.bounces, grid.intensity, grid.update))
end

-- Follows the capture by the faces that it draws: six for each probe in each pass of its bounces. The next face after a rest starts the count of a new capture.
function LightProbes:follow(dt)
    local drawn = graphics3d.stats().lightProbeFaces
    if drawn > 0 then
        self.faces = (self.settled and 0 or self.faces) + drawn
        self.idle, self.settled = 0, false
        return
    end
    self.idle = self.idle + dt
    self.settled = self.settled or self.idle >= LightProbes.settleTime and self.faces >= self:facesOfCapture()
end

function LightProbes:facesOfCapture()
    return #self.probes * 6 * self.grid.bounces
end

-- What the grid does: it captures with the share that it has, or keeps the light that it holds.
function LightProbes:describe()
    if not self.grid.visible then
        return 'the grid is off'
    end
    if self.grid.update ~= 'once' then
        return 'the grid captures all the time'
    end
    if self.settled then
        return 'the grid keeps its light'
    end
    return string.format('the grid still captures the room, %d percent done', math.min(self.faces * 100 // self:facesOfCapture(), 99))
end

function LightProbes:update(dt)
    LightProbes.super.update(self, dt)
    self:follow(dt)
    self:status(string.format('%d probes, %s', #self.probes, self:describe()))
end

return LightProbes
