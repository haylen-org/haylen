-- The aim of a step across the terrace: an arc that falls from the hand that points, or a straight line from the eyes, drawn as a row of beads, with a ring where the person would stand. The arc lands only on the navigation mesh of the floor, never on the table.
local collections = require('haylen.collections')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')

local config = require('config')

local Teleport = haylen.class('Teleport')

-- The throw of a hand, short enough for the terrace, and the speed that carries a straight aim across the terrace within the time of its flight.
Teleport.speed = 3.1
Teleport.gravity = 9.81
Teleport.straightSpeed = 9
Teleport.segments = 28

Teleport.beadRadius = 0.009
Teleport.ring = {inner = 0.19, outer = 0.24, lift = 0.008}
Teleport.color = '#FFFFC93C'

-- The floor that a person walks on and the table that they walk around, in meters.
Teleport.floor = {radius = 2.62, table = 0.68}

function Teleport:init(world, mesh)
    self.world, self.mesh = world, mesh
    self.arc = navigation3d.newTeleportArc({speed = Teleport.speed, segments = Teleport.segments, maxSlope = 0.3, meshDistance = 0.3})
    local glow = graphics3d.newMaterial({baseColor = Teleport.color, emissiveColor = Teleport.color, emissiveStrength = 1, roughness = 0.6})
    local bead = graphics3d.newMesh(graphics3d.primitives.sphere({radius = Teleport.beadRadius, widthSegments = 12, heightSegments = 8}))
    local ring = Teleport.ring
    self.beads = world:add({mesh = bead, materials = {glow}, castsShadows = false, visible = false})
    self.marker = world:add({mesh = graphics3d.newMesh(graphics3d.primitives.ring({innerRadius = ring.inner, outerRadius = ring.outer, thetaSegments = 64})), materials = {glow}, castsShadows = false, visible = false})

    -- The matrices of the beads hold no turn and no scale, so only their places change.
    self.copies = collections.newFloatBuffer(16 * (Teleport.segments + 1))
    self.shown = collections.newFloatBuffer(Teleport.segments + 1)
    for copy = 0, Teleport.segments do
        for axis = 0, 3 do
            self.copies[copy * 16 + axis * 5 + 1] = 1
        end
    end
end

-- Bakes the floor of the terrace with the table in its middle, inside a task that waits for it.
function Teleport.bakeFloor(owner)
    local plan, floor = navigation3d.newSourceGeometry(), config.stand.floor
    plan:addCylinder({0, floor - 0.1, 0}, {0, floor, 0}, Teleport.floor.radius)
    plan:addCylinder({0, floor, 0}, {0, config.stand.table, 0}, Teleport.floor.table)
    return assert(navigation3d.buildNavMeshAsync(plan, {agentRadius = 0.2, agentHeight = 1.8, agentMaxClimb = 0.1, cellSize = 0.06, cellHeight = 0.05, regionMinArea = 1, owner = owner}):await())
end

-- Aims along the ray, bending down as a thrown ball does unless it is `straight`, and answers the place on the floor where the person would stand, or nil.
function Teleport:aim(ray, straight)
    self.arc.gravity = straight and 0 or Teleport.gravity
    self.arc.speed = straight and Teleport.straightSpeed or Teleport.speed
    self.arc:trace(ray, self.world, {navMesh = self.mesh})
    local landing = self.arc.landing
    self.landing = landing and m.vec3(landing.x, config.stand.floor, landing.z)
    self:drawBeads(not straight)
    self.marker.visible = self.landing ~= nil
    if self.landing then
        self.marker.transform = m.compose(self.landing + m.vec3(0, Teleport.ring.lift, 0))
    end
    return self.landing
end

-- A straight aim already shows the beam of its ray, so only the arc of a hand draws its beads.
function Teleport:drawBeads(shown)
    self.beads.visible = shown
    if not shown then
        return
    end
    local points = self.arc.points
    for copy = 0, Teleport.segments do
        local point = points[copy + 1]
        self.shown[copy + 1] = point and 1 or 0
        if point then
            local first = copy * 16
            self.copies[first + 13], self.copies[first + 14], self.copies[first + 15] = point.x, point.y, point.z
        end
    end
    self.world:setBatch(self.beads, self.copies, {visible = self.shown})
end

-- Walks from one place toward another, sliding along the rim of the terrace and around the table, and answers where the walk ends. A person who stands off the floor in their own room walks from there freely.
function Teleport:walk(from, to)
    local stop = self.mesh:moveAlongSurface(from, to)
    if not stop then
        return to
    end
    return m.vec3(stop.position.x, config.stand.floor, stop.position.z)
end

function Teleport:hide()
    self.landing = nil
    self.beads.visible = false
    self.marker.visible = false
end

return Teleport
