-- Bodies of every kind of shape fall onto a ramp and a floor, a kinematic paddle that its spin moves knocks them about, and the bodies that rest fall asleep and draw darker until something wakes them.
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')
local ui = require('haylen.ui')

local PhysicsView3D = require('categories.physics-3d.physics-view')

local BodiesShapes = haylen.class('BodiesShapes3D', PhysicsView3D)

BodiesShapes.code = [[
local crate = world:addBody({shape = physics3d.newBox({0.7, 0.7, 0.7}, {density = 600}),
    position = {-3, 6, 0}, restitution = 0.3})
-- A kinematic body moves by its velocity alone and pushes what it meets.
world:addBody({type = 'kinematic', shape = physics3d.newBox({3, 0.2, 1}),
    position = {4, 2, 0}, angularVelocity = {0, 0, 1.5}})]]

BodiesShapes.kinds = {
    {id = 'sphere', text = 'Sphere'},
    {id = 'box', text = 'Box'},
    {id = 'capsule', text = 'Capsule'},
    {id = 'cylinder', text = 'Cylinder'},
    {id = 'hull', text = 'Hull'},
    {id = 'compound', text = 'Compound'},
}

BodiesShapes.interval = 1.2
BodiesShapes.maxBodies = 30

function BodiesShapes:enter()
    self:frame{
        code = BodiesShapes.code,
        hint = 'A body of the next kind drops every moment. Drop the kind you pick with the button and change how much the new bodies bounce.',
        controls = {
            ui.segmentedControl{id = 'kind', items = BodiesShapes.kinds, selected = 'sphere', onChange = function(event) self.kind = event.value end},
            ui.button{id = 'drop', text = 'Drop a body', onClick = function() self:drop(self.kind) end},
            ui.label{text = 'Bounce of new bodies', font = 'caption', color = 'textMuted'},
            ui.slider{id = 'restitution', value = 0.2, min = 0, max = 0.9, step = 0.1, showValue = true, decimals = 1, onChange = function(event) self.restitution = event.value end},
        },
        focus = 'drop',
    }
    self.kind = 'sphere'
    self.restitution = 0.2
    self.shapes = {
        sphere = physics3d.newSphere(0.35),
        box = physics3d.newBox({0.7, 0.7, 0.7}, {density = 600}),
        capsule = physics3d.newCapsule(1, 0.25),
        cylinder = physics3d.newCylinder(0.7, 0.3),
        hull = physics3d.newConvexHull({{0, 0.5, 0}, {-0.45, -0.3, 0.3}, {0.45, -0.3, 0.3}, {0, -0.3, -0.45}}),
        compound = physics3d.newCompound({{shape = physics3d.newBox({1, 0.2, 0.3})}, {shape = physics3d.newSphere(0.25), position = {0.5, 0, 0}}}),
    }
    self.world = physics3d.newWorld({owner = self})
    self.statics = {
        self.world:addBody({type = 'static', shape = physics3d.newBox({20, 0.2, 4}), position = {0, -0.1, 0}}),
        self.world:addBody({type = 'static', shape = physics3d.newBox({5, 0.2, 4}), position = {-4, 2, 0}, rotation = m.fromAxisAngle({0, 0, 1}, math.rad(-20))}),
        self.world:addBody({type = 'static', shape = physics3d.newBox({0.2, 3, 4}), position = {-9.5, 1.5, 0}}),
        self.world:addBody({type = 'static', shape = physics3d.newBox({0.2, 3, 4}), position = {9.5, 1.5, 0}}),
    }
    self.paddle = self.world:addBody({type = 'kinematic', shape = physics3d.newBox({3, 0.2, 1}), position = {4, 2, 0}, angularVelocity = {0, 0, 1.5}})
    self:showAll(self.statics)
    self:show(self.paddle, {color = 'hot'})
    self:look({pitch = math.rad(20)})
    self.bodies = {}
    self.next = 0
    self.clock = 0
end

-- Drops a body of the kind above the ramp, and takes the oldest body out once the world holds the most this test keeps.
function BodiesShapes:drop(kind)
    if #self.bodies >= BodiesShapes.maxBodies then
        local oldest = table.remove(self.bodies, 1)
        self:forget(oldest)
        oldest:destroy()
    end
    local x = -5 + (#self.bodies % 5) * 0.4
    local body = self.world:addBody({shape = self.shapes[kind], position = {x, 6.5, 0}, restitution = self.restitution, angularVelocity = {0, 0, 0.5}})
    self.bodies[#self.bodies + 1] = body
    self:show(body, {shape = self.shapes[kind], color = BodiesShapes.paint})
end

function BodiesShapes:fixedUpdate(step)
    self.clock = self.clock + step
    if self.clock >= BodiesShapes.interval then
        self.clock = self.clock - BodiesShapes.interval
        self.next = self.next % #BodiesShapes.kinds + 1
        self:drop(BodiesShapes.kinds[self.next].id)
    end
    self.world:step(step)
end

function BodiesShapes:update(dt)
    BodiesShapes.super.update(self, dt)
    self:status(string.format('The world holds %d bodies, and %d of them are awake.', self.world.bodyCount, self.world.activeBodyCount))
end

-- A body that sleeps draws darker than one that moves.
function BodiesShapes.paint(body)
    return body.awake and 'body' or 'resting'
end

return BodiesShapes
