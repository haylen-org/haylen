-- Skins on the CPU: the character of `buddy.glb` plays a clip of its file in a pose, and the person twists and bends its left forearm and moves a ball that its head follows, all written into the pose on top of the clip. The same pose bends the mesh by blended matrices in the left pane and by dual quaternions in the right one, so a twisted forearm pinches thin on the left and keeps its volume on the right, and the bones of the skeleton show through the skin on demand.
local animation3d = require('haylen.animation3d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local Buddy = require('categories.animation-3d.buddy')
local parts = require('categories.animation-3d.parts')
local shapes = require('categories.graphics-3d.shapes')

local Skinning = haylen.class('Skinning3D', Stage3D)

Skinning.panes = 2
Skinning.yaw = math.rad(20)
Skinning.pitch = math.rad(12)

Skinning.clips = {{id = 'rest', text = 'Rest pose'}, {id = 'idle', text = 'Idle'}, {id = 'walk', text = 'Walk'}, {id = 'wave', text = 'Wave'}}

-- The middle of the forearm along `x` at rest, where the test measures how thick the bent arm stays, and the radius of the bones that show through the skin.
Skinning.forearmMiddle = 0.62
Skinning.boneRadius = 0.018

function Skinning:enter()
    self.buddy = Buddy()
    self.pose = animation3d.newPose(self.buddy.skeleton)
    self.clipName = 'idle'
    self.time = 0
    self.twist = 150
    self.bend = 0
    self.looking = true
    self.showBones = false
    self.ballPoint = m.vec3(1.2, 1.5, 1.4)
    self.ring = self:forearmRing()
    self.results = Results(self.entry.code)
    self.bones = self.buddy.skeleton.bones

    local floor = parts.material('grass')
    local body = Buddy.material()
    local stick = graphics3d.newMaterial({model = 'unlit', baseColor = parts.colors.sun, overlay = true})
    local joint = graphics3d.newMaterial({model = 'unlit', baseColor = parts.colors.coral, overlay = true})
    local ball = parts.material('pink', {roughness = 0.35})
    local rod, sphere = parts.cylinder(), shapes.sphere(1)
    self.views = {}
    for pane = 1, 2 do
        local world = self:renderWorld(pane)
        local copy = self.buddy:newCopy()
        world:add({mesh = shapes.floor(6), materials = {floor}})
        world:add({mesh = copy.mesh, materials = {body}})
        local view = {copy = copy, ball = world:add({mesh = sphere, materials = {ball}}), bones = {}, joints = {}}
        for index, bone in ipairs(self.bones) do
            view.joints[index] = world:add({mesh = sphere, materials = {joint}, castsShadows = false, visible = false})
            if bone.parent then
                view.bones[index] = world:add({mesh = rod, materials = {stick}, castsShadows = false, visible = false})
            end
        end
        self.views[pane] = view
    end
    self.orbit:frame(m.box({-1, 0, -0.6}, {1, 2, 0.6}))

    self:addHandle({id = 'ball', text = 'Ball', color = Test.warm, box = m.box({-2.5, 0.3, -2.5}, {2.5, 2.5, 2.5}), get = function() return self.ballPoint end, set = function(point) self.ballPoint = point end})
    self:frame({
        hint = 'One pose bends the character twice: blended matrices on the left and dual quaternions on the right. Twist the left hand and see the forearm pinch thin on the left and keep its volume on the right. The head turns to the ball on top of the clip.',
        act = 'Put the ball there',
        code = self:source(),
        controls = {
            ui.formField{label = 'Clip of the file', ui.stepper{id = 'clip', items = Skinning.clips, selected = self.clipName, wrap = true, onChange = function(event) self:pickClip(event.value) end}},
            ui.formField{label = 'Twist of the left hand, in degrees', ui.slider{id = 'twist', min = -180, max = 180, step = 5, value = self.twist, showValue = true, decimals = 0, onChange = function(event) self.twist = event.value end}},
            ui.formField{label = 'Bend of the left elbow, in degrees', ui.slider{id = 'bend', min = -90, max = 90, step = 5, value = self.bend, showValue = true, decimals = 0, onChange = function(event) self.bend = event.value end}},
            ui.toggle{id = 'look', text = 'Head follows the ball', checked = self.looking, onChange = function(event) self.looking = event.checked end},
            ui.toggle{id = 'bones', text = 'Show the bones', checked = self.showBones, onChange = function(event) self.showBones = event.checked end},
        },
    })
end

-- The vertices of the ring of the left forearm nearest its middle at rest, whose spread tells how thick the bent forearm stays.
function Skinning:forearmRing()
    local positions = self.buddy.positions
    local nearest = math.huge
    for vertex = 0, #positions // 3 - 1 do
        local x, y, z = positions[vertex * 3 + 1], positions[vertex * 3 + 2], positions[vertex * 3 + 3]
        if x > 0.3 and math.abs(y - 0.96) < 0.1 and math.abs(z) < 0.1 then
            nearest = math.min(nearest, math.abs(x - Skinning.forearmMiddle))
        end
    end
    local ring = {}
    for vertex = 0, #positions // 3 - 1 do
        local x, y, z = positions[vertex * 3 + 1], positions[vertex * 3 + 2], positions[vertex * 3 + 3]
        if x > 0.3 and math.abs(y - 0.96) < 0.1 and math.abs(z) < 0.1 and math.abs(math.abs(x - Skinning.forearmMiddle) - nearest) < 1.0e-4 then
            ring[#ring + 1] = vertex
        end
    end
    return ring
end

-- The width of the ring of a bent copy: twice the average distance of its vertices from their middle, in meters.
function Skinning:thickness(copy)
    local positions = copy.positions
    local cx, cy, cz = 0, 0, 0
    for _, vertex in ipairs(self.ring) do
        cx, cy, cz = cx + positions[vertex * 3 + 1], cy + positions[vertex * 3 + 2], cz + positions[vertex * 3 + 3]
    end
    local count = #self.ring
    cx, cy, cz = cx / count, cy / count, cz / count
    local spread = 0
    for _, vertex in ipairs(self.ring) do
        spread = spread + math.sqrt((positions[vertex * 3 + 1] - cx) ^ 2 + (positions[vertex * 3 + 2] - cy) ^ 2 + (positions[vertex * 3 + 3] - cz) ^ 2)
    end
    return spread / count * 2
end

function Skinning:pickClip(name)
    self.clipName = name
    self.time = 0
end

function Skinning:act(ray)
    local hit = ray:cast(m.planeFromPoint(m.vec3(0, 1, 0), self.ballPoint))
    if hit then
        self.ballPoint = m.vec3(m.clamp(hit.point.x, -2.5, 2.5), self.ballPoint.y, m.clamp(hit.point.z, -2.5, 2.5))
    end
end

-- Samples the clip into the pose, then writes the twist, the bend and the turn of the head over what the clip gave.
function Skinning:posed(dt)
    local pose = self.pose
    pose:setRest()
    local clip = self.buddy.clips[self.clipName]
    if clip then
        self.time = (self.time + dt) % clip.duration
        pose:sample(clip, self.time)
    end

    local hand = pose:transform('HandL')
    hand.rotation = hand.rotation * m.fromAxisAngle(m.vec3(1, 0, 0), math.rad(self.twist))
    pose:setTransform('HandL', hand)
    local forearm = pose:transform('ForearmL')
    forearm.rotation = forearm.rotation * m.fromAxisAngle(m.vec3(0, 1, 0), math.rad(self.bend))
    pose:setTransform('ForearmL', forearm)

    -- The head looks along `z`, so it turns its back axis away from the ball, within the space of the spine that carries it.
    if self.looking then
        pose:computeModelMatrices()
        local neck = pose:modelMatrix('Head'):translation()
        local away = neck - self.ballPoint
        if away:length() > 0.05 then
            local spine = m.transform3d(pose:modelMatrix('Spine')).rotation
            local head = pose:transform('Head')
            head.rotation = spine:inverse() * m.lookRotation(away:normalized(), m.vec3(0, 1, 0))
            pose:setTransform('Head', head)
        end
    end
    pose:computeModelMatrices()
end

-- Places the bones from each parent to its child and a dot at each joint, through the skin.
function Skinning:placeBones(view)
    for index, bone in ipairs(self.bones) do
        local at = self.pose:modelMatrix(index):translation()
        local dot = view.joints[index]
        dot.visible = self.showBones
        dot.transform = m.compose(at, nil, {0.035, 0.035, 0.035})
        local stick = view.bones[index]
        if stick then
            stick.visible = self.showBones
            stick.transform = parts.rod(self.pose:modelMatrix(bone.parent):translation(), at, Skinning.boneRadius)
        end
    end
end

-- The calls that pose and bend the character with the values of the controls.
function Skinning:source()
    local lines = {}
    if self.clipName ~= 'rest' then
        lines[#lines + 1] = string.format('pose:sample(clips.%s, time)', self.clipName)
    end
    lines[#lines + 1] = "local hand = pose:transform('HandL')"
    lines[#lines + 1] = string.format('hand.rotation = hand.rotation * m.fromAxisAngle(m.vec3(1, 0, 0), m.radians(%d))', self.twist)
    lines[#lines + 1] = "pose:setTransform('HandL', hand)"
    lines[#lines + 1] = 'pose:computeModelMatrices()'
    lines[#lines + 1] = 'weights:skin(pose, skin, positions, bent, {dualQuaternions = true})'
    return table.concat(lines, '\n')
end

function Skinning:update(dt)
    Skinning.super.update(self, dt)
    self:posed(dt)
    for pane, view in ipairs(self.views) do
        self.buddy:bend(view.copy, self.pose, pane == 2)
        view.ball.transform = m.compose(self.ballPoint, nil, {0.12, 0.12, 0.12})
        self:placeBones(view)
    end
    self:setCode(self:source())
    local weights = self.buddy.weights
    local blended, dual = self:thickness(self.views[1].copy), self:thickness(self.views[2].copy)
    self:status(string.format('Bones %d, joints %d, vertices %d, %d influences each. Middle of the forearm %.1f cm thick with matrices, %.1f cm with dual quaternions, 17 cm at rest.', self.buddy.skeleton.boneCount, self.buddy.skin.jointCount, weights.vertexCount, weights.influenceCount, blended * 100, dual * 100))
    self:checkVolume(blended, dual)
end

-- The first frame bends the forearm twisted by 150 degrees, where blended matrices pinch it to a fraction of its rest width and dual quaternions keep most of it.
function Skinning:checkVolume(blended, dual)
    if self.checked then
        return
    end
    self.checked = true
    local kept = dual > 0.12 and blended < dual * 0.6
    self.results:set('volume', kept and 'pass' or 'fail', 'Dual quaternions keep the volume of a twisted forearm', string.format('At a twist of %d degrees the middle of the forearm is %.1f cm thick with matrices and %.1f cm with dual quaternions.', self.twist, blended * 100, dual * 100))
end

function Skinning:draw()
    for pane, text in ipairs({'Blended matrices', 'Dual quaternions'}) do
        local rect = self.orbit.panes[pane].rect
        if rect then
            Test.caption(text, rect.x + 12, rect.y + self.caption / 2, {color = Test.ink, anchor = {0, 0.5}, wrap = false, maxWidth = rect.width - 24, minScale = 0.5, layer = 40})
        end
    end
end

return Skinning
