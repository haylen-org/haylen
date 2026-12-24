-- Morph targets: the round character of `blob.glb`, whose face moves through seven morph targets of the file named after the face expressions of face tracking: the jaw, each side of the smile, the pucker, the puffed cheeks and the blink of each eye. Every part of the character, the skin, the lips, the inside of the mouth, the tongue, the teeth, the eyes, their sparks and the feet, is a primitive of one glTF mesh with the same targets, so one list of weights moves the whole face on the GPU. The person sets the weight of each target, from below zero to past one, pokes the character so it blinks and gasps, and lets it talk through a clip that shows each target in turn.
local animation3d = require('haylen.animation3d')
local collections = require('haylen.collections')
local gltf = require('haylen.gltf')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Stage3D = require('harness.stage3d')

local MorphTargets = haylen.class('MorphTargets3D', Stage3D)

MorphTargets.yaw = math.rad(-12)
MorphTargets.pitch = math.rad(10)

-- The file of the character, which the tool `tools/animation-3d/write-blob.py` writes, and the box that holds it in every expression.
MorphTargets.file = 'animation-3d/blob.glb'
MorphTargets.bounds = m.box3d({-0.65, 0, -0.6}, {0.65, 1.12, 0.6})

-- The targets in the order of the sliders, with the label of each slider and its lowest weight: a jaw below zero would press the lips into each other, so it starts at zero.
MorphTargets.sliders = {
    {name = 'jawOpen', text = 'Jaw open', lowest = 0},
    {name = 'mouthSmileLeft', text = 'Smile, left'},
    {name = 'mouthSmileRight', text = 'Smile, right'},
    {name = 'mouthPucker', text = 'Pucker'},
    {name = 'cheekPuff', text = 'Cheeks puffed'},
    {name = 'eyeBlinkLeft', text = 'Blink, left'},
    {name = 'eyeBlinkRight', text = 'Blink, right'},
}
MorphTargets.lowest = -0.5
MorphTargets.highest = 1.5

-- The gasp of a poke is a spring on the jaw: how hard a poke kicks it, how stiff it is and how fast it fades. The blink of a poke closes both eyes for a moment, and the talk plays its frames at this rate.
MorphTargets.gaspKick = 7
MorphTargets.gaspStiffness = 90
MorphTargets.gaspDamping = 9
MorphTargets.blinkLength = 0.24
MorphTargets.talkRate = 5

function MorphTargets:enter()
    self.values = {jawOpen = 0.25, mouthSmileLeft = 0.5, mouthSmileRight = 0.5, mouthPucker = 0, cheekPuff = 0, eyeBlinkLeft = 0, eyeBlinkRight = 0}
    self.talking = false
    self.gasp, self.gaspSpeed = 0, 0
    self.blinkLeft = 0
    self.results = Results(self.entry.code)
    self:loadBlob()

    self.talk = animation3d.clipFromMorphSequence('Blob', self.targets.targetCount, {name = 'talk', framesPerSecond = MorphTargets.talkRate})
    self.player = animation3d.newClipPlayer(self.talk)
    self:look({bounds = MorphTargets.bounds})
    self:ground()

    local controls = {ui.toggle{id = 'talk', text = 'Talk through every target in turn', checked = false, onChange = function(event) self.talking = event.checked end}}
    for _, target in ipairs(MorphTargets.sliders) do
        controls[#controls + 1] = ui.formField{label = target.text, ui.slider{id = target.name, min = target.lowest or MorphTargets.lowest, max = MorphTargets.highest, step = 0.05, value = self.values[target.name], showValue = true, onChange = function(event) self.values[target.name] = event.value end}}
    end
    self:frame({
        hint = 'Each slider weighs one shape of the face over its rest. A weight past one goes further than the shape, and a weight below zero goes the other way, so a smile below zero frowns and a blink below zero opens the eyes wide.',
        act = 'Poke the character',
        code = self:source(),
        controls = controls,
    })
end

-- Each primitive of the mesh of the file becomes a mesh of the GPU with its own morph targets, all with the same targets in the same order, and an instance with the material of its part. The first primitive, the skin, gives the targets that the weights follow.
function MorphTargets:loadBlob()
    local document = gltf.read(MorphTargets.file)
    local source = document.meshes[1]
    local world = self:renderWorld()
    self.instances = {}
    self.vertexCount, self.memorySize = 0, 0
    for index, primitive in ipairs(source.primitives) do
        local targets = animation3d.morphTargetsFromGltf(document, source, {primitive = index})
        local attributes = primitive.attributes
        local indices = document:readUnsigned(primitive.indices)
        -- The file counts its vertices from zero and a list of the indices of a mesh counts them from one.
        for place = 1, #indices do
            indices[place] = indices[place] + 1
        end
        local mesh = graphics3d.newMesh({
            positions = document:readAccessor(attributes.POSITION),
            normals = document:readAccessor(attributes.NORMAL),
            colors = document:readAccessor(attributes.COLOR_0),
            indices = indices,
            morphTargets = targets,
            label = primitive.material.name,
        })
        self.instances[index] = world:add({mesh = mesh, materials = {MorphTargets.partMaterial(primitive.material)}})
        self.vertexCount = self.vertexCount + targets.vertexCount
        self.memorySize = self.memorySize + targets.memorySize
        if index == 1 then
            self.targets = targets
        end
    end
    self.weights = collections.newFloatBuffer(self.targets.targetCount)
end

-- The material of a part, with the base color of the file, which glTF gives in linear light and a material takes in sRGB, and its roughness. The skin is white and takes its color and its blush from the colors of its vertices.
function MorphTargets.partMaterial(source)
    local base = source.baseColorFactor or m.vec4(1, 1, 1, 1)
    return graphics3d.newMaterial({baseColor = m.fromLinear(m.color(base.x, base.y, base.z, base.w)), roughness = source.roughnessFactor or 1, metallic = source.metallicFactor or 1})
end

-- A poke on the character makes it blink and gasp.
function MorphTargets:act(ray)
    local middle = (MorphTargets.bounds.min + MorphTargets.bounds.max) * 0.5
    if ray:cast(m.sphere3d(middle, 0.7)) then
        self.gaspSpeed = self.gaspSpeed + MorphTargets.gaspKick
        self.blinkLeft = MorphTargets.blinkLength
    end
end

-- The weights of the frame: the talk clip while it plays, else the sliders, with the gasp of a poke on the jaw and its blink on both eyes.
function MorphTargets:writeWeights(dt)
    local targets = self.targets
    if self.talking then
        self.player:update(dt)
        local weights = self.player:value('Blob', 'weights')
        for index = 1, #weights do
            self.weights[index] = weights[index]
        end
    else
        for _, target in ipairs(MorphTargets.sliders) do
            self.weights[targets:find(target.name)] = self.values[target.name]
        end
    end

    self.gaspSpeed = self.gaspSpeed - (self.gasp * MorphTargets.gaspStiffness + self.gaspSpeed * MorphTargets.gaspDamping) * dt
    self.gasp = self.gasp + self.gaspSpeed * dt
    local jaw = targets:find('jawOpen')
    self.weights[jaw] = self.weights[jaw] + math.max(self.gasp, 0)

    -- The blink of a poke closes the eyes and opens them again along half a sine.
    self.blinkLeft = math.max(self.blinkLeft - dt, 0)
    local closed = math.sin(math.pi * self.blinkLeft / MorphTargets.blinkLength)
    for _, name in ipairs({'eyeBlinkLeft', 'eyeBlinkRight'}) do
        local place = targets:find(name)
        self.weights[place] = math.max(self.weights[place], closed)
    end

    for _, instance in ipairs(self.instances) do
        instance:writeMorphWeights(self.weights)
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
    local passed = expressions == #MorphTargets.sliders and #animation3d.faceExpressions == 52
    self.results:set('targets', passed and 'pass' or 'fail', 'The face expressions find the targets of the file by name', string.format('%d of the %d face expressions have a target among the %d targets of the %d parts of the mesh.', expressions, #animation3d.faceExpressions, self.targets.targetCount, #self.instances))
end

-- The calls that read the targets of the file and weigh them with the values on screen.
function MorphTargets:source()
    local lines = {
        "local document = gltf.read('animation-3d/blob.glb')",
        'local targets = animation3d.morphTargetsFromGltf(document, document.meshes[1], {primitive = part})',
        "local mesh = graphics3d.newMesh({positions = positions, normals = normals, indices = indices, morphTargets = targets})",
    }
    if self.talking then
        lines[#lines + 1] = string.format("local talk = animation3d.clipFromMorphSequence('Blob', %d, {framesPerSecond = %d})", self.targets.targetCount, MorphTargets.talkRate)
        lines[#lines + 1] = "local weights = player:value('Blob', 'weights')"
    else
        for _, target in ipairs({MorphTargets.sliders[1], MorphTargets.sliders[2], MorphTargets.sliders[6]}) do
            lines[#lines + 1] = string.format("weights[targets:find('%s')] = %.2f", target.name, self.weights[self.targets:find(target.name)])
        end
    end
    lines[#lines + 1] = 'instance:writeMorphWeights(weights)'
    return table.concat(lines, '\n')
end

function MorphTargets:update(dt)
    MorphTargets.super.update(self, dt)
    self:writeWeights(dt)
    self:checkTargets()
    self:setCode(self:source())
    local strongest, strongestName = -math.huge, ''
    for index, name in ipairs(self.targets.names) do
        if self.weights[index] > strongest then
            strongest, strongestName = self.weights[index], name
        end
    end
    self:status(string.format('Targets %d on %d parts, %.1f KB for %d vertices. Strongest %s at %.2f.', self.targets.targetCount, #self.instances, self.memorySize / 1024, self.vertexCount, strongestName, strongest))
end

return MorphTargets
