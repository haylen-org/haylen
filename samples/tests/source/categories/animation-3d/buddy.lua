-- The skinned character of `content/animation-3d/buddy.glb`, which the tool `tools/animation-3d/write-buddy.py` writes: its skeleton, skin, skin weights and clips read from the glTF file, and copies of its mesh that bend on the CPU. The render world draws meshes and knows no skins, so each copy is a dynamic mesh whose positions and normals `bend` writes from a pose in every frame.
local animation3d = require('haylen.animation3d')
local collections = require('haylen.collections')
local gltf = require('haylen.gltf')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')

local Buddy = haylen.class('Buddy3D')

Buddy.path = 'animation-3d/buddy.glb'

-- A box that holds the character in every pose of its clips, which the bent meshes keep as their bounds, so culling never drops a raised arm.
Buddy.bounds = m.box3d({-1.3, -0.1, -0.9}, {1.3, 2.2, 0.9})

function Buddy:init()
    local document = gltf.read(Buddy.path)
    local skin = document.skins[1]
    local primitive = document.meshes[1].primitives[1]
    self.skeleton = animation3d.skeletonFromGltf(document, skin)
    self.skin = animation3d.skinFromGltf(document, skin, self.skeleton)
    self.weights = animation3d.skinWeightsFromGltf(document, document.meshes[1], self.skin, {influences = 4})
    self.positions = document:readAccessor(primitive.attributes.POSITION)
    self.normals = document:readAccessor(primitive.attributes.NORMAL)
    self.colors = document:readAccessor(primitive.attributes.COLOR_0)

    -- The file counts its vertices from zero and a list of the indices of a mesh counts them from one.
    self.indices = document:readUnsigned(primitive.indices)
    for index = 1, #self.indices do
        self.indices[index] = self.indices[index] + 1
    end

    self.clips = {}
    self.clipNames = {}
    for _, clip in ipairs(animation3d.clipsFromGltf(document)) do
        self.clips[clip.name] = clip
        self.clipNames[#self.clipNames + 1] = clip.name
    end
end

-- A copy of the mesh at rest with the buffers its bent vertices go into, which the first `bend` fills.
function Buddy:newCopy()
    local mesh = graphics3d.newMesh({positions = self.positions, normals = self.normals, colors = self.colors, indices = self.indices, dynamic = true, label = 'buddy'})
    mesh:setBounds(Buddy.bounds)
    return {mesh = mesh, positions = collections.newFloatBuffer(#self.positions), normals = collections.newFloatBuffer(#self.normals)}
end

-- The mesh with its skin, which an instance bends on the GPU by the pose it takes through `setPose`.
function Buddy:newSkinnedMesh()
    local mesh = graphics3d.newMesh({positions = self.positions, normals = self.normals, colors = self.colors, indices = self.indices, skinWeights = self.weights, label = 'buddy'})
    mesh:setBounds(Buddy.bounds)
    return mesh
end

-- Bends a copy into a pose, whose model matrices are current, by blended matrices or by dual quaternions.
function Buddy:bend(copy, pose, dualQuaternions)
    self.weights:skin(pose, self.skin, self.positions, copy.positions, {normals = self.normals, skinnedNormals = copy.normals, dualQuaternions = dualQuaternions})
    copy.mesh:updateVertices({positions = copy.positions, normals = copy.normals, colors = self.colors, first = 1})
end

-- The material of the character, white so the colors of its vertices show as they are painted.
function Buddy.material()
    return graphics3d.newMaterial({roughness = 0.55})
end

return Buddy
