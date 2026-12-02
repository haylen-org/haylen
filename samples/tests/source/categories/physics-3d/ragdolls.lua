-- Two figures of the same skeleton held at the hips, as a stand holds a puppet, and pushed by the same ball: on the left a limp ragdoll, which folds over the stand, on the right a ragdoll whose motors follow a standing pose by the strength of the slider, so it bends with the hit and finds its pose again. A figure of one leg free on the floor would topple whatever its motors hold, since motors turn its parts against each other and keep no balance.
local animation3d = require('haylen.animation3d')
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')
local ui = require('haylen.ui')

local PhysicsView3D = require('categories.physics-3d.physics-view')

local Ragdolls = haylen.class('Ragdolls3D', PhysicsView3D)

Ragdolls.code = [[
local ragdoll = world:addRagdoll({skeleton = skeleton, parts = parts, position = {0, 0, 0}})
ragdoll:driveToPose(pose)  -- The motors follow the pose of an animation.
ragdoll.motorStrength = 0.8  -- The strength goes from 0, limp, to 1.
world:addJoint('fixed', ragdoll:body(1), nil)  -- A stand holds the hips.
local position, rotation = ragdoll:readPose(fallen)  -- Where an animation gets up from.]]

Ragdolls.interval = 4

-- The time after a start at which every run checks that the driven figure stands and the limp one folded.
Ragdolls.checkTime = 1.5

-- The figures are small, so the halves stand close together.
Ragdolls.halfOffset = 2.5

function Ragdolls:enter()
    self:frame{
        code = Ragdolls.code,
        hint = 'Every four seconds a ball hits both figures at the chest and they start over. Lower the strength of the motors on the right to see the figure go limp.',
        controls = {
            ui.label{text = 'Strength of the motors', font = 'caption', color = 'textMuted'},
            ui.slider{id = 'strength', value = 1, min = 0, max = 1, step = 0.1, showValue = true, decimals = 1, onChange = function(event) self:setStrength(event.value) end},
        },
        focus = 'strength',
    }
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
    self.ballShape = physics3d.newSphere(0.15)
    self:build()
    self:look({yaw = math.rad(-30), pitch = math.rad(14)})
end

function Ragdolls:build()
    if self.halves then
        for _, half in ipairs(self.halves) do
            half.world:destroy()
        end
    end
    self:clear()
    self.halves = {}
    for index = 1, 2 do
        local world = physics3d.newWorld({owner = self})
        local floor = world:addBody({type = 'static', shape = physics3d.newBox({6, 0.2, 4}), position = {0, -0.1, 0}})
        local ragdoll = world:addRagdoll({skeleton = self.skeleton, parts = self.parts})
        world:addJoint('fixed', ragdoll:body(1), nil)
        if index == 2 then
            ragdoll:driveToPose(self.pose)
            ragdoll.motorStrength = self.strength
        end
        local ball = world:addBody({shape = self.ballShape, position = {-2.5, 1.5, 0}, linearVelocity = {8, 0, 0}, gravityScale = 0, mass = 6})
        local offset = (index - 1.5) * 2 * self.halfOffset
        self:show(floor, {offset = offset})
        self:show(ball, {shape = self.ballShape, offset = offset, color = 'hot'})
        for part = 1, ragdoll.partCount do
            self:show(ragdoll:body(part), {offset = offset})
        end
        self.halves[index] = {world = world, ragdoll = ragdoll, ball = ball}
    end
    self.clock = 0
    self.checked = false
end

function Ragdolls:setStrength(value)
    self.strength = value
    self.halves[2].ragdoll.motorStrength = value
end

function Ragdolls:fixedUpdate(step)
    self.clock = self.clock + step
    if self.clock >= Ragdolls.interval then
        self:build()
    end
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
    if self.clock >= Ragdolls.checkTime and not self.checked and self.strength == 1 then
        self.checked = true
        local limp, driven = left:body(3).y, right:body(3).y
        self:check('stands', driven > 1.5 and limp < driven - 0.1, 'The driven figure stands after the hit', string.format('Its head is %.2f m over the floor, and the head of the limp one %.2f m.', driven, limp))
    end
end

function Ragdolls:draw()
    self:compare('Limp', 'Motors that follow a pose', 2.35)
end

return Ragdolls
