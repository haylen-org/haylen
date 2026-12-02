-- The joints of 3D physics side by side: a windmill that a hinge motor spins, a piston that a slider motor drives to its targets, a chain of point joints, a weight on a soft distance spring, and a shelf on a fixed joint that breaks under a heavy ball.
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')
local ui = require('haylen.ui')

local PhysicsView3D = require('categories.physics-3d.physics-view')

local Joints = haylen.class('Joints3D', PhysicsView3D)

Joints.code = [[
local hinge = world:addJoint('hinge', mill, nil, {point = {-7, 4, 0}, axis = {0, 0, 1}})
hinge.motor = {state = 'velocity', targetVelocity = 2, maxTorque = 5000}
world:addJoint('fixed', shelf, nil, {breakForce = 4000})
world:on('jointBreak', function(joint, info) print(info.force) end)]]

Joints.pistonTargets = {-1, 1}
Joints.pistonPeriod = 2

function Joints:enter()
    self:frame{
        code = Joints.code,
        hint = 'The motor of the windmill follows the slider and the piston swaps its target every two seconds. Drop a ball on the shelf to break its joint, then build it again.',
        controls = {
            ui.label{text = 'Speed of the windmill in radians per second', font = 'caption', color = 'textMuted'},
            ui.slider{id = 'speed', value = 2, min = -6, max = 6, step = 0.5, showValue = true, decimals = 1, onChange = function(event) self:setSpeed(event.value) end},
            ui.button{id = 'drop', text = 'Drop a heavy ball', onClick = function() self:dropBall() end},
            ui.button{id = 'shelf', text = 'Build the shelf again', onClick = function() self:buildShelf() end},
        },
        focus = 'speed',
    }
    self.world = physics3d.newWorld({owner = self})
    local world = self.world
    self.statics = {world:addBody({type = 'static', shape = physics3d.newBox({30, 0.2, 4}), position = {0, -0.1, 0}})}
    self.moving = {}

    self.mill = world:addBody({shape = physics3d.newBox({3.2, 0.3, 0.3}), position = {-9, 4, 0}})
    self.hinge = world:addJoint('hinge', self.mill, nil, {point = {-9, 4, 0}, axis = {0, 0, 1}})
    self:setSpeed(2)

    self.pistonBase = world:addBody({type = 'static', shape = physics3d.newBox({0.4, 3, 1}), position = {-4.5, 1.5, 0}})
    self.statics[#self.statics + 1] = self.pistonBase
    self.piston = world:addBody({shape = physics3d.newBox({0.8, 0.6, 0.6}), position = {-4.5, 2, 0}, gravityScale = 0})
    self.slider = world:addJoint('slider', self.pistonBase, self.piston, {point = {-4.5, 2, 0}, axis = {0, 1, 0}, lower = -1.5, upper = 1.5})

    local anchor = world:addBody({type = 'static', shape = physics3d.newBox({0.4, 0.2, 0.4}), position = {-0.5, 6, 0}})
    self.statics[#self.statics + 1] = anchor
    local previous = anchor
    for link = 1, 6 do
        local body = world:addBody({shape = physics3d.newBox({0.5, 0.12, 0.12}), position = {-0.5 + link * 0.5 - 0.25, 6, 0}})
        world:addJoint('point', previous, body, {point = {-0.5 + (link - 1) * 0.5, 6, 0}})
        self.moving[#self.moving + 1] = body
        previous = body
    end

    local hook = world:addBody({type = 'static', shape = physics3d.newBox({0.4, 0.2, 0.4}), position = {4.5, 6, 0}})
    self.statics[#self.statics + 1] = hook
    self.weight = world:addBody({shape = physics3d.newSphere(0.4), position = {4.5, 2.5, 0}})
    self.spring = world:addJoint('distance', hook, self.weight, {point = {4.5, 6, 0}, secondPoint = {4.5, 2.5, 0}, lower = 2.5, upper = 3.5, limitSpring = {frequency = 1.5, damping = 0.1}})
    self.moving[#self.moving + 1] = self.weight

    self.shelfPost = world:addBody({type = 'static', shape = physics3d.newBox({0.3, 3, 1}), position = {8, 1.5, 0}})
    self.statics[#self.statics + 1] = self.shelfPost
    self.balls = {}
    self.broken = 0
    world:on('jointBreak', function()
        self.broken = self.broken + 1
    end, {owner = self})
    self:showAll(self.statics)
    self:show(self.mill, {color = 'hot'})
    self:show(self.piston, {color = 'good'})
    self:showAll(self.moving)
    self:buildShelf()
    self.clock = 0
    self:look({pitch = math.rad(16)})
end

function Joints:setSpeed(value)
    self.hinge.motor = {state = 'velocity', targetVelocity = value, maxTorque = 5000}
end

-- Makes the shelf again on the side of its post, glued by a fixed joint that a heavy enough load breaks.
function Joints:buildShelf()
    if self.shelf then
        self:forget(self.shelf)
        self.shelf:destroy()
    end
    self.shelf = self.world:addBody({shape = physics3d.newBox({2.4, 0.2, 1}), position = {9.35, 2.6, 0}})
    self:show(self.shelf, {color = 'soft'})
    self.world:addJoint('fixed', self.shelfPost, self.shelf, {breakForce = 4000})
end

function Joints:dropBall()
    if #self.balls >= 6 then
        local oldest = table.remove(self.balls, 1)
        self:forget(oldest)
        oldest:destroy()
    end
    self.ball = self.ball or physics3d.newSphere(0.35, {density = 8000})
    local ball = self.world:addBody({shape = self.ball, position = {9.8, 7, 0}})
    self.balls[#self.balls + 1] = ball
    self:show(ball, {shape = self.ball, color = 'bad'})
end

function Joints:fixedUpdate(step)
    self.clock = self.clock + step
    local target = Joints.pistonTargets[math.floor(self.clock / Joints.pistonPeriod) % 2 + 1]
    if target ~= self.target then
        self.target = target
        self.slider.motor = {state = 'position', targetPosition = target, maxForce = 20000}
    end
    self.world:step(step)
end

function Joints:update(dt)
    Joints.super.update(self, dt)
    self:status(string.format('The windmill stands at %.0f degrees, the piston at %.2f m, the spring is %.2f m long, and %d shelves broke.', math.deg(self.hinge.angle), self.slider.position, self.spring.length, self.broken))
end


return Joints
