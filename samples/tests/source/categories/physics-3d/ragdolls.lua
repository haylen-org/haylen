-- Two figures of the same skeleton held at the hips, as a stand holds a puppet, and pushed by the same ball at the start: in the first pane a limp ragdoll, which folds over the stand, in the second a ragdoll whose motors follow a pose by the strength of the slider, so it bends with a hit and finds its pose again. The person picks the pose, sets the strength, takes the stands away so both figures fall, hits both again, grabs a limb and pulls it, and throws balls. A figure of one leg free on the floor topples whatever its motors hold, since motors turn its parts against each other and keep no balance.
local animation3d = require('haylen.animation3d')
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')
local ui = require('haylen.ui')

local PhysicsView3D = require('categories.physics-3d.physics-view')

local Ragdolls = haylen.class('Ragdolls3D', PhysicsView3D)

-- The stand that holds the hips of each figure while the stands hold: a pole behind the figure and an arm to its hips, in meters.
Ragdolls.pole = physics3d.newBox({0.08, 0.95, 0.08})
Ragdolls.arm = physics3d.newBox({0.08, 0.08, 0.3})

Ragdolls.panes = 2

-- The time after a start at which a run that the person left alone checks that the driven figure stands and the limp one folded.
Ragdolls.checkTime = 1.5

Ragdolls.poses = {{id = 'stand', text = 'Stand'}, {id = 'wave', text = 'Wave'}, {id = 'bow', text = 'Bow'}, {id = 'kick', text = 'Kick'}}

-- The bones that each pose turns, with the angle in degrees around the axis that faces the camera that each one takes in place of its rest rotation.
Ragdolls.turns = {
    stand = {},
    wave = {arm = 60},
    bow = {spine = 28, head = 28},
    kick = {thigh = 120},
}

function Ragdolls:enter()
    self.skeleton = animation3d.newSkeleton({
        {name = 'pelvis', position = {0, 0.95, 0}},
        {name = 'spine', parent = 1, position = {0, 0.2, 0}},
        {name = 'head', parent = 2, position = {0, 0.5, 0}},
        {name = 'thigh', parent = 1, position = {0, -0.05, 0}, rotation = {0, 0, 1, 0}},
        {name = 'shin', parent = 4, position = {0, 0.45, 0}},
        {name = 'arm', parent = 2, position = {0, 0.45, 0}, rotation = {0, 0, 0.9238795, 0.3826834}},
    })
    self.pose = animation3d.newPose(self.skeleton)
    self.fallen = animation3d.newPose(self.skeleton)
    local limb = physics3d.newCapsule(0.4, 0.07)
    self.parts = {
        {bone = 'pelvis', shape = physics3d.newBox({0.3, 0.2, 0.2}), position = {0, 0.05, 0}},
        {bone = 'spine', shape = physics3d.newBox({0.34, 0.45, 0.2}), position = {0, 0.22, 0}, swingLimit = 0.6},
        {bone = 'head', shape = physics3d.newSphere(0.12), position = {0, 0.12, 0}, swingLimit = 0.7},
        {bone = 'thigh', shape = limb, position = {0, 0.22, 0}, swingLimit = 1.2},
        {bone = 'shin', shape = limb, position = {0, 0.22, 0}, swingLimit = 1.2},
        {bone = 'arm', shape = limb, position = {0, 0.22, 0}, swingLimit = 1.4},
    }
    self.strength = 1
    self.posed = 'stand'
    self.standing = true
    self.ballShape = physics3d.newSphere(0.15)
    self:build()
    self:look({yaw = math.rad(-30), pitch = math.rad(15), bounds = m.box3d({-1.1, 0, -0.6}, {1.1, 2, 0.6})})
    self:title(1, 'Limp')
    self:title(2, 'Motors that follow a pose')
    self:frame{
        code = self:source(),
        hint = 'A ball hits both figures at the chest at the start. Pick a pose for the figure on the right, lower the strength of its motors to see it go limp, and take the stands away to see both fall. Press and drag a limb, or hold the action button over it, to grab and pull it.',
        controls = {
            ui.formField{label = 'Pose', ui.stepper{id = 'pose', items = Ragdolls.poses, selected = self.posed, loop = true, onChange = function(event) self:setPose(event.selected) end}},
            ui.formField{label = 'Strength of the motors', ui.slider{id = 'strength', min = 0, max = 1, step = 0.1, value = self.strength, showValue = true, decimals = 1, onChange = function(event) self:setStrength(event.value) end}},
            ui.toggle{id = 'stands', text = 'Stands hold the hips', checked = self.standing, onChange = function(event) self:setStanding(event.checked) end},
            ui.button{id = 'hit', text = 'Hit both', onClick = function() self:hit() end},
            ui.button{id = 'build', text = 'Start over', onClick = function() self:build() end},
        },
    }
end

-- Builds both figures again on their stands and hits them with a ball.
function Ragdolls:build()
    for _, half in ipairs(self.halves or {}) do
        half.world:destroy()
    end
    self:clear()
    self.halves = {}
    self:writePose()
    for index = 1, 2 do
        local world = physics3d.world(self:nodesWorld(index))
        local floor = world:addBody({type = 'static', shape = physics3d.newBox({6, 0.2, 4}), position = {0, -0.1, 0}})
        local ragdoll = world:addRagdoll({skeleton = self.skeleton, parts = self.parts})
        local stand = world:addJoint('fixed', ragdoll:body(1), nil)
        stand.enabled = self.standing
        if index == 2 then
            ragdoll:driveToPose(self.pose)
            ragdoll.motorStrength = self.strength
        end
        self:show(floor, {pane = index, color = 'ground'})
        for part = 1, ragdoll.partCount do
            self:show(ragdoll:body(part), {pane = index})
        end
        local pole = self:showPart(function() return m.vec3(0, 0.475, -0.3), m.quat() end, {shape = Ragdolls.pole, pane = index, color = 'metal'})
        local arm = self:showPart(function() return m.vec3(0, 0.95, -0.15), m.quat() end, {shape = Ragdolls.arm, pane = index, color = 'metal'})
        self:reach(world, {pane = index})
        self.halves[index] = {world = world, ragdoll = ragdoll, stand = stand, standParts = {pole, arm}, pane = index}
        self:showStand(self.halves[index])
    end
    self:hit()
    self.clock = 0
    self.checked = false
end

-- Throws a heavy ball without gravity at the chest of each figure from the left, in place of the ball of the last hit.
function Ragdolls:hit()
    for _, half in ipairs(self.halves) do
        if half.ball then
            self:forget(half.ball)
            half.ball:remove()
        end
        half.ball = half.world:addBody({shape = self.ballShape, position = {-2.5, 1.5, 0}, linearVelocity = {8, 0, 0}, gravityScale = 0, mass = 6})
        self:show(half.ball, {shape = self.ballShape, pane = half.pane, color = 'accent'})
    end
end

-- Writes the pose of the control into the pose that the motors follow: the rest pose with the turns of the pose.
function Ragdolls:writePose()
    self.pose:setRest()
    for bone, degrees in pairs(Ragdolls.turns[self.posed]) do
        local rest = self.pose:transform(bone)
        self.pose:setTransform(bone, m.transform3d(rest.position, m.fromAxisAngle({0, 0, 1}, math.rad(degrees))))
    end
end

function Ragdolls:setPose(id)
    self.posed = id
    self:writePose()
    local ragdoll = self.halves[2].ragdoll
    ragdoll:driveToPose(self.pose)
    ragdoll:body(1).awake = true
    self:changed()
end

function Ragdolls:setStrength(value)
    self.strength = value
    self.halves[2].ragdoll.motorStrength = value
    self.halves[2].ragdoll:body(1).awake = true
    self:changed()
end

-- Without the stands, both figures fall to the floor.
function Ragdolls:setStanding(value)
    self.standing = value
    for _, half in ipairs(self.halves) do
        half.stand.enabled = value
        half.ragdoll:body(1).awake = true
        self:showStand(half)
    end
    self:changed()
end

-- The stand of a figure shows while it holds the hips.
function Ragdolls:showStand(half)
    for _, part in ipairs(half.standParts) do
        part.instance.visible = self.standing
    end
end

function Ragdolls:changed()
    self.tuned = true
    self:setCode(self:source())
end

-- The calls of the figure on the right with the values of the controls.
function Ragdolls:source()
    local lines = {
        'local ragdoll = world:addRagdoll({skeleton = skeleton, parts = parts})',
        "local stand = world:addJoint('fixed', ragdoll:body(1), nil)",
        string.format('stand.enabled = %s', tostring(self.standing)),
    }
    if self.posed == 'stand' then
        lines[#lines + 1] = 'pose:setRest()'
    end
    local bones = {}
    for bone in pairs(Ragdolls.turns[self.posed]) do
        bones[#bones + 1] = bone
    end
    table.sort(bones)
    for _, bone in ipairs(bones) do
        local position = self.pose:transform(bone).position
        lines[#lines + 1] = string.format("pose:setTransform('%s', m.transform3d({%g, %g, %g}, m.fromAxisAngle({0, 0, 1}, math.rad(%d))))", bone, position.x, position.y, position.z, Ragdolls.turns[self.posed][bone])
    end
    lines[#lines + 1] = 'ragdoll:driveToPose(pose)'
    lines[#lines + 1] = string.format('ragdoll.motorStrength = %.1f', self.strength)
    return table.concat(lines, '\n')
end

function Ragdolls:fixedUpdate(step)
    self.clock = self.clock + step
    for _, half in ipairs(self.halves) do
        half.world:step(step)
    end
end

-- The height of the head over the floor tells how well a figure stands.
function Ragdolls:update(dt)
    Ragdolls.super.update(self, dt)
    local left, right = self.halves[1].ragdoll, self.halves[2].ragdoll
    local position = right:readPose(self.fallen)
    self:status(string.format('The head of the limp figure is %.2f m over the floor, the head of the driven one %.2f m. The driven figure stands %.2f m from where it started.', left:body(3).y, right:body(3).y, math.abs(position.x)))
    if self.clock >= Ragdolls.checkTime and not self.checked and not self.tuned and not self.touched then
        self.checked = true
        local limp, driven = left:body(3).y, right:body(3).y
        self:check('stands', driven > 1.5 and limp < driven - 0.1, 'The driven figure stands after the hit', string.format('Its head is %.2f m over the floor, and the head of the limp one %.2f m.', driven, limp))
    end
end

return Ragdolls
