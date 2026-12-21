-- The joints of 3D physics side by side: a windmill that a hinge motor spins, a piston that a slider motor drives to its target, a chain of point joints, a weight on a soft distance spring, and a shelf on a fixed joint that breaks under a load. The person grabs any part and pulls it against its joint, throws balls at them, sets the speed of the windmill, the target of the piston, the stiffness of the spring and the strength of the shelf, drops a heavy ball on the shelf and builds it again. The code card shows the calls with the values on screen.
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local PhysicsView3D = require('categories.physics-3d.physics-view')

local Joints = haylen.class('Joints3D', PhysicsView3D)

-- The most heavy balls the world keeps before the oldest goes.
Joints.maxHeavyBalls = 6

function Joints:enter()
    self.speed = 2
    self.target = 1
    self.frequency = 1.5
    self.breakForce = 4000
    self.broken = 0
    self.lastForce = nil

    local world = physics3d.world(scene.world(self))
    self.world = world
    self:look({yaw = math.rad(-18), bounds = m.box3d({-8.4, 0, -0.8}, {7.6, 6.4, 0.8})})
    self.floor = world:addBody({type = 'static', shape = physics3d.newBox({17, 0.25, 4}), position = {0, -0.125, 0}})
    self.statics = {}
    self.links = {}

    self.mill = world:addBody({shape = physics3d.newBox({3.2, 0.3, 0.3}), position = {-6.6, 4, 0}})
    self.hinge = world:addJoint('hinge', self.mill, nil, {point = {-6.6, 4, 0}, axis = {0, 0, 1}})
    self.millPost = world:addBody({type = 'static', shape = physics3d.newBox({0.3, 4, 0.3}), position = {-6.6, 2, -0.4}})
    self.statics[#self.statics + 1] = self.millPost

    self.pistonBase = world:addBody({type = 'static', shape = physics3d.newBox({0.4, 3, 1}), position = {-3.3, 1.5, 0}})
    self.statics[#self.statics + 1] = self.pistonBase
    self.piston = world:addBody({shape = physics3d.newBox({0.8, 0.6, 0.6}), position = {-3.3, 2, 0}, gravityScale = 0})
    self.slider = world:addJoint('slider', self.pistonBase, self.piston, {point = {-3.3, 2, 0}, axis = {0, 1, 0}, lower = -1.5, upper = 1.5})

    local anchor = world:addBody({type = 'static', shape = physics3d.newBox({0.4, 0.2, 0.4}), position = {-1, 6, 0}})
    self.statics[#self.statics + 1] = anchor
    local previous = anchor
    for link = 1, 6 do
        local body = world:addBody({shape = physics3d.newBox({0.5, 0.18, 0.18}), position = {-1 + link * 0.5 - 0.25, 6, 0}})
        world:addJoint('point', previous, body, {point = {-1 + (link - 1) * 0.5, 6, 0}})
        self.links[#self.links + 1] = body
        previous = body
    end

    local hook = world:addBody({type = 'static', shape = physics3d.newBox({0.4, 0.2, 0.4}), position = {2.8, 6, 0}})
    self.statics[#self.statics + 1] = hook
    self.weight = world:addBody({shape = physics3d.newSphere(0.4), position = {2.8, 2.5, 0}})
    self.spring = world:addJoint('distance', hook, self.weight, {point = {2.8, 6, 0}, secondPoint = {2.8, 2.5, 0}, lower = 2.5, upper = 3.5, limitSpring = {frequency = self.frequency, damping = 0.1}})
    self.links[#self.links + 1] = self.weight
    self.springLine = self:showLine(m.vec3(2.8, 6, 0), self.weight.position, 'soft')

    self.shelfPost = world:addBody({type = 'static', shape = physics3d.newBox({0.3, 3, 1}), position = {5, 1.5, 0}})
    self.statics[#self.statics + 1] = self.shelfPost
    self.heavyBall = physics3d.newSphere(0.35, {density = 8000})
    self.heavyBalls = {}
    world:on('jointBreak', function(_, info)
        self.broken = self.broken + 1
        self.lastForce = info.force
    end, {owner = self})

    self:show(self.floor, {color = 'ground'})
    self:showAll(self.statics)
    self:show(self.mill, {color = 'accent'})
    self:show(self.piston, {color = 'body'})
    self:showAll(self.links)
    self:buildShelf()
    self:setSpeed(self.speed)
    self:setTarget(self.target)
    self:reach(world)
    self:label({text = 'Hinge motor', at = m.vec3(-6.6, 4, 0), around = m.box3d({-8.2, 2.4, -0.3}, {-5, 5.6, 0.3})})
    self:label({text = 'Slider motor', at = m.vec3(-3.3, 3, 0), around = m.box3d({-3.7, 0, -0.5}, {-2.9, 3.5, 0.5})})
    self:label({text = 'Chain of point joints', at = m.vec3(-1, 6, 0), around = m.box3d({-1.3, 2.8, -0.3}, {2, 6.1, 0.3})})
    self:label({text = 'Distance spring', at = m.vec3(2.8, 4.5, 0), around = m.box3d({2.3, 2, -0.4}, {3.3, 6.1, 0.4})})
    self:label({text = 'Fixed joint that breaks', at = m.vec3(5.15, 2.6, 0), around = m.box3d({4.85, 0, -0.5}, {7.55, 3, 0.5})})

    self:frame({
        code = self:codeText(),
        hint = 'Each joint keeps its two bodies together in its own way. Grab a part to pull it against its joint, or throw balls at the shelf until it breaks.',
        controls = {
            ui.formField{label = 'Speed of the windmill', ui.slider{id = 'speed', value = self.speed, min = -6, max = 6, step = 0.5, showValue = true, decimals = 1, onChange = function(event) self:setSpeed(event.value) end}},
            ui.formField{label = 'Target of the piston', ui.slider{id = 'target', value = self.target, min = -1.5, max = 1.5, step = 0.1, showValue = true, decimals = 1, onChange = function(event) self:setTarget(event.value) end}},
            ui.formField{label = 'Stiffness of the spring', ui.slider{id = 'frequency', value = self.frequency, min = 0.5, max = 6, step = 0.5, showValue = true, decimals = 1, onChange = function(event) self:setFrequency(event.value) end}},
            ui.formField{label = 'Strength of the shelf', ui.slider{id = 'breakForce', value = self.breakForce, min = 1000, max = 20000, step = 500, showValue = true, decimals = 0, onChange = function(event) self:setBreakForce(event.value) end}},
            ui.button{id = 'heavy', text = 'Drop a heavy ball', onClick = function() self:dropHeavyBall() end},
            ui.button{id = 'shelf', text = 'Build the shelf again', onClick = function() self:buildShelf() end},
        },
    })
end

function Joints:setSpeed(value)
    self.speed = value
    self.hinge.motor = {state = 'velocity', targetVelocity = value, maxTorque = 5000}
end

function Joints:setTarget(value)
    self.target = value
    self.slider.motor = {state = 'position', targetPosition = value, maxForce = 20000}
end

function Joints:setFrequency(value)
    self.frequency = value
    self.spring.limitSpring = {frequency = value, damping = 0.1}
end

function Joints:setBreakForce(value)
    self.breakForce = value
    if self.glue.valid then
        self.glue.breakForce = value
    end
end

-- Makes the shelf again on the side of its post, glued by a fixed joint that a heavy enough load breaks.
function Joints:buildShelf()
    if self.shelf then
        self:forget(self.shelf)
        self.shelf:destroy()
    end
    self.shelf = self.world:addBody({shape = physics3d.newBox({2.4, 0.2, 1}), position = {6.35, 2.6, 0}})
    self:show(self.shelf, {color = 'wood'})
    self.glue = self.world:addJoint('fixed', self.shelfPost, self.shelf, {breakForce = self.breakForce})
end

function Joints:dropHeavyBall()
    if #self.heavyBalls >= Joints.maxHeavyBalls then
        local oldest = table.remove(self.heavyBalls, 1)
        self:forget(oldest)
        oldest:destroy()
    end
    local ball = self.world:addBody({shape = self.heavyBall, position = {6.8, 7, 0}})
    self.heavyBalls[#self.heavyBalls + 1] = ball
    self:show(ball, {shape = self.heavyBall, color = 'metal'})
end

function Joints:fixedUpdate(step)
    self.world:step(step)
end

-- The card shows the motor of each joint, the spring and the strength of the shelf as they stand, and the force that broke the shelf last.
function Joints:codeText()
    local lines = {
        string.format("hinge.motor = {state = 'velocity', targetVelocity = %.1f, maxTorque = 5000}", self.speed),
        string.format("slider.motor = {state = 'position', targetPosition = %.1f, maxForce = 20000}", self.target),
        string.format('spring.limitSpring = {frequency = %.1f, damping = 0.1}', self.frequency),
        string.format("local glue = world:addJoint('fixed', post, shelf, {breakForce = %d})", self.breakForce),
    }
    if self.lastForce then
        lines[5] = string.format("world:on('jointBreak', function(joint, info) print(info.force) end)  -- Broke at %.0f N.", self.lastForce)
    else
        lines[5] = "world:on('jointBreak', function(joint, info) print(info.force) end)"
    end
    return table.concat(lines, '\n')
end

function Joints:update(dt)
    Joints.super.update(self, dt)
    self:placeRod(self.springLine, m.vec3(2.8, 6, 0), self.weight.position, PhysicsView3D.lineRadius)
    self:setCode(self:codeText())
    local shelf = self.glue.valid and 'holds' or 'broke'
    self:status(string.format('Windmill %.0f degrees, piston %.2f m, spring %.2f m, shelf %s, breaks %d.', math.deg(self.hinge.angle), self.slider.position, self.spring.length, shelf, self.broken))
end

return Joints
