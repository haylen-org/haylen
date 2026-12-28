-- The wooden puppet that the tests of 3D animation make in Lua: its skeleton of 16 bones, its rigid limbs of `content/animation-3d/puppet.glb`, each a node that a bone attachment places at its bone, and the clips of rotation tracks on its bones that march, wave and bow, and its gaits, so every puppet of the category moves and looks the same.
local animation3d = require('haylen.animation3d')
local m = require('haylen.math')

local Models = require('harness.models')
local parts = require('categories.animation-3d.parts')
local shapes = require('categories.graphics-3d.shapes')

local Puppet = {}

-- The bones of the puppet in its rest pose, parents first, with its arms and legs hanging down.
Puppet.bones = {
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

-- The colors of the palette that its limbs take.
Puppet.colors = {'coral', 'wood', 'cream', 'ink', 'pink', 'sun'}

-- The turns of the clips that every puppet plays: for each bone an axis and its angles over the clip, with the height of the hips when they bob.
Puppet.clips = {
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

-- The gaits of a puppet: a rest that breathes in place, and a walk and a run whose `stride` is how far the hips travel in one pass, in meters, the run with longer strides in a shorter pass and leaning forward.
Puppet.gaits = {
    rest = {duration = 2, hips = {0.95, 0.94, 0.95}, turns = {
        {bone = 'Chest', axis = {1, 0, 0}, angles = {0, 0.03, 0}},
        {bone = 'UpperArmL', axis = {0, 0, 1}, angles = {0.08, 0.11, 0.08}},
        {bone = 'UpperArmR', axis = {0, 0, 1}, angles = {-0.08, -0.11, -0.08}},
    }},
    walk = {duration = 1.2, stride = 1, hips = {0.95, 0.93, 0.92, 0.94, 0.95, 0.93, 0.92, 0.94, 0.95}, turns = {
        {bone = 'ThighL', axis = {1, 0, 0}, angles = {-0.45, 0, 0.4, 0, -0.45}},
        {bone = 'ShinL', axis = {1, 0, 0}, angles = {0.1, 0.05, 0.15, 0.7, 0.1}},
        {bone = 'ThighR', axis = {1, 0, 0}, angles = {0.4, 0, -0.45, 0, 0.4}},
        {bone = 'ShinR', axis = {1, 0, 0}, angles = {0.15, 0.7, 0.1, 0.05, 0.15}},
        {bone = 'UpperArmL', axis = {1, 0, 0}, angles = {0.35, 0, -0.35, 0, 0.35}},
        {bone = 'UpperArmR', axis = {1, 0, 0}, angles = {-0.35, 0, 0.35, 0, -0.35}},
        {bone = 'ForearmL', axis = {1, 0, 0}, angles = {-0.3, -0.3}},
        {bone = 'ForearmR', axis = {1, 0, 0}, angles = {-0.3, -0.3}},
    }},
    run = {duration = 0.7, stride = 1.6, hips = {0.9, 0.86, 0.9, 0.96, 0.9, 0.86, 0.9, 0.96, 0.9}, turns = {
        {bone = 'Spine', axis = {1, 0, 0}, angles = {0.22, 0.22}},
        {bone = 'ThighL', axis = {1, 0, 0}, angles = {-0.8, 0, 0.6, -0.2, -0.8}},
        {bone = 'ShinL', axis = {1, 0, 0}, angles = {0.2, 0.15, 0.5, 1.4, 0.2}},
        {bone = 'ThighR', axis = {1, 0, 0}, angles = {0.6, -0.2, -0.8, 0, 0.6}},
        {bone = 'ShinR', axis = {1, 0, 0}, angles = {0.5, 1.4, 0.2, 0.15, 0.5}},
        {bone = 'UpperArmL', axis = {1, 0, 0}, angles = {0.7, 0, -0.7, 0, 0.7}},
        {bone = 'UpperArmR', axis = {1, 0, 0}, angles = {-0.7, 0, 0.7, 0, -0.7}},
        {bone = 'ForearmL', axis = {1, 0, 0}, angles = {-1.3, -1.3}},
        {bone = 'ForearmR', axis = {1, 0, 0}, angles = {-1.3, -1.3}},
    }},
}

-- The skeleton of the puppet, which every puppet of a test shares.
function Puppet.skeleton()
    local bones = {}
    for index, bone in ipairs(Puppet.bones) do
        bones[index] = {name = bone.name, parent = bone.parent, position = m.vec3(bone.position[1], bone.position[2], bone.position[3])}
    end
    return animation3d.newSkeleton(bones)
end

-- A clip of rotation tracks on bones by their names, with the height of the hips when the clip bobs them. A clip that walks carries the hips `stride` meters forward in one pass while they turn by `turn` radians around up, so the hips follow an arc, which the root motion of an animator takes out of the pose.
function Puppet.clipOf(name, description)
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
        Puppet.addHips(tracks, description)
    end
    return animation3d.newClip({name = name, tracks = tracks})
end

-- The clip of a gait. With a `radius` its hips travel the stride of the gait along a circle of that radius in each pass, and without one the puppet keeps to its place, for a test that moves it itself.
function Puppet.gaitClip(name, radius)
    local gait = Puppet.gaits[name]
    local stride = radius and gait.stride or 0
    return Puppet.clipOf(name, {duration = gait.duration, stride = stride, turn = radius and stride / radius or 0, hips = gait.hips, turns = gait.turns})
end

-- The tracks of the hips: their height at each key, and along the arc of a clip that walks, their place and their heading.
function Puppet.addHips(tracks, description)
    local stride, turn = description.stride or 0, description.turn or 0
    local times, places, headings = {}, {}, {}
    for index, height in ipairs(description.hips) do
        local share = (index - 1) / (#description.hips - 1)
        local heading = turn * share
        local x, z = 0, stride * share
        if turn ~= 0 then
            local radius = stride / turn
            x, z = radius * (1 - math.cos(heading)), radius * math.sin(heading)
        end
        times[index] = share * description.duration
        places[#places + 1], places[#places + 2], places[#places + 3] = x, height, z
        local rotation = m.fromAxisAngle(m.vec3(0, 1, 0), heading)
        headings[#headings + 1], headings[#headings + 2], headings[#headings + 3], headings[#headings + 4] = rotation.x, rotation.y, rotation.z, rotation.w
    end
    tracks[#tracks + 1] = animation3d.newTrack({target = 'Hips', property = 'position', type = 'vec3', times = times, values = places})
    if turn ~= 0 then
        tracks[#tracks + 1] = animation3d.newTrack({target = 'Hips', property = 'rotation', type = 'quat', times = times, values = headings})
    end
end

-- Gives a puppet node its limbs, each a node below it that a bone attachment places at its bone, with the model of `puppet.glb` named after the bone, which follows it. The table `materials` keeps the material of each color, so the puppets of a test share them.
function Puppet.dress(root, meshes, materials)
    for _, color in ipairs(Puppet.colors) do
        materials[color] = materials[color] or parts.material(color)
    end
    for _, bone in ipairs(Puppet.bones) do
        local node = root:add({name = 'Limb' .. bone.name})
        node:addComponent('boneAttachment3d', {bone = bone.name})
        local model = Models.get('animation-3d/puppet', bone.name)
        meshes:addParts(node, model.mesh, Models.materials(model, materials), m.compose(m.vec3(0, 0, 0)))
    end
end

-- The mesh of a limb that a test adds to the puppet, such as a tail: a ball, a block or a rod down to the next bone.
function Puppet.limbMesh(limb)
    if limb.ball then
        return shapes.sphere(1)
    end
    if limb.block then
        return shapes.box(1)
    end
    return parts.cylinder()
end

-- Where the mesh of a limb lies in the space of its bone.
function Puppet.limbPlace(limb, skeleton)
    local center = limb.center or {0, 0, 0}
    if limb.ball then
        return m.compose(center, nil, {limb.ball, limb.ball, limb.ball})
    end
    if limb.block then
        return m.compose(center, nil, limb.block)
    end
    local child = skeleton.bones[skeleton:findBone(limb.to)]
    return parts.rod(m.vec3(0, 0, 0), m.vec3(child.position.x, child.position.y, child.position.z), limb.radius)
end

return Puppet
