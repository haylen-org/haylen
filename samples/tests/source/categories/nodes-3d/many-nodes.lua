-- Many nodes: a flock of birds, each a 3D node under one flock node, moved together by one write of their local transforms from a float buffer and read back by one read of their world transforms, which places their meshes. The person grows the flock past the size whose update runs on the worker threads, sets how fast it flies, and drags and turns the flock node, which carries every bird.
local collections = require('haylen.collections')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local parts = require('categories.animation-3d.parts')
local shapes = require('categories.graphics-3d.shapes')

local ManyNodes = haylen.class('ManyNodes3D', Stage3D)

ManyNodes.yaw = math.rad(-20)
ManyNodes.pitch = math.rad(26)

-- The most birds, how many the flock starts with, the size of a bird, and the number of changed nodes from which an update runs on the worker threads.
ManyNodes.maxCount = 6000
ManyNodes.startCount = 600
ManyNodes.birdSize = 0.09
ManyNodes.parallelCount = 4096

function ManyNodes:enter()
    self.tree = nodes3d.newTree()
    self.results = Results(self.entry.code)
    self.speed = 1.5
    self.turn = 0
    self.time = 0
    self.birds = {}
    self.instances = {}
    self.locals = {}
    self.matrices = {}

    local world = self:renderWorld()
    world:add({mesh = shapes.floor(20), materials = {parts.material('grass')}})
    self.birdMesh = parts.cone()
    self.birdMaterials = {parts.material('coral'), parts.material('cream'), parts.material('lilac')}
    self.flock = self.tree:add({name = 'Flock', position = m.vec3(0, 1.5, 0)})
    self.mast = world:add({mesh = parts.cylinder(), materials = {parts.material('ink')}})

    self:setCount(ManyNodes.startCount)
    self:addHandle({id = 'flock', text = 'Flock', color = Test.green, box = m.box({-3, 0, -3}, {3, 0, 3}), get = function() local place = self.flock.position return m.vec3(place.x, 0, place.z) end, set = function(point) self.flock.position = m.vec3(point.x, self.flock.y, point.z) end})
    self.orbit:frame(m.box({-5, 0, -5}, {5, 4, 5}))

    self:frame({
        hint = 'Every bird is a node under the flock node. One call writes the local places of all of them from a float buffer, and one call reads their world places back for their meshes. Grow the flock past 4096 birds and its update runs on the worker threads. Drag and turn the flock node: every bird follows it.',
        code = self:source(),
        controls = {
            ui.formField{label = 'Birds', ui.slider{id = 'count', min = 50, max = ManyNodes.maxCount, step = 50, value = ManyNodes.startCount, showValue = true, onChange = function(event) self:setCount(event.value) end}},
            ui.formField{label = 'Speed (m/s)', ui.slider{id = 'speed', min = 0, max = 4, step = 0.25, value = self.speed, showValue = true, decimals = 2, onChange = function(event) self.speed = event.value end}},
            ui.formField{label = 'Turn of the flock (degrees)', ui.slider{id = 'turn', min = -180, max = 180, step = 5, value = 0, showValue = true, onChange = function(event) self:setTurn(event.value) end}},
        },
    })
end

-- Adds or destroys birds, each a node under the flock with a mesh instance, and sizes the buffers for them.
function ManyNodes:setCount(count)
    local world = self:renderWorld()
    while #self.birds > count do
        table.remove(self.birds):destroy()
        world:remove(table.remove(self.instances))
    end
    while #self.birds < count do
        local index = #self.birds + 1
        self.birds[index] = self.flock:add({name = 'Bird' .. index})
        self.instances[index] = world:add({mesh = self.birdMesh, materials = {self.birdMaterials[index % 3 + 1]}})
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

function ManyNodes:setTurn(degrees)
    self.turn = degrees
    self.flock.rotation = m.fromAxisAngle(m.up(), math.rad(degrees))
    self:setCode(self:source())
end

-- Each bird flies its own ring around the flock node, rising and falling, and faces where it flies.
function ManyNodes:fly()
    local locals = self.locals
    for index = 1, #self.birds do
        local radius = 1.2 + (index * 0.618) % 1 * 2.4
        local phase = index * 2.399
        local angle = phase + self.time * self.speed / radius
        local turn = (math.pi - angle) / 2
        local first = (index - 1) * 7
        locals[first + 1] = radius * math.cos(angle)
        locals[first + 2] = math.sin(angle * 2 + phase) * 0.4 + (index % 7) * 0.12
        locals[first + 3] = radius * math.sin(angle)
        locals[first + 4], locals[first + 5], locals[first + 6], locals[first + 7] = 0, math.sin(turn), 0, math.cos(turn)
    end
    self.localBuffer:set(1, locals)
    self.tree:writeTransforms(self.birds, self.localBuffer)
end

-- Turns the world place of each bird into the matrix of its mesh: the cone lies along its forward axis, negative z, at the size of a bird.
function ManyNodes:placeMeshes()
    self.tree:update()
    self.updated = self.tree.updatedCount
    self.tree:readTransforms(self.birds, self.worldBuffer)
    local places, matrices = self.worldBuffer, self.matrices
    local size = ManyNodes.birdSize
    for index = 1, #self.birds do
        local x, y, z, qx, qy, qz, qw = places:get((index - 1) * 7 + 1, 7)
        local first = (index - 1) * 16
        -- The columns of the rotation, the cone turned from its up axis to the forward axis, so it points where the bird flies.
        local rx, ry, rz = 1 - 2 * (qy * qy + qz * qz), 2 * (qx * qy + qz * qw), 2 * (qx * qz - qy * qw)
        local ux, uy, uz = 2 * (qx * qy - qz * qw), 1 - 2 * (qx * qx + qz * qz), 2 * (qy * qz + qx * qw)
        local fx, fy, fz = 2 * (qx * qz + qy * qw), 2 * (qy * qz - qx * qw), 1 - 2 * (qx * qx + qy * qy)
        matrices[first + 1], matrices[first + 2], matrices[first + 3], matrices[first + 4] = rx * size, ry * size, rz * size, 0
        matrices[first + 5], matrices[first + 6], matrices[first + 7], matrices[first + 8] = -fx * size * 2.5, -fy * size * 2.5, -fz * size * 2.5, 0
        matrices[first + 9], matrices[first + 10], matrices[first + 11], matrices[first + 12] = ux * size * 0.4, uy * size * 0.4, uz * size * 0.4, 0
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

-- The calls that move the flock, with the values of the controls.
function ManyNodes:source()
    local lines = {
        string.format("local birds = {}  -- %d nodes made by flock:add({name = 'Bird' .. index}).", #self.birds),
        'locals:set(1, places)  -- Seven floats for each bird: x, y, z and its rotation.',
        'tree:writeTransforms(birds, locals)',
        string.format('flock.rotation = m.fromAxisAngle(m.up(), math.rad(%d))', self.turn),
        'tree:update()',
        'tree:readTransforms(birds, worlds)',
    }
    return table.concat(lines, '\n')
end

function ManyNodes:update(dt)
    ManyNodes.super.update(self, dt)
    self.time = self.time + dt
    self:fly()
    self:placeMeshes()
    self:checkWorld()
    local center = self.flock.worldPosition
    self.mast.transform = m.compose({center.x, center.y / 2, center.z}, nil, {0.06, center.y, 0.06})

    local threads = self.updated >= ManyNodes.parallelCount and 'on the worker threads' or 'on this thread'
    self:status(string.format('Birds %d, nodes %d. The last update computed %d nodes %s. The flock node stands at (%.2f, %.2f) turned %d degrees.', #self.birds, self.tree.size, self.updated, threads, center.x, center.z, self.turn))
end

return ManyNodes
