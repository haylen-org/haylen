-- Slabs that a heavy ball breaks when it lands on them: in the first pane each slab breaks into Voronoi cells made ahead of time, as stone breaks, and in the second into pieces cut by planes through the point where the ball struck. A fracture keeps at most a set number of pieces and removes each one after a few seconds.
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')

local PhysicsView3D = require('categories.physics-3d.physics-view')

local Fracture = haylen.class('Fracture3D', PhysicsView3D)

Fracture.panes = 2

Fracture.code = [[
local fracture = world:addFracture({maxPieces = 120, pieceLifetime = 3.5})
-- Pieces made ahead of time, such as those of "haylen app bake fracture".
fracture:addBody(slab, {energy = 400, pieces = physics3d.splitVoronoi(shape, 10)})
-- Or pieces cut through the point of the hit.
fracture:addBody(other, {energy = 400, cuts = 3})]]

-- A ball falls every few seconds, and the slab of its world comes back for the next one once the pieces of the last one lived their time, so a new slab never lands in old pieces.
Fracture.period = 5
Fracture.pieceLifetime = 3.5

function Fracture:enter()
    self:look({yaw = math.rad(-20), pitch = math.rad(25), bounds = m.box3d({-2.4, 0, -1.4}, {2.4, 2.4, 1.4})})
    self:title(1, 'Pieces made ahead of time')
    self:title(2, 'Pieces cut at the hit')
    self:frame{
        code = Fracture.code,
        hint = 'Every five seconds a heavy ball falls onto a slab on two posts. The status shows how many pieces each slab broke into.',
    }
    self.slabShape = physics3d.newBox({2.4, 0.3, 1.2})
    self.cells = physics3d.splitVoronoi(self.slabShape, 10, {seed = 7})
    self.heavyBall = physics3d.newSphere(0.35, {density = 8000})
    self.halves = {}
    for index = 1, 2 do
        local world = physics3d.world(self:nodesWorld(index))
        local floor = world:addBody({type = 'static', shape = physics3d.newBox({8, 0.2, 4}), position = {0, -0.1, 0}})
        self:show(floor, {pane = index, color = 'ground'})
        self:reach(world, {pane = index})
        for _, x in ipairs({-0.9, 0.9}) do
            local post = world:addBody({type = 'static', shape = physics3d.newBox({0.3, 1, 1}), position = {x, 0.5, 0}})
            self:show(post, {pane = index})
        end
        self.halves[index] = {world = world, fracture = world:addFracture({maxPieces = 120, pieceLifetime = Fracture.pieceLifetime}), pane = index, pieces = 0}
    end
    self.clock = Fracture.period
end

-- Lays a new slab on the posts and drops a ball over it, a little off its middle.
function Fracture:drop()
    for index, half in ipairs(self.halves) do
        if half.slab and half.slab.valid then
            self:forget(half.slab)
            half.slab:remove()
        end
        if half.falling and half.falling.valid then
            self:forget(half.falling)
            half.falling:remove()
        end
        half.slab = half.world:addBody({shape = self.slabShape, position = {0, 1.15, 0}})
        self:show(half.slab, {pane = half.pane})
        half.fracture:addBody(half.slab, index == 1 and {energy = 400, pieces = self.cells} or {energy = 400, cuts = 3})
        half.falling = half.world:addBody({shape = self.heavyBall, position = {0.3, 4.5, 0.1}})
        self:show(half.falling, {pane = half.pane, color = 'accent'})
    end
end

function Fracture:fixedUpdate(step)
    self.clock = self.clock + step
    if self.clock >= Fracture.period then
        self.clock = 0
        self:drop()
    end
    for _, half in ipairs(self.halves) do
        half.world:step(step)
        for _, broken in ipairs(half.fracture.breaks) do
            half.pieces = #broken.pieces
            self:showAll(broken.pieces, {pane = half.pane, color = 'good'})
            self:check('breaks ' .. half.pane, #broken.pieces >= 2, 'The slab breaks under the ball', string.format('It broke into %d pieces with %.0f joules.', #broken.pieces, broken.energy))
        end
    end
end

function Fracture:update(dt)
    Fracture.super.update(self, dt)
    self:status(string.format('Voronoi cells: %d pieces. Cut at the hit: %d pieces.', self.halves[1].pieces, self.halves[2].pieces))
end

return Fracture
