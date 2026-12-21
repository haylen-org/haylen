-- Morph targets: a round blob with a painted mouth whose shapes are morph targets made in Lua, four named after the face expressions of face tracking and a squash of its own. The person sets the weight of each target, from below zero to past one, pokes the blob so its squash wobbles, and lets it talk through a clip that shows each target in turn. The targets bend the mesh on the CPU in every frame, with its normals, and the eyes ride the surface.
local animation3d = require('haylen.animation3d')
local collections = require('haylen.collections')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local parts = require('categories.animation-3d.parts')
local shapes = require('categories.graphics-3d.shapes')

local MorphTargets = haylen.class('MorphTargets3D', Stage3D)

MorphTargets.yaw = math.rad(-10)
MorphTargets.pitch = math.rad(12)

-- The radius of the blob, the rings and segments of its sphere, the height of its middle and the colors of its skin and mouth in linear light.
MorphTargets.radius = 0.6
MorphTargets.rings = 36
MorphTargets.segments = 56
MorphTargets.skin = {0.88, 0.37, 0.39, 1}
MorphTargets.mouth = {0.03, 0.02, 0.03, 1}

-- The targets in order, with the label of each slider and the range of a weight.
MorphTargets.sliders = {
    {name = 'jawOpen', text = 'Jaw open'},
    {name = 'mouthSmileLeft', text = 'Smile, left'},
    {name = 'mouthSmileRight', text = 'Smile, right'},
    {name = 'cheekPuff', text = 'Cheeks puffed'},
    {name = 'squash', text = 'Squash'},
}
MorphTargets.lowest = -0.5
MorphTargets.highest = 1.5

-- How stiff the wobble of a poke is and how fast it fades, and the frames a second of the talk.
MorphTargets.wobbleStiffness = 160
MorphTargets.wobbleDamping = 5
MorphTargets.talkRate = 6

function MorphTargets:enter()
    self.values = {jawOpen = 0.3, mouthSmileLeft = 0.6, mouthSmileRight = 0.6, cheekPuff = 0, squash = 0}
    self.talking = false
    self.wobble, self.wobbleSpeed = 0, 0
    self.results = Results(self.entry.code)
    self:buildBlob()

    local world = self:renderWorld()
    world:add({mesh = shapes.floor(6), materials = {parts.material('grass')}})
    self.mesh = graphics3d.newMesh({positions = self.positions, normals = self.normals, colors = self.colors, indices = self.indices, dynamic = true, label = 'blob'})
    self.mesh:setBounds(m.box3d({-1.2, -0.1, -1.2}, {1.2, 2.2, 1.2}))
    world:add({mesh = self.mesh, materials = {graphics3d.newMaterial({roughness = 0.4})}})
    local eye, ink, sphere = parts.material('cream', {roughness = 0.2}), parts.material('ink', {roughness = 0.2}), shapes.sphere(1)
    self.eyes = {}
    for side = 1, 2 do
        self.eyes[side] = {white = world:add({mesh = sphere, materials = {eye}}), pupil = world:add({mesh = sphere, materials = {ink}})}
    end

    self.talk = animation3d.clipFromMorphSequence('Blob', self.targets.targetCount, {name = 'talk', framesPerSecond = MorphTargets.talkRate})
    self.player = animation3d.newClipPlayer(self.talk)
    self.orbit:frame(m.box3d({-0.9, 0, -0.7}, {0.9, 1.4, 0.7}))

    local controls = {ui.toggle{id = 'talk', text = 'Talk through every target in turn', checked = false, onChange = function(event) self.talking = event.checked end}}
    for _, target in ipairs(MorphTargets.sliders) do
        controls[#controls + 1] = ui.formField{label = target.text, ui.slider{id = target.name, min = MorphTargets.lowest, max = MorphTargets.highest, step = 0.05, value = self.values[target.name], showValue = true, onChange = function(event) self.values[target.name] = event.value end}}
    end
    self:frame({
        hint = 'Each slider weighs one shape of the mesh over its round base. A weight past one goes further than the shape, and a weight below zero goes the other way, so a negative squash stretches the blob tall.',
        act = 'Poke the blob',
        code = self:source(),
        controls = controls,
    })
end

-- The sphere of the blob resting on the floor, with its mouth painted on the front, and its targets: each moves only the vertices it needs.
function MorphTargets:buildBlob()
    local radius, rings, segments = MorphTargets.radius, MorphTargets.rings, MorphTargets.segments
    local count = (rings + 1) * (segments + 1)
    self.positions = collections.newFloatBuffer(count * 3)
    self.normals = collections.newFloatBuffer(count * 3)
    self.colors = collections.newFloatBuffer(count * 4)
    self.morphedPositions = collections.newFloatBuffer(count * 3)
    self.morphedNormals = collections.newFloatBuffer(count * 3)
    self.indices = {}
    local found = {}
    for _, target in ipairs(MorphTargets.sliders) do
        found[target.name] = {vertices = {}, positions = {}, normals = {}}
    end

    local vertex = 0
    for ring = 0, rings do
        local polar = math.pi * ring / rings
        for segment = 0, segments do
            local azimuth = math.pi * 2 * segment / segments
            local dx, dy, dz = math.sin(polar) * math.sin(azimuth), math.cos(polar), math.sin(polar) * math.cos(azimuth)
            self.positions:set(vertex * 3 + 1, dx * radius, dy * radius + radius, dz * radius)
            self.normals:set(vertex * 3 + 1, dx, dy, dz)
            self.colors:set(vertex * 4 + 1, MorphTargets.inMouth(dx, dy, dz) and MorphTargets.mouth or MorphTargets.skin)
            for name, move in pairs(MorphTargets.shapesAt(dx, dy, dz)) do
                local target = found[name]
                target.vertices[#target.vertices + 1] = vertex + 1
                for _, value in ipairs(move.position) do
                    target.positions[#target.positions + 1] = value
                end
                for _, value in ipairs(move.normal) do
                    target.normals[#target.normals + 1] = value
                end
            end
            vertex = vertex + 1
        end
    end
    for ring = 0, rings - 1 do
        for segment = 0, segments - 1 do
            local top = ring * (segments + 1) + segment + 1
            local bottom = top + segments + 1
            for _, index in ipairs({top, bottom, bottom + 1, top, bottom + 1, top + 1}) do
                self.indices[#self.indices + 1] = index
            end
        end
    end

    local list = {}
    for index, target in ipairs(MorphTargets.sliders) do
        local moves = found[target.name]
        list[index] = {name = target.name, vertices = moves.vertices, positions = moves.positions, normals = moves.normals}
    end
    self.targets = animation3d.newMorphTargets(count, list)
    self.weights = collections.newFloatBuffer(self.targets.targetCount)
    self.targetNames = self.targets.names
    self.eyeVertices = {self:nearestVertex(0.36, 0.42, 0.83), self:nearestVertex(-0.36, 0.42, 0.83)}
end

-- Whether a direction from the middle of the blob lies on its mouth, a wide band low on its front.
function MorphTargets.inMouth(dx, dy, dz)
    return dz > 0.6 and math.abs(dx) < 0.34 and dy > -0.4 and dy < -0.22 + dx * dx * 0.9
end

function MorphTargets.smooth(edge0, edge1, value)
    local t = m.clamp((value - edge0) / (edge1 - edge0), 0, 1)
    return t * t * (3 - 2 * t)
end

-- The moves of the targets at a point of the sphere, in meters, with the change of its normal, for the targets that move it.
function MorphTargets.shapesAt(dx, dy, dz)
    local radius = MorphTargets.radius
    local smooth = MorphTargets.smooth
    local moves = {}
    local front = smooth(0.2, 0.7, dz)

    -- The jaw drops the lower front and the mouth with it, more the lower it lies.
    local jaw = front * smooth(0.0, -0.45, dy)
    if jaw > 0 then
        moves.jawOpen = {position = {0, -0.22 * jaw, 0.04 * jaw}, normal = {0, 0, 0}}
    end

    -- Each corner of the mouth lifts and spreads to its side.
    for _, side in ipairs({{name = 'mouthSmileLeft', sign = 1}, {name = 'mouthSmileRight', sign = -1}}) do
        local corner = front * smooth(0.05, 0.3, dx * side.sign) * smooth(0.25, 0.05, math.abs(dy + 0.3))
        if corner > 0 then
            moves[side.name] = {position = {0.05 * corner * side.sign, 0.12 * corner, 0}, normal = {0, 0, 0}}
        end
    end

    -- The cheeks swell out along their normals on both sides below the eyes.
    local cheek = smooth(0.35, 0.7, math.abs(dx)) * smooth(0.45, 0.0, math.abs(dy + 0.12)) * smooth(-0.4, 0.1, dz)
    if cheek > 0 then
        local push = 0.16 * cheek
        moves.cheekPuff = {position = {dx * push, dy * push, dz * push}, normal = {0, 0, 0}}
    end

    -- The squash flattens the blob onto the floor and widens it, an ellipsoid whose normals change with its shape.
    local x, y, z = dx * radius, dy * radius, dz * radius
    local width, height = 1.3, 0.6
    local nx, ny, nz = dx / width, dy / height, dz / width
    local length = math.sqrt(nx * nx + ny * ny + nz * nz)
    moves.squash = {position = {x * (width - 1), (y + radius) * (height - 1), z * (width - 1)}, normal = {nx / length - dx, ny / length - dy, nz / length - dz}}
    return moves
end

-- The vertex of the blob nearest a direction from its middle.
function MorphTargets:nearestVertex(dx, dy, dz)
    local best, bestDot = 0, -math.huge
    for vertex = 0, #self.normals // 3 - 1 do
        local dot = self.normals[vertex * 3 + 1] * dx + self.normals[vertex * 3 + 2] * dy + self.normals[vertex * 3 + 3] * dz
        if dot > bestDot then
            best, bestDot = vertex, dot
        end
    end
    return best
end

-- A poke kicks the squash of the blob, a spring that wobbles below and past zero until it rests.
function MorphTargets:act(ray)
    local hit = ray:cast(m.sphere3d(m.vec3(0, MorphTargets.radius, 0), MorphTargets.radius * 1.2))
    if hit then
        self.wobbleSpeed = self.wobbleSpeed + 9
    end
end

-- The weights of the frame: the talk clip while it plays, else the sliders, with the wobble of a poke on the squash.
function MorphTargets:writeWeights(dt)
    if self.talking then
        self.player:update(dt)
        local weights = self.player:value('Blob', 'weights')
        for index = 1, #weights do
            self.weights[index] = weights[index]
        end
    else
        for index, target in ipairs(MorphTargets.sliders) do
            self.weights[index] = self.values[target.name]
        end
    end
    self.wobbleSpeed = self.wobbleSpeed - (self.wobble * MorphTargets.wobbleStiffness + self.wobbleSpeed * MorphTargets.wobbleDamping) * dt
    self.wobble = self.wobble + self.wobbleSpeed * dt
    local squash = self.targets:find('squash')
    self.weights[squash] = self.weights[squash] + self.wobble
end

-- Each eye sits on the vertex of the surface it rides, a little out along its normal.
function MorphTargets:placeEyes()
    for side, eye in ipairs(self.eyes) do
        local vertex = self.eyeVertices[side]
        local at = m.vec3(self.morphedPositions:get(vertex * 3 + 1, 3))
        local normal = m.vec3(self.morphedNormals:get(vertex * 3 + 1, 3))
        eye.white.transform = m.compose(at + normal * 0.02, nil, {0.1, 0.12, 0.08})
        eye.pupil.transform = m.compose(at + normal * 0.08, nil, {0.05, 0.065, 0.04})
    end
end

function MorphTargets:checkTargets()
    if self.checked then
        return
    end
    self.checked = true
    local expressions = 0
    for _, name in ipairs(animation3d.faceExpressions) do
        if self.targets:find(name) then
            expressions = expressions + 1
        end
    end
    self.results:set('targets', expressions == 4 and #animation3d.faceExpressions == 52 and 'pass' or 'fail', 'The face expressions find their targets by name', string.format('%d of the %d face expressions have a target among the %d targets of %d vertices.', expressions, #animation3d.faceExpressions, self.targets.targetCount, self.targets.vertexCount))
end

-- The calls that weigh the targets and bend the mesh with the values on screen.
function MorphTargets:source()
    local lines = {"local targets = animation3d.newMorphTargets(vertexCount, {{name = 'jawOpen', vertices = jaw, positions = drop}, smileLeft, smileRight, puff, squash})"}
    if self.talking then
        lines[#lines + 1] = string.format("local talk = animation3d.clipFromMorphSequence('Blob', %d, {framesPerSecond = %d})", self.targets.targetCount, MorphTargets.talkRate)
        lines[#lines + 1] = "local weights = player:value('Blob', 'weights')"
    else
        for _, target in ipairs({MorphTargets.sliders[1], MorphTargets.sliders[2], MorphTargets.sliders[5]}) do
            lines[#lines + 1] = string.format("weights[targets:find('%s')] = %.2f", target.name, self.values[target.name])
        end
    end
    lines[#lines + 1] = 'targets:apply(weights, positions, morphed, {normals = normals, morphedNormals = morphedNormals})'
    lines[#lines + 1] = 'mesh:updateVertices({positions = morphed, normals = morphedNormals, colors = colors, first = 1})'
    return table.concat(lines, '\n')
end

function MorphTargets:update(dt)
    MorphTargets.super.update(self, dt)
    self:writeWeights(dt)
    self.targets:apply(self.weights, self.positions, self.morphedPositions, {normals = self.normals, morphedNormals = self.morphedNormals})
    self.mesh:updateVertices({positions = self.morphedPositions, normals = self.morphedNormals, colors = self.colors, first = 1})
    self:placeEyes()
    self:checkTargets()
    self:setCode(self:source())
    local strongest, strongestName = -math.huge, ''
    for index, name in ipairs(self.targetNames) do
        if self.weights[index] > strongest then
            strongest, strongestName = self.weights[index], name
        end
    end
    self:status(string.format('Targets %d of %d vertices, %.1f KB. Strongest %s at %.2f, squash %.2f.', self.targets.targetCount, self.targets.vertexCount, self.targets.memorySize / 1024, strongestName, strongest, self.weights[self.targets:find('squash')]))
end

return MorphTargets
