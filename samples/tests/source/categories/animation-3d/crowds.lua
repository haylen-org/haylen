-- Crowds: a plaza of characters of one skin that a pose batch poses on the job system in one call per frame, each looping a clip at its own time and speed. The render world knows no skins, so each character draws as the rigid pieces of its mesh, every piece following its joint by the palette of the batch, which shows the matrices that a skinned draw would read. The person sets the count, the clip, how much the speeds spread, and steps the whole crowd in time or scatters it.
local animation3d = require('haylen.animation3d')
local collections = require('haylen.collections')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Buddy = require('categories.animation-3d.buddy')
local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local parts = require('categories.animation-3d.parts')

local Crowds = haylen.class('Crowds3D', Stage3D)

Crowds.yaw = math.rad(-10)
Crowds.pitch = math.rad(32)

Crowds.clipItems = {{id = 'walk', text = 'Walk'}, {id = 'idle', text = 'Idle'}, {id = 'wave', text = 'Wave'}, {id = 'mixed', text = 'Mixed'}}

-- The most characters, how many the plaza starts with, how fast a walk moves a character, and the rings they walk on: the first radius, the room between rings and the room between two characters of a ring.
Crowds.maxCount = 120
Crowds.startCount = 40
Crowds.walkSpeed = 0.8
Crowds.firstRing = 2.2
Crowds.ringGap = 1.3
Crowds.room = 1.1

-- The height of a character and the room around the outer ring that the camera and the plinth keep, in meters.
Crowds.height = 1.9
Crowds.margin = 0.7

function Crowds:enter()
    self.buddy = Buddy()
    self.results = Results(self.entry.code)
    self.clip = 'walk'
    self.spread = 0.2
    self.characters = {}
    self.matrices = {}
    self.batch = animation3d.newPoseBatch(self.buddy.skin)
    self.skin = Buddy.material()
    self:makePieces()

    local world = self:renderWorld()
    -- The plinth holds the largest crowd, so it never grows under the camera.
    local reach = Crowds.placeOf(Crowds.maxCount) + Crowds.margin * 2
    self:ground({size = m.vec2(reach * 2, reach * 2), center = m.vec2(0, 0)})
    world:add({mesh = parts.cylinder(), materials = {parts.material('stone')}, transform = m.compose({0, 0.2, 0}, nil, {2.2, 0.4, 2.2})})
    world:add({mesh = parts.cylinder(), materials = {parts.material('pond', {roughness = 0.15})}, transform = m.compose({0, 0.21, 0}, nil, {1.9, 0.4, 1.9})})
    world:add({mesh = parts.cylinder(), materials = {parts.material('stone')}, transform = m.compose({0, 0.7, 0}, nil, {0.3, 1, 0.3})})

    self:setCount(Crowds.startCount)
    self:label({text = 'Fountain', at = m.vec3(0, 1.2, 0), size = 0.4})

    self:frame({
        hint = 'One pose batch poses every character in one call and writes their palettes into one buffer. Each piece of a character follows its joint by that palette. Grow the crowd, change its clip and how much the speeds spread, and step it in time or scatter it again.',
        code = self:source(),
        controls = {
            ui.formField{label = 'Characters', ui.slider{id = 'count', min = 1, max = Crowds.maxCount, step = 1, value = Crowds.startCount, showValue = true, decimals = 0, onChange = function(event) self:setCount(event.value) end}},
            ui.formField{label = 'Clip', ui.stepper{id = 'clip', items = Crowds.clipItems, selected = self.clip, wrap = true, onChange = function(event) self:setClip(event.value) end}},
            ui.formField{label = 'Spread of the speeds', ui.slider{id = 'spread', min = 0, max = 0.5, step = 0.05, value = self.spread, showValue = true, decimals = 2, onChange = function(event) self:setSpread(event.value) end}},
            ui.button{id = 'step', text = 'Step in time', onClick = function() self:setTimes(false) end},
            ui.button{id = 'scatter', text = 'Scatter the times', onClick = function() self:setTimes(true) end},
        },
    })
end

-- Splits the mesh into one rigid piece for each joint, each triangle going to the joint that weighs the most on its corners, in the space of the bind pose, where the palette of its joint places it.
function Crowds:makePieces()
    local buddy = self.buddy
    local weights = buddy.weights
    local influences = weights.influenceCount
    local joints = collections.newFloatBuffer(weights.vertexCount * influences)
    local shares = collections.newFloatBuffer(weights.vertexCount * influences)
    weights:readJoints(joints)
    weights:readWeights(shares)

    local triangles = {}
    for corner = 1, #buddy.indices, 3 do
        local totals = {}
        local best, bestTotal = 0, -1
        for offset = 0, 2 do
            local first = (buddy.indices[corner + offset] - 1) * influences
            for influence = 1, influences do
                local joint = joints[first + influence]
                local total = (totals[joint] or 0) + shares[first + influence]
                totals[joint] = total
                if total > bestTotal then
                    best, bestTotal = joint, total
                end
            end
        end
        triangles[best] = triangles[best] or {}
        table.insert(triangles[best], corner)
    end

    self.pieces = {}
    for joint = 0, buddy.skin.jointCount - 1 do
        if triangles[joint] then
            self.pieces[#self.pieces + 1] = {joint = joint, mesh = self:pieceMesh(triangles[joint])}
        end
    end
end

-- A mesh of the triangles of one piece, with its own copies of their vertices.
function Crowds:pieceMesh(corners)
    local buddy = self.buddy
    local positions, normals, colors, indices = {}, {}, {}, {}
    local places = {}
    for _, corner in ipairs(corners) do
        for offset = 0, 2 do
            local vertex = buddy.indices[corner + offset]
            if not places[vertex] then
                local count = #positions / 3
                places[vertex] = count + 1
                for axis = 1, 3 do
                    positions[count * 3 + axis] = buddy.positions[(vertex - 1) * 3 + axis]
                    normals[count * 3 + axis] = buddy.normals[(vertex - 1) * 3 + axis]
                end
                for channel = 1, 4 do
                    colors[count * 4 + channel] = buddy.colors[(vertex - 1) * 4 + channel]
                end
            end
            indices[#indices + 1] = places[vertex]
        end
    end
    local positionBuffer, normalBuffer, colorBuffer = collections.newFloatBuffer(#positions), collections.newFloatBuffer(#normals), collections.newFloatBuffer(#colors)
    positionBuffer:set(1, positions)
    normalBuffer:set(1, normals)
    colorBuffer:set(1, colors)
    return graphics3d.newMesh({positions = positionBuffer, normals = normalBuffer, colors = colorBuffer, indices = indices, label = 'buddy-piece'})
end

-- The clip of a character: the clip of the stepper, or one of the three in turn for a mixed crowd.
function Crowds:clipOf(index)
    if self.clip ~= 'mixed' then
        return self.buddy.clips[self.clip]
    end
    return self.buddy.clips[self.buddy.clipNames[(index - 1) % #self.buddy.clipNames + 1]]
end

-- A speed of each character that stays the same while the spread stays, from a fixed pattern so every run looks alike.
function Crowds:speedOf(index)
    local pattern = math.sin(index * 12.9898) * 43758.5453
    local share = (pattern - math.floor(pattern)) * 2 - 1
    return 1 + share * self.spread
end

-- The place of a character on the rings around the fountain.
function Crowds.placeOf(index)
    local radius, first = Crowds.firstRing, 1
    local seats = math.floor(2 * math.pi * radius / Crowds.room)
    while index >= first + seats do
        first = first + seats
        radius = radius + Crowds.ringGap
        seats = math.floor(2 * math.pi * radius / Crowds.room)
    end
    return radius, (index - first) / seats * 2 * math.pi
end

-- The box of the plaza out to the ring of the last of `count` characters, which the camera frames.
function Crowds.plazaBounds(count)
    local reach = Crowds.placeOf(count) + Crowds.margin
    return m.box3d({-reach, 0, -reach}, {reach, Crowds.height, reach})
end

function Crowds:setCount(count)
    local world = self:renderWorld()
    while #self.characters > count do
        local character = table.remove(self.characters)
        self.batch:remove(#self.characters + 1)
        for _, instance in ipairs(character.instances) do
            world:remove(instance)
        end
    end
    while #self.characters < count do
        local index = #self.characters + 1
        local clip = self:clipOf(index)
        self.batch:add(clip, {time = (index * 0.37) % clip.duration, speed = self:speedOf(index)})
        local radius, angle = Crowds.placeOf(index)
        local character = {radius = radius, angle = angle, instances = {}}
        for _, piece in ipairs(self.pieces) do
            character.instances[#character.instances + 1] = world:add({mesh = piece.mesh, materials = {self.skin}})
        end
        self.characters[index] = character
    end
    self.instances = world:newInstanceList()
    for _, character in ipairs(self.characters) do
        for _, instance in ipairs(character.instances) do
            self.instances:add(instance)
        end
    end
    self.transforms = collections.newFloatBuffer(#self.instances * 16)
    self.palettes = collections.newFloatBuffer(count * self.batch.paletteSize)
    self:look({bounds = Crowds.plazaBounds(count)})
    self:setCode(self:source())
end

function Crowds:setClip(name)
    self.clip = name
    for index = 1, #self.characters do
        self.batch:setClip(index, self:clipOf(index))
    end
    self:setCode(self:source())
end

function Crowds:setSpread(spread)
    self.spread = spread
    for index = 1, #self.characters do
        self.batch:setSpeed(index, self:speedOf(index))
    end
    self:setCode(self:source())
end

-- Steps every character in time from the start of its clip, or scatters their times again, through one buffer of times.
function Crowds:setTimes(scatter)
    local times = collections.newFloatBuffer(#self.characters)
    for index = 1, #self.characters do
        times[index] = scatter and (index * 0.37) % self:clipOf(index).duration or 0
    end
    self.batch:setTimes(times)
    self.lastTimes = scatter and 'scattered' or 'in step'
    self:setCode(self:source())
end

-- The calls that set up the crowd, with the values of the controls.
function Crowds:source()
    local clip = self.clip == 'mixed' and 'clips[index % 3 + 1]' or ('clips.' .. self.clip)
    local lines = {
        'local crowd = animation3d.newPoseBatch(skin)',
        string.format('crowd:add(%s, {time = index * 0.37, speed = 1 + share * %.2f})  -- %d characters.', clip, self.spread, #self.characters),
        string.format('crowd:setTimes(times)  -- %s.', self.lastTimes == 'in step' and 'Every time 0, in step' or 'Times scattered over the clips'),
        'crowd:update(dt)',
        'crowd:readPalettes(palettes)  -- 12 floats for each joint.',
        'world:setTransforms(pieces, transforms)',
    }
    return table.concat(lines, '\n')
end

-- Writes the matrix of each piece of each character: its place on the ring, turned to walk along it, times the palette of its joint, whose three rows become the first three rows of the matrix.
function Crowds:placePieces()
    local size = self.batch.paletteSize
    local matrices = self.matrices
    local count = 0
    for index, character in ipairs(self.characters) do
        local c, s = math.cos(-character.angle), math.sin(-character.angle)
        local x, z = character.radius * math.cos(character.angle), character.radius * math.sin(character.angle)
        local first = (index - 1) * size
        for _, piece in ipairs(self.pieces) do
            local a0, a1, a2, a3, b0, b1, b2, b3, d0, d1, d2, d3 = self.palettes:get(first + piece.joint * 12 + 1, 12)
            matrices[count + 1], matrices[count + 2], matrices[count + 3], matrices[count + 4] = c * a0 + s * d0, b0, c * d0 - s * a0, 0
            matrices[count + 5], matrices[count + 6], matrices[count + 7], matrices[count + 8] = c * a1 + s * d1, b1, c * d1 - s * a1, 0
            matrices[count + 9], matrices[count + 10], matrices[count + 11], matrices[count + 12] = c * a2 + s * d2, b2, c * d2 - s * a2, 0
            matrices[count + 13], matrices[count + 14], matrices[count + 15], matrices[count + 16] = c * a3 + s * d3 + x, b3, c * d3 - s * a3 + z, 1
            count = count + 16
        end
    end
    for index = count + 1, #matrices do
        matrices[index] = nil
    end
    self.transforms:set(1, matrices)
    self:renderWorld():setTransforms(self.instances, self.transforms)
end

-- The walkers move along their rings by their speed, the others stand.
function Crowds:walk(dt)
    for index, character in ipairs(self.characters) do
        local name = self.clip == 'mixed' and self.buddy.clipNames[(index - 1) % #self.buddy.clipNames + 1] or self.clip
        if name == 'walk' then
            character.angle = character.angle + Crowds.walkSpeed * self:speedOf(index) / character.radius * dt
        end
    end
end

function Crowds:update(dt)
    Crowds.super.update(self, dt)
    self:walk(dt)
    self.batch:update(dt)
    self.batch:readPalettes(self.palettes)
    self:placePieces()
    self:checkPalette()

    self:status(string.format('Characters %d of %d joints, %d pieces. One update writes %d palette floats. The first character plays at %.2f s at a speed of %.2f.', self.batch.count, self.buddy.skin.jointCount, #self.instances, self.batch.count * self.batch.paletteSize, self.batch:time(1), self:speedOf(1)))
end

-- The palette of the first character matches the palette that a pose of the same clip at the same time gives.
function Crowds:checkPalette()
    if self.checked then
        return
    end
    self.checked = true
    local pose = animation3d.newPose(self.buddy.skeleton)
    pose:sample(self:clipOf(1), self.batch:time(1))
    pose:computeModelMatrices()
    local single = collections.newFloatBuffer(self.batch.paletteSize)
    self.buddy.skin:palette(pose, single)
    local gap = 0
    for index = 1, self.batch.paletteSize do
        gap = math.max(gap, math.abs(single[index] - self.palettes[index]))
    end
    self.results:set('palette', gap < 1.0e-4 and 'pass' or 'fail', 'A pose batch writes the palette that a pose of the same time gives', string.format('The %d floats of the first character differ by at most %.6f from the palette of a pose of the clip %s at %.2f s.', self.batch.paletteSize, gap, self:clipOf(1).name, self.batch:time(1)))
end

return Crowds
