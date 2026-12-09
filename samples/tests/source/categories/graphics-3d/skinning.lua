-- Skinned and morphed meshes: a garden of tentacles on a floor under a low sun, each a tube that a chain of six bones sways in a wave of its own and two morph targets swell at its bulb and pinch at its waist, deformed on the GPU from the palette and the weights of each instance, with shadows that follow their pose.
local animation3d = require('haylen.animation3d')
local debugging = require('haylen.debug')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local Skinning = haylen.class('Skinning', Test)

local kBones = 6
local kBoneLength = 0.3
local kRings = 13
local kSegments = 12

local kCounts = {{id = '1', text = 'One tentacle'}, {id = '16', text = '16 tentacles'}, {id = '64', text = '64 tentacles'}}
local kMorphs = {{id = 'breathe', text = 'Swell and pinch'}, {id = 'still', text = 'No morph'}}

local kCode = [[
local tube = graphics3d.newMesh({positions = positions, indices = indices, joints = joints, weights = weights,
    morphTargets = animation3d.newMorphTargets(#positions, {bulb, waist})})
local tentacle = world:add({mesh = tube, materials = {pink}})
pose:computeModelMatrices()
tentacle:setPose(skin, pose)
tentacle.morphWeights = {swell, pinch}]]

-- A tube along the bones, whose rings follow the two bones around their height, with a target that swells the bulb at its top and one that pinches its waist, each moving only the rings it names.
function Skinning.tube()
    local positions, normals, joints, weights, indices = {}, {}, {}, {}, {}
    local bulb = {name = 'bulb', vertices = {}, positions = {}}
    local waist = {name = 'waist', vertices = {}, positions = {}}
    local height = kBones * kBoneLength
    for ring = 0, kRings - 1 do
        local share = ring / (kRings - 1)
        local y = share * height
        local radius = 0.16 - share * 0.1
        local along = y / kBoneLength
        local lower = math.min(math.floor(along), kBones - 2)
        local upper = math.min(math.max(along - lower, 0), 1)
        for segment = 0, kSegments do
            local angle = math.pi * 2 * segment / kSegments
            local x, z = math.sin(angle), math.cos(angle)
            positions[#positions + 1] = m.vec3(x * radius, y, z * radius)
            normals[#normals + 1] = m.vec3(x, 0, z)
            joints[#joints + 1] = {lower, lower + 1, 0, 0}
            weights[#weights + 1] = m.vec4(1 - upper, upper, 0, 0)
            local vertex = #positions
            if ring >= kRings - 3 then
                local swell = 0.12 * (ring - (kRings - 4)) / 3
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
    for ring = 0, kRings - 2 do
        for segment = 0, kSegments - 1 do
            local bottom = ring * (kSegments + 1) + segment + 1
            local top = bottom + kSegments + 1
            for _, index in ipairs({bottom, bottom + 1, top + 1, bottom, top + 1, top}) do
                indices[#indices + 1] = index
            end
        end
    end
    local targets = animation3d.newMorphTargets(#positions, {bulb, waist})
    return graphics3d.newMesh({positions = positions, normals = normals, joints = joints, weights = weights, indices = indices, morphTargets = targets})
end

-- A chain of bones up the tube, each at rest at the top of the one below it, and the skin whose inverse bind matrices bring a vertex into the space of each bone.
function Skinning.chain()
    local bones, joints = {}, {}
    for bone = 1, kBones do
        bones[bone] = {name = 'Bone' .. bone, parent = bone > 1 and bone - 1 or nil, position = {0, bone > 1 and kBoneLength or 0, 0}}
        joints[bone] = {bone = bone, inverseBindMatrix = m.compose({0, -(bone - 1) * kBoneLength, 0})}
    end
    local skeleton = animation3d.newSkeleton(bones)
    return skeleton, animation3d.newSkin(skeleton, joints)
end

function Skinning:enter()
    self.time = 0
    self.morph = 'breathe'
    self.world = graphics3d.newRenderWorld()
    self.mesh = Skinning.tube()
    self.skeleton, self.skin = Skinning.chain()
    self.pose = animation3d.newPose(self.skeleton)
    self.material = graphics3d.newMaterial({baseColor = {r = 0.85, g = 0.45, b = 0.55, a = 1}, roughness = 0.55})
    local ground = graphics3d.newMaterial({baseColor = {r = 0.32, g = 0.36, b = 0.3, a = 1}, roughness = 0.95})
    self.world:add({mesh = shapes.floor(24), materials = {ground}})
    self.world:addLight({type = 'hemisphere', color = {r = 0.6, g = 0.7, b = 0.9, a = 1}, groundColor = {r = 0.22, g = 0.2, b = 0.18, a = 1}, intensity = 1})
    self.world:addLight({type = 'directional', direction = m.vec3(-0.6, -1, -0.5), intensity = 3, castsShadows = true})
    self.eye = graphics3d.newCamera({position = m.vec3(0, 2.4, 5.5), clearColor = {r = 0.62, g = 0.72, b = 0.82, a = 1}})
    self.eye:lookAt(m.vec3(0, 0.9, 0))
    self.tentacles = {}
    self:setCount(1)
    self:frame({
        hint = 'Each tentacle is one mesh with a skin of six bones and two morph targets. The GPU bends its vertices by the palette of its pose and moves them by the weights of its targets, so its shadow on the floor follows the same shape. More tentacles cost no more work on the CPU than their poses.',
        code = kCode,
        controls = {
            ui.formField{label = 'Count', ui.stepper{id = 'count', items = kCounts, selected = '1', onChange = function(event) self:setCount(tonumber(event.value)) end}},
            ui.formField{label = 'Morph', ui.stepper{id = 'morph', items = kMorphs, selected = 'breathe', onChange = function(event) self.morph = event.value end}},
        },
        focus = 'count',
    })
end

-- Lays the tentacles out in a square grid around the middle of the floor.
function Skinning:setCount(count)
    for _, tentacle in ipairs(self.tentacles) do
        self.world:remove(tentacle.instance)
    end
    self.tentacles = {}
    local side = math.ceil(math.sqrt(count))
    local spacing = count == 1 and 0 or 4 / side
    for index = 0, count - 1 do
        local column, row = index % side, index // side
        local place = m.vec3((column - (side - 1) / 2) * spacing, 0, (row - (side - 1) / 2) * spacing)
        self.tentacles[#self.tentacles + 1] = {instance = self.world:add({mesh = self.mesh, materials = {self.material}, transform = m.compose(place)}), phase = index * 0.7}
    end
end

-- Sways every tentacle by a wave that runs up its bones, and swells its bulb and pinches its waist in turn.
function Skinning:update(dt)
    Skinning.super.update(self, dt)
    self.time = self.time + dt
    for _, tentacle in ipairs(self.tentacles) do
        local time = self.time * 1.6 + tentacle.phase
        self.pose:setTransform(1, m.transform3d({0, 0, 0}, m.fromAxisAngle(m.up(), tentacle.phase)))
        for bone = 2, kBones do
            self.pose:setTransform(bone, m.transform3d({0, kBoneLength, 0}, m.fromAxisAngle({0, 0, 1}, math.sin(time - bone * 0.6) * 0.35)))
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

-- The view covers the play area, whose place on the screen the camera takes as a share of the visible area.
function Skinning:render()
    graphics2d.beginScreen({order = -1})
    local visible = viewport.visibleRect()
    graphics2d.drawRect(visible, ui.themeColor('background'))
    local stage = self.stage
    if not stage then
        return
    end
    self.eye.viewport = {x = (stage.x - visible.x) / visible.width, y = (stage.y - visible.y) / visible.height, width = stage.width / visible.width, height = stage.height / visible.height}
    graphics3d.render(self.world, self.eye)
end

return Skinning
