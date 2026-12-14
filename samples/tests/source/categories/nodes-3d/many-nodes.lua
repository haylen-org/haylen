-- Many nodes: every bird is a node under one flock node, so moving or turning the one flock node carries them all, and one call writes and one call reads the transforms of thousands of them. Each bird flies its own oval around the flock node, which a float buffer writes to every bird at once, and one read of their world transforms places their meshes. The flock turns by itself and grows past the size whose update runs on the worker threads until the person drags it, turns it or sets its size, and the labels show the flock node with its children and the first bird with its local and world places.
local collections = require('haylen.collections')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local ui = require('haylen.ui')

local NodeLabels = require('categories.nodes-3d.node-labels')
local Models = require('categories.nodes-3d.models')
local Props = require('categories.nodes-3d.props')
local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local parts = require('categories.animation-3d.parts')
local shapes = require('categories.graphics-3d.shapes')

local primitives = graphics3d.primitives

local ManyNodes = haylen.class('ManyNodes3D', Stage3D)

ManyNodes.yaw = math.rad(-18)
ManyNodes.pitch = math.rad(22)

-- The most birds, how many the flock starts with, how many it grows to in the tour, and the number of changed nodes from which an update runs on the worker threads.
ManyNodes.maxCount = 6000
ManyNodes.startCount = 600
ManyNodes.tourCount = 4800
ManyNodes.parallelCount = 4096

-- The height of the flock node, how fast it turns by itself in degrees each second, and how long each size of the tour lasts.
ManyNodes.height = 1.7
ManyNodes.turnSpeed = 18
ManyNodes.tourStep = 5

-- The size of each bird of the flock and of the first bird, which its label follows, as a scale of the model.
ManyNodes.birdSize = 0.6
ManyNodes.leadSize = 1.3

-- The colors of the labels: the flock node and the first bird.
ManyNodes.flockColor = '#FF6FDCA0'
ManyNodes.birdColor = '#FFFFC93C'

function ManyNodes:enter()
    self.tree = nodes3d.newTree()
    self.results = Results(self.entry.code)
    self.speed = 1.5
    self.turn = 0
    self.time = 0
    self.turning = true
    self.touring = true
    self.tourTime = 0
    self.labelTime = 0
    self.birds = {}
    self.instances = {}
    self.locals = {}
    self.matrices = {}

    local world = self:renderWorld()
    world:add({mesh = shapes.floor(200), materials = {parts.material('grass')}})
    self:makeBirds()
    self.flock = self.tree:add({name = 'Flock', position = m.vec3(0, ManyNodes.height, 0)})
    self:makeMarker(world)

    self.labels = NodeLabels(self, self:eye())
    self:setCount(ManyNodes.startCount)
    -- The label of the flock node hangs under the foot of its pole, so the first bird never flies across it.
    self.flockLabel = self.labels:add(self.flock, {text = '', offset = m.vec3(0, -ManyNodes.height, 0.6), pivot = m.vec2(0.5, 0)})
    self.birdLabel = self.labels:add(self.birds[1], {text = '', offset = m.vec3(0, 0.25, 0), pivot = m.vec2(0, 1)})

    self:addHandle({id = 'flock', text = 'Flock', color = Test.green, box = m.box({-2.5, 0, -2.5}, {2.5, 0, 2.5}), get = function() local place = self.flock.position return m.vec3(place.x, 0, place.z) end, set = function(point) self:moveFlock(point) end})
    self.orbit:frame(m.box({-3.2, 0.4, -3.2}, {3.2, 3.4, 3.2}))

    self:frame({
        hint = 'Every bird is a node under the flock node, so moving or turning the flock node carries them all. One call writes the local places of every bird from a float buffer, and one call reads their world places back for their meshes. Drag or turn the flock, and grow it past 4096 birds to see its update run on the worker threads.',
        code = self:source(),
        overlay = {ui.panel{id = 'callsPanel', anchor = 'topLeft', anchorTo = 'parent', margin = 16, padding = {10, 14}, ui.richText{id = 'calls', text = '', font = 'monospace', wrap = false}}},
        controls = {
            ui.formField{label = 'Birds', ui.slider{id = 'count', min = 50, max = ManyNodes.maxCount, step = 50, value = ManyNodes.startCount, showValue = true, decimals = 0, onChange = function(event) self:chooseCount(event.value) end}},
            ui.formField{label = 'Speed (m/s)', ui.slider{id = 'speed', min = 0, max = 4, step = 0.25, value = self.speed, showValue = true, decimals = 2, onChange = function(event) self.speed = event.value end}},
            ui.formField{label = 'Turn of the flock (degrees)', ui.slider{id = 'turn', min = -180, max = 180, step = 1, value = 0, showValue = true, decimals = 0, onChange = function(event) self:chooseTurn(event.value) end}},
            ui.toggle{id = 'turning', text = 'The flock turns by itself', checked = true, onChange = function(event) self.turning = event.checked end},
        },
    })
end

-- The bird of `bird.glb`, which flies along negative z, in three coats for the flock and a bright one for the first bird.
function ManyNodes:makeBirds()
    local bird = Models.get('bird', 'Bird')
    local beak = parts.material('sun')
    self.birdMesh = bird.mesh
    self.birdMaterials = {
        Models.materials(bird, {body = parts.material('cream'), wing = parts.material('pond'), beak = beak}),
        Models.materials(bird, {body = parts.material('coral'), wing = parts.material('ink'), beak = beak}),
        Models.materials(bird, {body = parts.material('mint'), wing = parts.material('pond'), beak = beak}),
    }
    self.leadMaterials = Models.materials(bird, {body = parts.material('sun', {emissiveColor = parts.colors.sun, emissiveStrength = 0.6}), wing = parts.material('coral'), beak = parts.material('coral')})
end

-- The mark of the flock node, which follows its world matrix: a pole down to the ground, a ring around the node and an arrow along its forward axis, so its place and its turn show.
function ManyNodes:makeMarker(world)
    local navy = parts.material('ink', {metallic = 0.3, roughness = 0.45})
    local ring = Props.mesh('flock ring', function() return primitives.torus({radius = 0.32, tube = 0.035, radialSegments = 10, tubularSegments = 40}) end)
    local glow = parts.material('mint', {emissiveColor = parts.colors.mint, emissiveStrength = 1.2})
    self.pole = world:add({mesh = Props.cylinder(0.5, 0.5, 12), materials = {navy}})
    self.marker = {
        {instance = world:add({mesh = ring, materials = {glow}}), place = m.mat4()},
        {instance = world:add({mesh = Props.cylinder(0.5, 0.5, 10), materials = {glow}}), place = m.compose({0, 0, -0.55}, m.fromAxisAngle(m.vec3(1, 0, 0), -math.pi / 2), {0.05, 0.5, 0.05})},
        {instance = world:add({mesh = Props.cylinder(0, 0.5, 12), materials = {glow}}), place = m.compose({0, 0, -0.88}, m.fromAxisAngle(m.vec3(1, 0, 0), -math.pi / 2), {0.18, 0.2, 0.18})},
        {instance = world:add({mesh = Props.mesh('flock knob', function() return primitives.icosphere({radius = 0.5, subdivisions = 2}) end), materials = {navy}}), place = m.compose({0, 0, 0}, nil, {0.14, 0.14, 0.14})},
    }
end

function ManyNodes:placeMarker()
    local matrix = self.flock.worldMatrix
    for _, piece in ipairs(self.marker) do
        piece.instance.transform = matrix * piece.place
    end
    local center = self.flock.worldPosition
    self.pole.transform = m.compose({center.x, center.y / 2, center.z}, nil, {0.05, center.y, 0.05})
end

-- Adds or destroys birds, each a node under the flock with a mesh instance, and sizes the buffers for them. The first bird is the yellow one that its label follows.
function ManyNodes:setCount(count)
    local world = self:renderWorld()
    while #self.birds > count do
        table.remove(self.birds):destroy()
        world:remove(table.remove(self.instances))
    end
    while #self.birds < count do
        local index = #self.birds + 1
        local materials = index == 1 and self.leadMaterials or self.birdMaterials[index % 3 + 1]
        self.birds[index] = self.flock:add({name = 'Bird' .. index})
        self.instances[index] = world:add({mesh = self.birdMesh, materials = materials})
    end
    for index = count * 16 + 1, #self.matrices do
        self.matrices[index] = nil
    end
    for index = count * 7 + 1, #self.locals do
        self.locals[index] = nil
    end
    self.localBuffer = collections.newFloatBuffer(count * 7)
    self.worldBuffer = collections.newFloatBuffer(count * 7)
    self.matrixBuffer = collections.newFloatBuffer(count * 16)
    self:setCode(self:source())
end

-- The person sets the size, which ends the tour of sizes.
function ManyNodes:chooseCount(count)
    self.touring = false
    self:setCount(count)
end

-- The person turns the flock, which stops it turning by itself.
function ManyNodes:chooseTurn(degrees)
    if self.turning then
        self.turning = false
        self:set('turning', {checked = false})
    end
    self:setTurn(degrees)
end

function ManyNodes:setTurn(degrees)
    self.turn = degrees
    self.flock.rotation = m.fromAxisAngle(m.up(), math.rad(degrees))
end

function ManyNodes:moveFlock(point)
    self.turning = false
    self:set('turning', {checked = false})
    self.flock.position = m.vec3(point.x, self.flock.y, point.z)
end

-- Until the person takes a control, the flock turns by itself and its size swings past the size whose update runs on the worker threads.
function ManyNodes:tour(dt)
    if self.turning then
        self:setTurn((self.turn + ManyNodes.turnSpeed * dt + 180) % 360 - 180)
    end
    if not self.touring then
        return
    end
    self.tourTime = self.tourTime + dt
    local large = math.floor(self.tourTime / ManyNodes.tourStep) % 2 == 1
    local count = large and ManyNodes.tourCount or ManyNodes.startCount
    if count ~= #self.birds then
        self:setCount(count)
        self:set('count', {value = count})
    end
end

-- Each bird flies its own oval around the flock node, longer along x than along z so a turn of the node shows, at a height of its own that rises and falls, and faces where it flies.
function ManyNodes:fly()
    local locals = self.locals
    for index = 1, #self.birds do
        local band = (index * 0.618) % 1
        local long, short = 1.0 + band * 2.0, 0.5 + band * 1.1
        local phase = index * 2.399
        local angle = phase + self.time * self.speed / long
        local dx, dz = -long * math.sin(angle), short * math.cos(angle)
        local heading = math.atan(-dx, -dz)
        local first = (index - 1) * 7
        locals[first + 1] = long * math.cos(angle)
        locals[first + 2] = math.sin(angle * 2 + phase) * 0.25 + ((index * 0.7549) % 1) * 1.4 - 0.7
        locals[first + 3] = short * math.sin(angle)
        locals[first + 4], locals[first + 5], locals[first + 6], locals[first + 7] = 0, math.sin(heading / 2), 0, math.cos(heading / 2)
    end
    self.localBuffer:set(1, locals)
    self.tree:writeTransforms(self.birds, self.localBuffer)
end

-- Turns the world place of each bird into the matrix of its mesh, whose columns are the axes of its rotation, the first bird larger than the others.
function ManyNodes:placeMeshes()
    self.tree:update()
    self.updated = self.tree.updatedCount
    self.tree:readTransforms(self.birds, self.worldBuffer)
    local places, matrices = self.worldBuffer, self.matrices
    for index = 1, #self.birds do
        local x, y, z, qx, qy, qz, qw = places:get((index - 1) * 7 + 1, 7)
        local size = index == 1 and ManyNodes.leadSize or ManyNodes.birdSize
        local first = (index - 1) * 16
        matrices[first + 1], matrices[first + 2], matrices[first + 3], matrices[first + 4] = (1 - 2 * (qy * qy + qz * qz)) * size, 2 * (qx * qy + qz * qw) * size, 2 * (qx * qz - qy * qw) * size, 0
        matrices[first + 5], matrices[first + 6], matrices[first + 7], matrices[first + 8] = 2 * (qx * qy - qz * qw) * size, (1 - 2 * (qx * qx + qz * qz)) * size, 2 * (qy * qz + qx * qw) * size, 0
        matrices[first + 9], matrices[first + 10], matrices[first + 11], matrices[first + 12] = 2 * (qx * qz + qy * qw) * size, 2 * (qy * qz - qx * qw) * size, (1 - 2 * (qx * qx + qy * qy)) * size, 0
        matrices[first + 13], matrices[first + 14], matrices[first + 15], matrices[first + 16] = x, y, z, 1
    end
    self.matrixBuffer:set(1, matrices)
    self:renderWorld():setTransforms(self.instances, self.matrixBuffer)
end

-- The first bird reads back where its local place and the flock node put it in the world.
function ManyNodes:checkWorld()
    if self.checked then
        return
    end
    self.checked = true
    local expected = self.flock:toWorld(m.vec3(self.locals[1], self.locals[2], self.locals[3]))
    local x, y, z = self.worldBuffer:get(1, 3)
    local gap = (m.vec3(x, y, z) - expected):length()
    self.results:set('world', gap < 1.0e-4 and 'pass' or 'fail', 'A read of many nodes gives their world places', string.format('The first of %d birds stands %.5f m from where the flock node puts its local place.', #self.birds, gap))
end

-- The three calls of each frame with the nodes they touch, and where the update ran.
function ManyNodes:callsText()
    local parallel = self.updated >= ManyNodes.parallelCount
    local where = parallel and '[color=#FFFFC93C][b]worker threads[/b][/color]' or 'this thread'
    return table.concat({
        string.format('tree:writeTransforms(birds)  %5d', #self.birds),
        string.format('tree:update()                %5d  on %s', self.updated, where),
        string.format('tree:readTransforms(birds)   %5d', #self.birds),
    }, '\n')
end

function ManyNodes:writeLabels()
    local center = self.flock.worldPosition
    NodeLabels.write(self.flockLabel, string.format('[color=%s][b]Flock[/b][/color]  %d children\nTurned %d°, at (%.1f, %.1f)', ManyNodes.flockColor, self.flock.childCount, math.floor(self.turn + 0.5), center.x, center.z))
    local x, y, z = self.worldBuffer:get(1, 3)
    NodeLabels.write(self.birdLabel, string.format('[color=%s][b]Bird1[/b][/color]\nLocal (%.1f, %.1f, %.1f)\nWorld (%.1f, %.1f, %.1f)', ManyNodes.birdColor, self.locals[1], self.locals[2], self.locals[3], x, y, z))
    self:set('calls', {text = self:callsText()})
    if self.turning then
        self:set('turn', {value = math.floor(self.turn + 0.5)})
    end
end

-- The calls that move the flock.
function ManyNodes:source()
    local lines = {
        string.format("local birds = {}  -- %d nodes made by flock:add({name = 'Bird' .. index}).", #self.birds),
        'locals:set(1, places)  -- Seven floats for each bird: x, y, z and its rotation.',
        'tree:writeTransforms(birds, locals)',
        'flock.rotation = m.fromAxisAngle(m.up(), math.rad(turn))',
        'tree:update()',
        'tree:readTransforms(birds, worlds)',
    }
    return table.concat(lines, '\n')
end

function ManyNodes:update(dt)
    ManyNodes.super.update(self, dt)
    self.time = self.time + dt
    self:tour(dt)
    self:fly()
    self:placeMeshes()
    self:placeMarker()
    self:checkWorld()

    self.labelTime = self.labelTime - dt
    if self.labelTime <= 0 and self.gui then
        self.labelTime = 0.1
        self:writeLabels()
    end
    self:status(string.format('Birds %d, nodes %d. The last update computed %d nodes, and an update of %d nodes or more runs on the worker threads.', #self.birds, self.tree.size, self.updated, ManyNodes.parallelCount))
end

return ManyNodes
