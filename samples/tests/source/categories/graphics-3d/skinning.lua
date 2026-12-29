-- Skinned and morphed meshes: a garden of tentacles on the plinth of the stage, each a tube that a chain of six bones sways in a wave of its own and two morph targets swell at its bulb and pinch at its waist, deformed on the GPU from the palette and the weights of each instance, with shadows that follow their pose.
local animation3d = require('haylen.animation3d')
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')

local Skinning = haylen.class('Skinning', Stage3D)

-- The bones of a tentacle and the length of each in meters, and the rings and the segments of its tube.
Skinning.bones = 6
Skinning.boneLength = 0.3
Skinning.rings = 13
Skinning.segments = 12

Skinning.counts = {{id = '1', text = 'One tentacle'}, {id = '16', text = '16 tentacles'}, {id = '64', text = '64 tentacles'}}
Skinning.morphs = {{id = 'breathe', text = 'Swell and pinch'}, {id = 'still', text = 'No morph'}}

-- The side of the square that the tentacles stand in, in meters, and the reach of a tentacle that sways and swells around its root.
Skinning.field = 4
Skinning.reach = 0.45

Skinning.yaw = math.rad(-22)
Skinning.pitch = math.rad(22)

Skinning.code = [[
local tube = graphics3d.newMesh({positions = positions, indices = indices, joints = joints, weights = weights,
    morphTargets = animation3d.newMorphTargets(#positions, {bulb, waist})})
local tentacle = world:add({mesh = tube, materials = {violet}})
pose:computeModelMatrices()
tentacle:setPose(skin, pose)
tentacle.morphWeights = {swell, pinch}]]

-- A closed tube along the bones, whose rings follow the two bones around their height, with a flat foot and a rounded tip, a target that swells the bulb at its top and one that pinches its waist, each moving only the rings it names.
function Skinning.tube()
    local positions, normals, joints, weights, indices = {}, {}, {}, {}, {}
    local bulb = {name = 'bulb', vertices = {}, positions = {}}
    local waist = {name = 'waist', vertices = {}, positions = {}}
    local height = Skinning.bones * Skinning.boneLength
    for ring = 0, Skinning.rings - 1 do
        local share = ring / (Skinning.rings - 1)
        local y = share * height
        local radius = 0.16 - share * 0.1
        local along = y / Skinning.boneLength
        local lower = math.min(math.floor(along), Skinning.bones - 2)
        local upper = math.min(math.max(along - lower, 0), 1)
        for segment = 0, Skinning.segments do
            local angle = math.pi * 2 * segment / Skinning.segments
            local x, z = math.sin(angle), math.cos(angle)
            positions[#positions + 1] = m.vec3(x * radius, y, z * radius)
            normals[#normals + 1] = m.vec3(x, 0, z)
            joints[#joints + 1] = {lower, lower + 1, 0, 0}
            weights[#weights + 1] = m.vec4(1 - upper, upper, 0, 0)
            local vertex = #positions
            if ring >= Skinning.rings - 3 then
                local swell = 0.12 * (ring - (Skinning.rings - 4)) / 3
                bulb.vertices[#bulb.vertices + 1] = vertex
                for _, value in ipairs({x * swell, 0, z * swell}) do
                    bulb.positions[#bulb.positions + 1] = value
                end
            elseif ring >= 4 and ring <= 6 then
                local pinch = ring == 5 and 0.06 or 0.03
                waist.vertices[#waist.vertices + 1] = vertex
                for _, value in ipairs({-x * pinch, 0, -z * pinch}) do
                    waist.positions[#waist.positions + 1] = value
                end
            end
        end
    end
    for ring = 0, Skinning.rings - 2 do
        for segment = 0, Skinning.segments - 1 do
            local bottom = ring * (Skinning.segments + 1) + segment + 1
            local top = bottom + Skinning.segments + 1
            for _, index in ipairs({bottom, bottom + 1, top + 1, bottom, top + 1, top}) do
                indices[#indices + 1] = index
            end
        end
    end
    -- The foot closes the tube with a disc that faces down, and the tip with a point that the last bone carries and the bulb swells around.
    local last = Skinning.bones - 1
    positions[#positions + 1] = m.vec3(0, 0, 0)
    normals[#normals + 1] = m.vec3(0, -1, 0)
    joints[#joints + 1] = {0, 1, 0, 0}
    weights[#weights + 1] = m.vec4(1, 0, 0, 0)
    local foot = #positions
    positions[#positions + 1] = m.vec3(0, height + 0.05, 0)
    normals[#normals + 1] = m.vec3(0, 1, 0)
    joints[#joints + 1] = {last - 1, last, 0, 0}
    weights[#weights + 1] = m.vec4(0, 1, 0, 0)
    local tip = #positions
    local topRing = (Skinning.rings - 1) * (Skinning.segments + 1)
    for segment = 1, Skinning.segments do
        for _, index in ipairs({foot, segment + 1, segment, tip, topRing + segment, topRing + segment + 1}) do
            indices[#indices + 1] = index
        end
    end
    local targets = animation3d.newMorphTargets(#positions, {bulb, waist})
    return graphics3d.newMesh({positions = positions, normals = normals, joints = joints, weights = weights, indices = indices, morphTargets = targets})
end

-- A chain of bones up the tube, each at rest at the top of the one below it, and the skin whose inverse bind matrices bring a vertex into the space of each bone.
function Skinning.chain()
    local bones, joints = {}, {}
    for bone = 1, Skinning.bones do
        bones[bone] = {name = 'Bone' .. bone, parent = bone > 1 and bone - 1 or nil, position = {0, bone > 1 and Skinning.boneLength or 0, 0}}
        joints[bone] = {bone = bone, inverseBindMatrix = m.compose({0, -(bone - 1) * Skinning.boneLength, 0})}
    end
    local skeleton = animation3d.newSkeleton(bones)
    return skeleton, animation3d.newSkin(skeleton, joints)
end

function Skinning:enter()
    self.time = 0
    self.morph = 'breathe'
    self.mesh = Skinning.tube()
    self.skeleton, self.skin = Skinning.chain()
    self.pose = animation3d.newPose(self.skeleton)
    self.paint = self:material('soft')
    self.tentacles = {}
    self:setCount(16)
    self:frame({
        hint = 'Each tentacle is one mesh with a skin of six bones and two morph targets. The GPU bends its vertices by the palette of its pose and moves them by the weights of its targets, so its shadow on the plinth follows the same shape. More tentacles cost no more work on the CPU than their poses.',
        controls = {
            ui.formField{label = 'Count', ui.stepper{id = 'count', items = Skinning.counts, selected = '16', wrap = true, onChange = function(event) self:setCount(tonumber(event.selected)) end}},
            ui.formField{label = 'Morph', ui.stepper{id = 'morph', items = Skinning.morphs, selected = 'breathe', wrap = true, onChange = function(event) self.morph = event.selected end}},
        },
    })
end

-- The side of the square grid of the count, and the room between two tentacles in meters.
function Skinning.layout(count)
    local side = math.ceil(math.sqrt(count))
    return side, count == 1 and 0 or Skinning.field / side
end

-- The box that the tentacles of the count sway and swell in, which the camera frames.
function Skinning:boundsOf(count)
    local side, spacing = Skinning.layout(count)
    local half = (side - 1) / 2 * spacing + Skinning.reach
    local height = Skinning.bones * Skinning.boneLength + 0.1
    return m.box3d({-half, 0, -half}, {half, height, half})
end

-- Lays the tentacles out in a square grid around the middle of a plinth of their size, and frames them again.
function Skinning:setCount(count)
    local world = self:renderWorld()
    for _, tentacle in ipairs(self.tentacles) do
        world:remove(tentacle.instance)
    end
    if self.plinth then
        world:remove(self.plinth)
    end
    self:look({bounds = self:boundsOf(count)})
    self.plinth = self:ground()
    self.tentacles = {}
    local side, spacing = Skinning.layout(count)
    for index = 0, count - 1 do
        local column, row = index % side, index // side
        local place = m.vec3((column - (side - 1) / 2) * spacing, 0, (row - (side - 1) / 2) * spacing)
        self.tentacles[#self.tentacles + 1] = {instance = world:add({mesh = self.mesh, materials = {self.paint}, transform = m.compose(place)}), phase = index * 0.7}
    end
end

-- Sways every tentacle by a wave that runs up its bones, and swells its bulb and pinches its waist in turn.
function Skinning:update(dt)
    Skinning.super.update(self, dt)
    self.time = self.time + dt
    for _, tentacle in ipairs(self.tentacles) do
        local time = self.time * 1.6 + tentacle.phase
        self.pose:setTransform(1, m.transform3d({0, 0, 0}, m.fromAxisAngle(m.up(), tentacle.phase)))
        for bone = 2, Skinning.bones do
            self.pose:setTransform(bone, m.transform3d({0, Skinning.boneLength, 0}, m.fromAxisAngle({0, 0, 1}, math.sin(time - bone * 0.6) * 0.35)))
        end
        self.pose:computeModelMatrices()
        tentacle.instance:setPose(self.skin, self.pose)
        if self.morph == 'breathe' then
            tentacle.instance.morphWeights = {0.5 + math.sin(time * 1.3) * 0.5, 0.5 + math.cos(time * 1.3) * 0.5}
        else
            tentacle.instance.morphWeights = {0, 0}
        end
    end
    local rendering = debugging.stats().rendering
    self:status(string.format('Tentacles %d, joints %d, morph targets %d, drawn %d', #self.tentacles, self.mesh.jointCount, self.mesh.morphTargetCount, rendering.instances3D or 0))
end

return Skinning
