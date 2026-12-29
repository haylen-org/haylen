-- Bodies and shapes: bodies of every kind of shape drop from a point that the person drags through the air onto a ramp and a floor, a kinematic paddle knocks them about, and the bodies that rest fall asleep and draw darker until something wakes them. The person picks the shape, drops bodies, grabs and throws them, throws balls, and changes the bounce of every body, the spin of the paddle and whether bodies sleep. The code card shows the calls with the values on screen.
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local PhysicsView3D = require('categories.physics-3d.physics-view')
local Test = require('harness.test')

local BodiesShapes = haylen.class('BodiesShapes3D', PhysicsView3D)

BodiesShapes.kinds = {
    {id = 'sphere', text = 'Sphere'},
    {id = 'box', text = 'Box'},
    {id = 'capsule', text = 'Capsule'},
    {id = 'cylinder', text = 'Cylinder'},
    {id = 'hull', text = 'Hull'},
    {id = 'compound', text = 'Compound'},
}

-- The call that makes each kind of shape, which the code card shows.
BodiesShapes.calls = {
    sphere = 'physics3d.newSphere(0.35)',
    box = 'physics3d.newBox({0.7, 0.7, 0.7})',
    capsule = 'physics3d.newCapsule(1, 0.25)',
    cylinder = 'physics3d.newCylinder(0.7, 0.3)',
    hull = 'physics3d.newConvexHull(points)',
    compound = 'physics3d.newCompound(parts)',
}

-- The seconds between two bodies that drop by themselves, and the most bodies the world keeps before the oldest goes.
BodiesShapes.interval = 1.2
BodiesShapes.maxBodies = 30

-- A body that falls this far below the floor left the world and goes.
BodiesShapes.lowest = -20

function BodiesShapes:enter()
    self.kind = 'sphere'
    self.restitution = 0.2
    self.paddleSpeed = 1.5
    self.dropping = true
    self.dropPoint = m.vec3(-3.2, 3.4, 0)
    self.shapes = {
        sphere = physics3d.newSphere(0.35),
        box = physics3d.newBox({0.7, 0.7, 0.7}, {density = 600}),
        capsule = physics3d.newCapsule(1, 0.25),
        cylinder = physics3d.newCylinder(0.7, 0.3),
        hull = physics3d.newConvexHull({{0, 0.5, 0}, {-0.45, -0.3, 0.3}, {0.45, -0.3, 0.3}, {0, -0.3, -0.45}}),
        compound = physics3d.newCompound({{shape = physics3d.newBox({1, 0.2, 0.3})}, {shape = physics3d.newSphere(0.25), position = {0.5, 0, 0}}}),
    }

    local world = physics3d.world(scene.world(self))
    self.world = world
    self.floor = world:addBody({type = 'static', shape = physics3d.newBox({12, 0.2, 7}), position = {0, -0.1, 0}})
    self.statics = {
        world:addBody({type = 'static', shape = physics3d.newBox({3.6, 0.2, 3}), position = {-2.6, 1.3, 0}, rotation = m.fromAxisAngle({0, 0, 1}, math.rad(-20)), friction = 0.2, frictionCombine = 'minimum'}),
        world:addBody({type = 'static', shape = physics3d.newBox({0.2, 1.2, 7}), position = {-5.9, 0.6, 0}}),
        world:addBody({type = 'static', shape = physics3d.newBox({0.2, 1.2, 7}), position = {5.9, 0.6, 0}}),
        world:addBody({type = 'static', shape = physics3d.newBox({12, 0.5, 0.2}), position = {0, 0.25, -3.4}}),
        world:addBody({type = 'static', shape = physics3d.newBox({12, 0.5, 0.2}), position = {0, 0.25, 3.4}}),
    }
    self.paddle = world:addBody({type = 'kinematic', shape = physics3d.newBox({2.4, 0.2, 0.8}), position = {2.8, 1.4, 0}, angularVelocity = {0, 0, self.paddleSpeed}})
    self:show(self.floor, {color = 'ground'})
    self:showAll(self.statics)
    self:show(self.paddle, {color = 'accent'})
    self:reach(world)
    self.bodies = {}
    self.next = 0
    self.dropped = 0
    self.clock = 0
    self:look({yaw = math.rad(-30), pitch = math.rad(22), bounds = m.box3d({-6, 0, -3.5}, {6, 3.8, 3.5})})
    self:legend({{'body', 'Awake'}, {'resting', 'Asleep'}, {'accent', 'Kinematic'}})
    self:label({text = 'Static ramp', at = m.vec3(-2.6, 1.42, 0), around = m.box3d({-4.3, 0.6, -1.5}, {-0.9, 2, 1.5})})
    self:label({text = 'Kinematic paddle', at = m.vec3(2.8, 1.4, 0), around = m.box3d({1.6, 0.2, -0.4}, {4, 2.6, 0.4})})

    self:addHandle({id = 'drop', text = 'Drop', color = Test.warm, box = m.box3d({-5.4, 0.5, -2.9}, {5.4, 5, 2.9}), get = function() return self.dropPoint end, set = function(point) self.dropPoint = point end})
    self:frame({
        code = self:codeText(),
        hint = 'Bodies that rest fall asleep and draw darker, and a ball or a body that lands on them wakes them. Press a body and drag it, or hold the action button with the cross on it, to grab and throw it.',
        controls = {
            ui.formField{label = 'Shape', ui.stepper{id = 'kind', items = BodiesShapes.kinds, selected = self.kind, loop = true, onChange = function(event) self.kind = event.selected end}},
            ui.button{id = 'dropNow', text = 'Drop a body', onClick = function() self:dropBody(self.kind) end},
            ui.toggle{id = 'dropping', text = 'Drop every kind by itself', checked = self.dropping, onChange = function(event) self.dropping = event.checked end},
            ui.formField{label = 'Bounce', ui.slider{id = 'restitution', value = self.restitution, min = 0, max = 0.9, step = 0.1, showValue = true, decimals = 1, onChange = function(event) self:setBounce(event.value) end}},
            ui.formField{label = 'Spin of the paddle', ui.slider{id = 'paddle', value = self.paddleSpeed, min = -4, max = 4, step = 0.5, showValue = true, decimals = 1, onChange = function(event) self:setPaddleSpeed(event.value) end}},
            ui.toggle{id = 'sleep', text = 'Bodies fall asleep', checked = true, onChange = function(event) self.world.sleepEnabled = event.checked end},
        },
    })
end

-- Every body takes the new bounce at once, so the next landing shows it.
function BodiesShapes:setBounce(value)
    self.restitution = value
    for _, body in ipairs(self.bodies) do
        body.restitution = value
    end
end

function BodiesShapes:setPaddleSpeed(value)
    self.paddleSpeed = value
    self.paddle.angularVelocity = m.vec3(0, 0, value)
end

-- Drops a body of the kind at the drop point, a little off it by turns so bodies do not land on one spot, and takes the oldest body out once the world holds the most this test keeps.
function BodiesShapes:dropBody(kind)
    if #self.bodies >= BodiesShapes.maxBodies then
        self:remove(1)
    end
    local turn = self.dropped % 3 - 1
    self.dropped = self.dropped + 1
    local position = self.dropPoint + m.vec3(turn * 0.3, 0, turn * 0.2)
    local body = self.world:addBody({shape = self.shapes[kind], position = position, restitution = self.restitution, angularVelocity = {0.4, 0, 0.5}})
    self.bodies[#self.bodies + 1] = body
    self:show(body, {shape = self.shapes[kind], color = BodiesShapes.paint})
end

function BodiesShapes:remove(index)
    local body = table.remove(self.bodies, index)
    self:forget(body)
    body:remove()
end

function BodiesShapes:fixedUpdate(step)
    self.clock = self.clock + step
    if self.clock >= BodiesShapes.interval then
        self.clock = self.clock - BodiesShapes.interval
        if self.dropping then
            self.next = self.next % #BodiesShapes.kinds + 1
            self:dropBody(BodiesShapes.kinds[self.next].id)
        end
    end
    self.world:step(step)
    for index = #self.bodies, 1, -1 do
        if self.bodies[index].y < BodiesShapes.lowest then
            self:remove(index)
        end
    end
end

-- The card shows the call that drops the shape that the stepper picks where the drop point stands, with the bounce, the spin of the paddle and the sleep of the world on screen.
function BodiesShapes:codeText()
    local call = BodiesShapes.calls[self.kind]
    local at = self.dropPoint
    return table.concat({
        string.format('local body = world:addBody({shape = %s,', call),
        string.format('    position = m.vec3(%.2f, %.2f, %.2f), restitution = %.1f})', at.x, at.y, at.z, self.restitution),
        "local paddle = world:addBody({type = 'kinematic', shape = physics3d.newBox({2.4, 0.2, 0.8}),",
        string.format('    angularVelocity = m.vec3(0, 0, %.1f)})', self.paddleSpeed),
        string.format('world.sleepEnabled = %s', tostring(self.world.sleepEnabled)),
    }, '\n')
end

function BodiesShapes:update(dt)
    BodiesShapes.super.update(self, dt)
    self:setCode(self:codeText())
    local awake = 0
    for _, body in ipairs(self.bodies) do
        if body.awake then
            awake = awake + 1
        end
    end
    self:status(string.format('Bodies %d, awake %d, asleep %d.', #self.bodies, awake, #self.bodies - awake))
end

-- A body that sleeps draws darker than one that moves.
function BodiesShapes.paint(body)
    return body.awake and 'body' or 'resting'
end

return BodiesShapes
