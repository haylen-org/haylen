-- Falls and getting up: the wooden puppet marches while its ragdoll follows the animation as kinematic bodies through the modifier of the ragdoll. A hit turns the ragdoll dynamic, so the puppet falls on with the motion of its march, and once it lies still the puppet stands under its hips and plays a clip that gets up from its back or its front, while the weight of the modifier fades the fallen ragdoll into the clip, so the animation starts from how the puppet lies.
local animation3d = require('haylen.animation3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local physics3d = require('haylen.physics3d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local NodeMeshes = require('categories.animation-3d.node-meshes')
local Puppet = require('categories.animation-3d.puppet')
local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local parts = require('categories.animation-3d.parts')
local shapes = require('categories.graphics-3d.shapes')

local GetUp = haylen.class('RagdollGetUp3D', Stage3D)

GetUp.yaw = math.rad(-30)
GetUp.pitch = math.rad(16)

-- The parts of the ragdoll on the bones of the puppet, each a solid in the space of its bone along the limb, with the cone that the limb swings in. The hands and the feet follow the parts above them.
GetUp.parts = {
    {bone = 'Hips', box = {0.34, 0.16, 0.2}, position = {0, 0, 0}},
    {bone = 'Spine', capsule = {0.26, 0.08}, position = {0, 0.11, 0}, swingLimit = 0.5},
    {bone = 'Chest', box = {0.42, 0.3, 0.22}, position = {0, 0.1, 0}, swingLimit = 0.4},
    {bone = 'Head', sphere = 0.16, position = {0, 0.14, 0}, swingLimit = 0.6},
    {bone = 'UpperArmL', capsule = {0.3, 0.05}, position = {0, -0.15, 0}, axis = {0, -1, 0}, swingLimit = 1.4},
    {bone = 'ForearmL', capsule = {0.25, 0.045}, position = {0, -0.13, 0}, axis = {0, -1, 0}, swingLimit = 1.2},
    {bone = 'UpperArmR', capsule = {0.3, 0.05}, position = {0, -0.15, 0}, axis = {0, -1, 0}, swingLimit = 1.4},
    {bone = 'ForearmR', capsule = {0.25, 0.045}, position = {0, -0.13, 0}, axis = {0, -1, 0}, swingLimit = 1.2},
    {bone = 'ThighL', capsule = {0.42, 0.06}, position = {0, -0.21, 0}, axis = {0, -1, 0}, swingLimit = 1.1},
    {bone = 'ShinL', capsule = {0.38, 0.05}, position = {0, -0.2, 0}, axis = {0, -1, 0}, swingLimit = 1.2},
    {bone = 'ThighR', capsule = {0.42, 0.06}, position = {0, -0.21, 0}, axis = {0, -1, 0}, swingLimit = 1.1},
    {bone = 'ShinR', capsule = {0.38, 0.05}, position = {0, -0.2, 0}, axis = {0, -1, 0}, swingLimit = 1.2},
}

-- The clips that get up, from lying on the back and from lying on the front: the hips rise from the floor and turn upright while the legs fold under them and the arms push.
GetUp.clips = {
    getUpBack = {duration = 1.8, hips = {0.12, 0.22, 0.55, 0.95}, turns = {
        {bone = 'Hips', axis = {1, 0, 0}, angles = {-1.57, -0.3, 0.2, 0}},
        {bone = 'ThighL', axis = {1, 0, 0}, angles = {0, -1.3, -1.6, 0}},
        {bone = 'ThighR', axis = {1, 0, 0}, angles = {0, -1.3, -1.6, 0}},
        {bone = 'ShinL', axis = {1, 0, 0}, angles = {0, 0.4, 2, 0}},
        {bone = 'ShinR', axis = {1, 0, 0}, angles = {0, 0.4, 2, 0}},
        {bone = 'UpperArmL', axis = {1, 0, 0}, angles = {0, 0.6, 0.3, 0}},
        {bone = 'UpperArmR', axis = {1, 0, 0}, angles = {0, 0.6, 0.3, 0}},
    }},
    getUpFront = {duration = 1.8, hips = {0.12, 0.45, 0.6, 0.95}, turns = {
        {bone = 'Hips', axis = {1, 0, 0}, angles = {1.57, 0.9, 0.3, 0}},
        {bone = 'ThighL', axis = {1, 0, 0}, angles = {0, -0.9, -1, 0}},
        {bone = 'ThighR', axis = {1, 0, 0}, angles = {0, -0.9, -1, 0}},
        {bone = 'ShinL', axis = {1, 0, 0}, angles = {0, 1.57, 1.6, 0}},
        {bone = 'ShinR', axis = {1, 0, 0}, angles = {0, 1.57, 1.6, 0}},
        {bone = 'UpperArmL', axis = {1, 0, 0}, angles = {0, -1.2, -0.4, 0}},
        {bone = 'UpperArmR', axis = {1, 0, 0}, angles = {0, -1.2, -0.4, 0}},
    }},
}

-- The push of a hit on the chest, in newton seconds, which knocks the puppet over backward when no tap aims it.
GetUp.push = 45

-- The ragdoll lies still once its hips move slower than this many meters per second for the time that follows, or once a fall takes the longest time.
GetUp.restSpeed = 0.15
GetUp.restTime = 0.4
GetUp.longestFall = 4

-- How long the weight of the modifier takes to fade the fallen ragdoll into the clip that gets up, in seconds.
GetUp.blend = 0.5

-- The automatic run knocks the puppet over this long after the test starts.
GetUp.firstHit = 1.5

-- How far the hips of the puppet may stand from the hips of the ragdoll in the first update of a rise, in meters.
GetUp.jumpTolerance = 0.02

function GetUp:enter()
    self.state = 'walking'
    self.strength = 0
    self.clock = 0
    self.results = Results(self.entry.code)

    local world = scene.world(self)
    self.physics = physics3d.world(world)
    self.physics:addBody({type = 'static', shape = physics3d.newBox({8, 0.2, 8}), position = {0, -0.1, 0}})

    self.tree = nodes3d.tree(world)
    self.skeleton = Puppet.skeleton()
    self.puppet = self.tree:add({name = 'Puppet'})
    self.animator = animation3d.animator(self.puppet:addComponent('animator3d', {clip = 'march'}))
    self.animator.skeleton = self.skeleton
    for name, turns in pairs(Puppet.clips) do
        self.animator:addClip(Puppet.clipOf(name, turns))
    end
    for name, turns in pairs(GetUp.clips) do
        self.animator:addClip(Puppet.clipOf(name, turns))
    end

    self.ragdoll = self.physics:addRagdoll({skeleton = self.skeleton, parts = GetUp.ragdollParts()})
    self.ragdoll.kinematic = true
    self.animator:addModifier('ragdoll', self.ragdoll.modifier)

    local render = self:renderWorld()
    self:ground({size = m.vec2(6, 6), center = m.vec2(0, 0)})
    self.meshes = NodeMeshes(render)
    Puppet.dress(self.puppet, self.meshes, self.skeleton, {})

    self:look({yaw = GetUp.yaw, pitch = GetUp.pitch, bounds = m.box3d({-1.2, 0, -1.2}, {1.2, 1.9, 1.2})})
    self:label({text = 'Puppet', node = self.puppet, box = m.box3d({-0.3, 0, -0.3}, {0.3, 1.9, 0.3})})
    self:frame({
        hint = 'The ragdoll follows the march as kinematic bodies. Knock the puppet over, or tap a limb to hit it there: the ragdoll falls on with the motion of the march, and once it lies still the puppet gets up from its back or its front while the fallen ragdoll fades into the clip.',
        act = 'Hit the puppet there',
        code = self:source(),
        controls = {
            ui.button{id = 'knock', text = 'Knock over', onClick = function() self:knockOver() end},
            ui.formField{label = 'Strength of the motors in a fall', ui.slider{id = 'strength', min = 0, max = 1, step = 0.1, value = self.strength, showValue = true, decimals = 1, onChange = function(event) self:setStrength(event.value) end}},
        },
    })
end

-- The parts of the ragdoll with their shapes.
function GetUp.ragdollParts()
    local made = {}
    for index, part in ipairs(GetUp.parts) do
        local shape
        if part.box then
            shape = physics3d.newBox(part.box)
        elseif part.capsule then
            shape = physics3d.newCapsule(part.capsule[1], part.capsule[2])
        else
            shape = physics3d.newSphere(part.sphere)
        end
        made[index] = {bone = part.bone, shape = shape, position = part.position, axis = part.axis, swingLimit = part.swingLimit}
    end
    return made
end

function GetUp:setStrength(value)
    self.strength = value
    if self.state == 'falling' then
        self.ragdoll.motorStrength = value
    end
    self:setCode(self:source())
end

-- Turns the ragdoll dynamic with the motion of the march and pushes the part that the hit lands on, the chest by default, toward the back of the puppet.
function GetUp:knockOver(body, point, direction)
    if self.state ~= 'walking' then
        return
    end

    self.state = 'falling'
    self.clock = 0
    self.still = 0
    self.ragdoll.kinematic = false
    self.ragdoll.motorStrength = self.strength
    local target = body or self.ragdoll:body(self.ragdoll:findPart('Chest'))
    local push = direction or self.puppet.worldRotation:rotate(m.vec3(0, 0, -1))
    target:applyImpulse(push * GetUp.push, point or target.position)
    self:setCode(self:source())
end

function GetUp:act(ray)
    local hit = self.physics:raycast(ray)
    if hit and self.ragdoll:findPart(self:boneOf(hit.body)) then
        local direction = m.vec3(ray.direction.x, 0, ray.direction.z):normalized()
        self:knockOver(hit.body, hit.point, direction)
    end
end

-- The bone of a body of the ragdoll, or nil for another body.
function GetUp:boneOf(body)
    for _, part in ipairs(GetUp.parts) do
        if self.ragdoll:body(self.ragdoll:findPart(part.bone)) == body then
            return part.bone
        end
    end
    return nil
end

-- Stands the node under the hips of the fallen ragdoll, turned so the clip that gets up lies as the ragdoll lies, plays that clip and fades the ragdoll into it.
function GetUp:getUp()
    local hips = self.ragdoll:body(self.ragdoll:findPart('Hips'))
    local head = self.ragdoll:body(self.ragdoll:findPart('Head'))
    local chest = self.ragdoll:body(self.ragdoll:findPart('Chest'))
    local front = chest.rotation:rotate(m.vec3(0, 0, 1))
    local headward = m.vec3(head.position.x - hips.position.x, 0, head.position.z - hips.position.z):normalized()
    self.faceUp = front.y > 0
    local forward = self.faceUp and -headward or headward

    self.puppet.position = m.vec3(hips.position.x, 0, hips.position.z)
    self.puppet.rotation = m.fromAxisAngle(m.vec3(0, 1, 0), math.atan(forward.x, forward.z))
    self.ragdoll.motorStrength = 0
    self.animator.loop = 'once'
    self.animator.clip = self.faceUp and 'getUpBack' or 'getUpFront'
    self.animator:fadeModifier('ragdoll', 0, GetUp.blend)
    self.state = 'rising'
    self.rose = false
    self:setCode(self:source())
end

-- Once the clip that gets up ends, the puppet marches again and the ragdoll follows from where the animation is.
function GetUp:stand()
    self.animator.loop = 'loop'
    self.animator.clip = 'march'
    self.ragdoll.kinematic = true
    self.ragdoll.modifier:reset()
    self.animator:fadeModifier('ragdoll', 1)
    self.state = 'walking'
    self:setCode(self:source())
end

-- The calls of the state the puppet is in.
function GetUp:source()
    local lines = {
        'local ragdoll = world:addRagdoll({skeleton = skeleton, parts = parts})',
        'ragdoll.kinematic = true  -- It follows the march as kinematic bodies.',
        "animator:addModifier('ragdoll', ragdoll.modifier)",
    }
    if self.state == 'falling' then
        lines[#lines + 1] = 'ragdoll.kinematic = false'
        lines[#lines + 1] = string.format('ragdoll.motorStrength = %.1f', self.strength)
        lines[#lines + 1] = 'chest:applyImpulse(push, point)'
    elseif self.state == 'rising' then
        lines[#lines + 1] = 'puppet.position, puppet.rotation = underTheHips, alongTheBody'
        lines[#lines + 1] = string.format("animator.clip = '%s'", self.faceUp and 'getUpBack' or 'getUpFront')
        lines[#lines + 1] = string.format("animator:fadeModifier('ragdoll', 0, %.1f)", GetUp.blend)
    else
        lines[#lines + 1] = "animator.clip = 'march'"
    end
    return table.concat(lines, '\n')
end

function GetUp:fixedUpdate(step)
    self.physics:step(step)
end

function GetUp:render()
    self.meshes:place()
    GetUp.super.render(self)
end

function GetUp:update(dt)
    GetUp.super.update(self, dt)
    self.clock = self.clock + dt
    if self.state == 'walking' and not self.knocked and self.clock > GetUp.firstHit then
        self.knocked = true
        self:knockOver()
    elseif self.state == 'falling' then
        self:watchFall(dt)
    elseif self.state == 'rising' then
        self:watchRise()
    end

    local hips = self.ragdoll:body(self.ragdoll:findPart('Hips')).position
    self:status(string.format('The puppet is %s, with the ragdoll %s at a weight of %.2f and its hips %.2f m high, and the motors at %.1f.', self.state, self.ragdoll.kinematic and 'kinematic' or 'dynamic', self.animator:modifierWeight('ragdoll'), hips.y, self.ragdoll.motorStrength))
end

-- A fall ends once the hips rest for a moment, or after the longest fall.
function GetUp:watchFall(dt)
    local hips = self.ragdoll:body(self.ragdoll:findPart('Hips'))
    self.lowest = math.min(self.lowest or math.huge, hips.position.y)
    if hips.linearVelocity:length() < GetUp.restSpeed then
        self.still = self.still + dt
    else
        self.still = 0
    end
    if self.still >= GetUp.restTime or self.clock >= GetUp.longestFall then
        self.results:set('fall', self.lowest < 0.5 and 'pass' or 'fail', 'A hit turns the ragdoll dynamic and the puppet falls', string.format('The hips came down to %.2f m in the fall.', self.lowest))
        self.lowest = nil
        self:getUp()
    end
end

-- The first update of a rise shows the puppet as the ragdoll lies, and the rise ends with the clip.
function GetUp:watchRise()
    if not self.rose then
        self.rose = true
        local body = self.ragdoll:body(self.ragdoll:findPart('Hips')).position
        local shown = (self.puppet.worldMatrix * self.animator:modelMatrix('Hips')):translation()
        local jump = (shown - body):length()
        self.results:set('blend', jump < GetUp.jumpTolerance and 'pass' or 'fail', 'The clip that gets up starts from how the ragdoll lies', string.format('The hips of the puppet stand %.1f mm from the hips of the ragdoll as the rise starts.', jump * 1000))
        return
    end
    if self.animator.finished then
        local standing = (self.puppet.worldMatrix * self.animator:modelMatrix('Hips')):translation().y
        self.results:set('rise', math.abs(standing - 0.95) < 0.02 and 'pass' or 'fail', 'The puppet gets up and marches again', string.format('The hips stand %.2f m high at the end of the clip.', standing))
        self:stand()
    end
end

return GetUp
