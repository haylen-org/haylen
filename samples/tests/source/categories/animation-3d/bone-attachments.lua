-- Bone attachments: a wooden puppet whose skeleton is made in Lua and played by an animator, with every limb a rigid node that a bone attachment places at its bone, and a flag that the person moves to another bone, lifts and turns by its offset. The dots of the bones come from the model matrices of the animator, so they show where each attachment lands.
local animation3d = require('haylen.animation3d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local NodeMeshes = require('categories.animation-3d.node-meshes')
local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local parts = require('categories.animation-3d.parts')
local shapes = require('categories.graphics-3d.shapes')

local Attachments = haylen.class('BoneAttachments3D', Stage3D)

Attachments.yaw = math.rad(-24)
Attachments.pitch = math.rad(14)

Attachments.clipItems = {{id = 'march', text = 'March'}, {id = 'wave', text = 'Wave'}, {id = 'bow', text = 'Bow'}}
Attachments.boneItems = {{id = 'HandR', text = 'Right hand'}, {id = 'HandL', text = 'Left hand'}, {id = 'Head', text = 'Head'}, {id = 'Chest', text = 'Back'}, {id = 'FootL', text = 'Left foot'}}

-- The flag stands along its own axis `y` from its grip, with the cloth out along its axis `x`. The grip of each bone places it in the space of the bone: a fist holds the pole across the forearm with the cloth outward, the head carries it on top, the back carries it behind the chest and the foot plants it beside the leg.
Attachments.grips = {
    HandR = {position = m.vec3(0, -0.01, 0), rotation = m.fromAxisAngle(m.vec3(0, 0, 1), math.pi) * m.fromAxisAngle(m.vec3(1, 0, 0), math.pi / 2)},
    HandL = {position = m.vec3(0, -0.01, 0), rotation = m.fromAxisAngle(m.vec3(1, 0, 0), math.pi / 2)},
    Head = {position = m.vec3(0, 0.42, 0), rotation = m.quat()},
    Chest = {position = m.vec3(0, 0.12, -0.16), rotation = m.quat()},
    FootL = {position = m.vec3(0.12, 0.12, 0), rotation = m.quat()},
}

-- The pole and the cloth of the flag in its own space, in meters: the pole reaches a little below the grip, and the cloth hangs from its top.
Attachments.pole = m.compose({0, 0.38, 0}, nil, {0.036, 1, 0.036})
Attachments.cloth = m.compose({0.21, 0.72, 0}, nil, {0.42, 0.28, 0.012})

-- The most the pole leans from upright, in degrees, while the puppet marches with the flag in its right hand.
Attachments.mostLean = 15

-- The bones of the puppet in its rest pose, parents first, with its arms and legs hanging down.
Attachments.bones = {
    {name = 'Hips', position = {0, 0.95, 0}},
    {name = 'Spine', parent = 1, position = {0, 0.12, 0}},
    {name = 'Chest', parent = 2, position = {0, 0.22, 0}},
    {name = 'Head', parent = 3, position = {0, 0.3, 0}},
    {name = 'UpperArmL', parent = 3, position = {0.22, 0.12, 0}},
    {name = 'ForearmL', parent = 5, position = {0, -0.3, 0}},
    {name = 'HandL', parent = 6, position = {0, -0.26, 0}},
    {name = 'UpperArmR', parent = 3, position = {-0.22, 0.12, 0}},
    {name = 'ForearmR', parent = 8, position = {0, -0.3, 0}},
    {name = 'HandR', parent = 9, position = {0, -0.26, 0}},
    {name = 'ThighL', parent = 1, position = {0.11, -0.06, 0}},
    {name = 'ShinL', parent = 11, position = {0, -0.42, 0}},
    {name = 'FootL', parent = 12, position = {0, -0.4, 0}},
    {name = 'ThighR', parent = 1, position = {-0.11, -0.06, 0}},
    {name = 'ShinR', parent = 14, position = {0, -0.42, 0}},
    {name = 'FootR', parent = 15, position = {0, -0.4, 0}},
}

-- The rigid limbs, each a node that follows one bone: a rod down to the next bone, or a ball or a block of its own.
Attachments.limbs = {
    {bone = 'Hips', block = {0.34, 0.16, 0.2}, color = 'coral'},
    {bone = 'Spine', to = 'Chest', radius = 0.08, color = 'wood'},
    {bone = 'Chest', block = {0.42, 0.3, 0.22}, center = {0, 0.1, 0}, color = 'coral'},
    {bone = 'Head', ball = 0.16, center = {0, 0.14, 0}, color = 'cream'},
    {bone = 'UpperArmL', to = 'ForearmL', radius = 0.05, color = 'wood'},
    {bone = 'ForearmL', to = 'HandL', radius = 0.045, color = 'wood'},
    {bone = 'HandL', ball = 0.06, color = 'cream'},
    {bone = 'UpperArmR', to = 'ForearmR', radius = 0.05, color = 'wood'},
    {bone = 'ForearmR', to = 'HandR', radius = 0.045, color = 'wood'},
    {bone = 'HandR', ball = 0.06, color = 'cream'},
    {bone = 'ThighL', to = 'ShinL', radius = 0.06, color = 'wood'},
    {bone = 'ShinL', to = 'FootL', radius = 0.05, color = 'wood'},
    {bone = 'FootL', block = {0.12, 0.08, 0.22}, center = {0, -0.03, 0.05}, color = 'ink'},
    {bone = 'ThighR', to = 'ShinR', radius = 0.06, color = 'wood'},
    {bone = 'ShinR', to = 'FootR', radius = 0.05, color = 'wood'},
    {bone = 'FootR', block = {0.12, 0.08, 0.22}, center = {0, -0.03, 0.05}, color = 'ink'},
}

-- The turns of each clip: for each bone an axis and its angles over the clip, with the height of the hips when they bob.
Attachments.clipTurns = {
    march = {duration = 1.2, hips = {0.95, 0.92, 0.95, 0.92, 0.95}, turns = {
        {bone = 'ThighL', axis = {1, 0, 0}, angles = {0, -0.6, 0, 0.5, 0}},
        {bone = 'ShinL', axis = {1, 0, 0}, angles = {0, 0.7, 0.1, 0.1, 0}},
        {bone = 'ThighR', axis = {1, 0, 0}, angles = {0, 0.5, 0, -0.6, 0}},
        {bone = 'ShinR', axis = {1, 0, 0}, angles = {0, 0.1, 0.1, 0.7, 0}},
        {bone = 'UpperArmL', axis = {1, 0, 0}, angles = {0, 0.5, 0, -0.5, 0}},
        {bone = 'UpperArmR', axis = {1, 0, 0}, angles = {0, -0.12, 0, 0.12, 0}},
        {bone = 'ForearmR', axis = {1, 0, 0}, angles = {-1.5, -1.56, -1.5, -1.44, -1.5}},
    }},
    wave = {duration = 1.6, turns = {
        {bone = 'UpperArmR', axis = {0, 0, 1}, angles = {-0.2, -2.7, -2.5, -2.7, -2.5, -0.2}},
        {bone = 'ForearmR', axis = {0, 0, 1}, angles = {0, 0.2, -0.5, 0.2, -0.5, 0}},
        {bone = 'UpperArmL', axis = {0, 0, 1}, angles = {0.15, 0.3, 0.2, 0.3, 0.2, 0.15}},
        {bone = 'Head', axis = {0, 0, 1}, angles = {0, -0.2, -0.15, -0.2, -0.15, 0}},
        {bone = 'Spine', axis = {0, 0, 1}, angles = {0, 0.08, 0.04, 0.08, 0.04, 0}},
    }},
    bow = {duration = 2, turns = {
        {bone = 'Spine', axis = {1, 0, 0}, angles = {0, 0.5, 0.6, 0.6, 0.2, 0}},
        {bone = 'Chest', axis = {1, 0, 0}, angles = {0, 0.3, 0.4, 0.4, 0.1, 0}},
        {bone = 'Head', axis = {1, 0, 0}, angles = {0, 0.2, 0.3, 0.3, 0.1, 0}},
        {bone = 'UpperArmR', axis = {0, 0, 1}, angles = {0, -0.4, -0.5, -0.5, -0.2, 0}},
        {bone = 'UpperArmL', axis = {1, 0, 0}, angles = {0, -0.6, -0.8, -0.8, -0.3, 0}},
        {bone = 'ForearmL', axis = {0, 1, 0}, angles = {0, -1.2, -1.4, -1.4, -0.5, 0}},
    }},
}

-- The wave of the left hand that an additive layer puts over any clip: the turns of the arm from its rest, which the layer adds to the arm of the clip under it.
Attachments.hello = {duration = 1.4, turns = {
    {bone = 'UpperArmL', axis = {0, 0, 1}, angles = {0, 2.5, 2.3, 2.5, 2.3, 2.5, 0}},
    {bone = 'ForearmL', axis = {0, 0, 1}, angles = {0, 0.3, -0.4, 0.3, -0.4, 0.3, 0}},
}}

-- How long the layer of the wave takes to come in and go out, in seconds.
Attachments.helloFade = 0.4

function Attachments:enter()
    self.bone = 'HandR'
    self.lift = 0
    self.turn = 0
    self.showBones = true
    self.results = Results(self.entry.code)
    self.tree = nodes3d.tree(scene.world(self))
    self.skeleton = animation3d.newSkeleton(Attachments.skeletonBones())

    self.puppet = self.tree:add({name = 'Puppet'})
    self.animator = animation3d.animator(self.puppet:addComponent('animator3d', {clip = 'march'}))
    self.animator.skeleton = self.skeleton
    for name, turns in pairs(Attachments.clipTurns) do
        self.animator:addClip(Attachments.clipOf(name, turns))
    end
    local hello = Attachments.clipOf('hello', Attachments.hello)
    self.animator:addClip(hello:toAdditive(hello, {time = 0}))
    self.animator:addLayer('hello', {clip = 'hello', mode = 'additive', weight = 0, mask = {UpperArmL = 1, ForearmL = 1}})
    self.waving = false

    local world = self:renderWorld()
    self:ground({size = m.vec2(5.6, 5.6), center = m.vec2(0, 0)})
    self.meshes = NodeMeshes(world)
    for _, limb in ipairs(Attachments.limbs) do
        local node = self.puppet:add({name = 'Limb' .. limb.bone})
        node:addComponent('boneAttachment3d', {bone = limb.bone})
        self.meshes:add(node, self:limbMesh(limb), parts.material(limb.color), self:limbPlace(limb))
    end

    self.flag = self.puppet:add({name = 'Flag'})
    self.holder = self.flag:addComponent('boneAttachment3d', {bone = self.bone})
    self:applyOffset()
    self.meshes:add(self.flag, parts.cylinder(), parts.material('ink'), Attachments.pole)
    self.meshes:add(self.flag, shapes.box(1), parts.material('sun', {doubleSided = true}), Attachments.cloth)

    local dot = graphics3d.newMaterial({model = 'unlit', baseColor = parts.colors.lilac, overlay = true})
    self.dots = {}
    for index = 1, self.skeleton.boneCount do
        self.dots[index] = world:add({mesh = shapes.sphere(0.025), materials = {dot}, castsShadows = false})
    end

    self:addHandle({id = 'puppet', text = 'Puppet', color = Test.green, box = m.box3d({-2.5, 0, -2.5}, {2.5, 0, 2.5}), get = function() return self.puppet.position end, set = function(point) self.puppet.position = m.vec3(point.x, 0, point.z) end})
    self:look({yaw = Attachments.yaw, pitch = Attachments.pitch, bounds = m.box3d({-0.7, 0, -0.4}, {0.5, 2.1, 0.6})})
    self:label({text = 'Flag', node = self.flag, box = m.box3d({-0.1, -0.15, -0.1}, {0.5, 0.9, 0.1})})
    self:legend({{'#FFB899F2', 'Bones of the animator'}})

    self:frame({
        hint = 'The puppet is a tree of nodes, and each limb follows its bone through a bone attachment, so the animator moves the skeleton and nothing else. Hand the flag to another bone, lift it and turn it by its offset, fade in the wave of the left hand, an additive layer over any clip, and drag the puppet: the lilac dots are the bones that the animator reports.',
        act = 'Walk the puppet there',
        code = self:source(),
        controls = {
            ui.formField{label = 'Clip', ui.stepper{id = 'clip', items = Attachments.clipItems, selected = 'march', wrap = true, onChange = function(event) self.animator.clip = event.value end}},
            ui.formField{label = 'Bone of the flag', ui.stepper{id = 'bone', items = Attachments.boneItems, selected = self.bone, wrap = true, onChange = function(event) self:setBone(event.value) end}},
            ui.formField{label = 'Lift of the flag (m)', ui.slider{id = 'lift', min = -0.3, max = 0.3, step = 0.01, value = 0, showValue = true, decimals = 2, onChange = function(event) self:setOffset(event.value, self.turn) end}},
            ui.formField{label = 'Turn of the flag (degrees)', ui.slider{id = 'turn', min = -180, max = 180, step = 5, value = 0, showValue = true, onChange = function(event) self:setOffset(self.lift, event.value) end}},
            ui.toggle{id = 'hello', text = 'Wave the left hand on a layer', checked = false, onChange = function(event) self:setWaving(event.checked) end},
            ui.toggle{id = 'bones', text = 'Show the bones', checked = true, onChange = function(event) self.showBones = event.checked end},
            ui.toggle{id = 'paused', text = 'Paused', checked = false, onChange = function(event) self.animator.paused = event.checked end},
        },
    })
end

function Attachments.skeletonBones()
    local bones = {}
    for index, bone in ipairs(Attachments.bones) do
        bones[index] = {name = bone.name, parent = bone.parent, position = m.vec3(bone.position[1], bone.position[2], bone.position[3])}
    end
    return bones
end

-- A clip of rotation tracks on bones by their names, with the height of the hips when the clip bobs them.
function Attachments.clipOf(name, description)
    local tracks = {}
    for _, turn in ipairs(description.turns) do
        local times, values = {}, {}
        for index, angle in ipairs(turn.angles) do
            local rotation = m.fromAxisAngle(m.vec3(turn.axis[1], turn.axis[2], turn.axis[3]), angle)
            times[index] = (index - 1) / (#turn.angles - 1) * description.duration
            values[#values + 1], values[#values + 2], values[#values + 3], values[#values + 4] = rotation.x, rotation.y, rotation.z, rotation.w
        end
        tracks[#tracks + 1] = animation3d.newTrack({target = turn.bone, property = 'rotation', type = 'quat', times = times, values = values})
    end
    if description.hips then
        local times, values = {}, {}
        for index, height in ipairs(description.hips) do
            times[index] = (index - 1) / (#description.hips - 1) * description.duration
            values[#values + 1], values[#values + 2], values[#values + 3] = 0, height, 0
        end
        tracks[#tracks + 1] = animation3d.newTrack({target = 'Hips', property = 'position', type = 'vec3', times = times, values = values})
    end
    return animation3d.newClip({name = name, tracks = tracks})
end

function Attachments:limbMesh(limb)
    if limb.ball then
        return shapes.sphere(1)
    end
    if limb.block then
        return shapes.box(1)
    end
    return parts.cylinder()
end

-- Where the mesh of a limb lies in the space of its bone.
function Attachments:limbPlace(limb)
    local center = limb.center or {0, 0, 0}
    if limb.ball then
        return m.compose(center, nil, {limb.ball, limb.ball, limb.ball})
    end
    if limb.block then
        return m.compose(center, nil, limb.block)
    end
    local child = self.skeleton.bones[self.skeleton:findBone(limb.to)]
    return parts.rod(m.vec3(0, 0, 0), m.vec3(child.position.x, child.position.y, child.position.z), limb.radius)
end

-- Fades the additive layer of the wave in or out over the clip that plays.
function Attachments:setWaving(waving)
    self.waving = waving
    self.animator:fadeLayer('hello', waving and 1 or 0, Attachments.helloFade)
    self:setCode(self:source())
end

function Attachments:setBone(bone)
    self.bone = bone
    self.holder:set('bone', bone)
    self:applyOffset()
    self:setCode(self:source())
end

function Attachments:setOffset(lift, turn)
    self.lift, self.turn = lift, turn
    self:applyOffset()
    self:setCode(self:source())
end

-- The offset of the flag from its bone: the grip of the bone, lifted along the pole and tilted about the axis `x` of the flag by the controls.
function Attachments:offset()
    local grip = Attachments.grips[self.bone]
    local rotation = grip.rotation * m.fromAxisAngle(m.vec3(1, 0, 0), math.rad(self.turn))
    local position = grip.position + rotation:rotate(m.vec3(0, self.lift, 0))
    return position, rotation
end

function Attachments:applyOffset()
    local position, rotation = self:offset()
    self.holder:set('offsetPosition', position)
    self.holder:set('offsetRotation', rotation)
end

function Attachments:act(ray)
    local hit = ray:cast(m.plane3dFromPoint(m.vec3(0, 1, 0), m.vec3(0, 0, 0)))
    if hit then
        self.puppet.position = m.vec3(m.clamp(hit.point.x, -2.5, 2.5), 0, m.clamp(hit.point.z, -2.5, 2.5))
    end
end

-- The calls that set up the puppet and its flag, with the values of the controls.
function Attachments:source()
    local lines = {
        "local animator = animation3d.animator(puppet:addComponent('animator3d', {clip = 'march'}))",
        'animator.skeleton = animation3d.newSkeleton(bones)  -- 16 bones, parents first.',
        "limb:addComponent('boneAttachment3d', {bone = 'ThighL'})  -- One for each limb.",
        string.format("local holder = flag:addComponent('boneAttachment3d', {bone = '%s'})", self.bone),
        string.format("local grip = grips.%s  -- Where the bone holds the pole of the flag.", self.bone),
        string.format('local tilt = grip.rotation * m.fromAxisAngle(m.vec3(1, 0, 0), math.rad(%d))', self.turn),
        string.format("holder:set('offsetPosition', grip.position + tilt:rotate(m.vec3(0, %.2f, 0)))", self.lift),
        "holder:set('offsetRotation', tilt)",
        string.format("local hand = puppet.worldMatrix * animator:modelMatrix('%s')", self.bone),
        "animator:addLayer('hello', {clip = 'hello', mode = 'additive', weight = 0, mask = {UpperArmL = 1, ForearmL = 1}})",
        string.format("animator:fadeLayer('hello', %d, %.1f)  -- The wave of the left hand.", self.waving and 1 or 0, Attachments.helloFade),
    }
    return table.concat(lines, '\n')
end

-- The attachments place their nodes in the late phase, after the scenes updated, so the meshes follow them just before the frame draws.
function Attachments:render()
    local root = self.puppet.worldMatrix
    self.meshes:place()
    for index, dot in ipairs(self.dots) do
        dot.visible = self.showBones
        dot.transform = root * self.animator:modelMatrix(index)
    end
    Attachments.super.render(self)
end

function Attachments:update(dt)
    Attachments.super.update(self, dt)
    self:checkPlacement()

    local bone = (self.puppet.worldMatrix * self.animator:modelMatrix(self.bone)):translation()
    local flag = self.flag.worldPosition
    self:status(string.format('The animator plays %s at %.2f s with the wave at %.2f. The bone %s stands at (%.2f, %.2f, %.2f) and the flag at (%.2f, %.2f, %.2f), %.2f m from it.', self.animator.clip, self.animator.time, self.animator:layerWeight('hello'), self.bone, bone.x, bone.y, bone.z, flag.x, flag.y, flag.z, (flag - bone):length()))
end

-- The flag lands where the bone of the last update stands in the space of the puppet, moved by its offset: the update keeps the place it expects, and the next update compares it with where the attachment put the flag, in the space of the puppet, so a drag of the puppet between the two updates changes nothing.
function Attachments:checkPlacement()
    if self.checked then
        return
    end
    if self.expected then
        local gap = (self.puppet:toLocal(self.flag.worldPosition) - self.expected):length()
        self.checked = true
        self.results:set('placement', gap < 0.001 and 'pass' or 'fail', 'A bone attachment places its node at its bone moved by its offset', string.format('The flag stands %.2f mm from where the bone %s of the pose of the animator puts it, lifted %.2f m.', gap * 1000, self.bone, self.lift))

        -- The marching puppet carries the flag in its right fist with the forearm held forward, so the pole stands upright.
        local pole = self.flag.worldRotation:rotate(m.vec3(0, 1, 0))
        local lean = math.deg(math.acos(math.min(1, pole.y)))
        self.results:set('upright', lean < Attachments.mostLean and 'pass' or 'fail', 'The marching puppet holds the flag upright', string.format('The pole leans %.0f degrees from upright, and at most %.0f is expected.', lean, Attachments.mostLean))
        return
    end
    if self.animator.time > 0 then
        local position, rotation = self:offset()
        local offset = m.compose(position, rotation)
        self.expected = (self.animator:modelMatrix(self.bone) * offset):translation()
    end
end

return Attachments
