-- The aim of a step across the hall: an arc that falls from the hand that points, or a straight line from the eyes or a finger, drawn as a row of beads, with a ring where the person would stand. A place that no person could stand on, such as a wall or a plinth, shows no ring and takes nobody.
local collections = require('haylen.collections')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')

local Style = require('style')

local Teleport = haylen.class('Teleport')

-- The throw of a hand, and the speed that carries a straight aim through the whole hall within the time of its flight.
Teleport.speed = 7
Teleport.gravity = 9.81
Teleport.straightSpeed = 12
Teleport.segments = 32

Teleport.beadRadius = 0.011
Teleport.ring = {inner = 0.2, outer = 0.26, lift = 0.008}

-- The light of the beads and the ring, which the exposure of the views shows in the color of the accent.
Teleport.glow = 1.6

function Teleport:init(world, mesh)
    self.world = world
    self.mesh = mesh
    self.arc = navigation3d.newTeleportArc({speed = Teleport.speed, segments = Teleport.segments, maxSlope = 0.3, meshDistance = 0.35})
    local pine = m.color(Style.color.pine)
    local glow = graphics3d.newMaterial({baseColor = pine, emissiveColor = pine, emissiveStrength = Teleport.glow, roughness = 0.6})
    local bead = graphics3d.newMesh(graphics3d.primitives.sphere({radius = Teleport.beadRadius, widthSegments = 12, heightSegments = 8}))
    self.beads = world:add({mesh = bead, materials = {glow}, castsShadows = false, visible = false})
    local ring = Teleport.ring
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

-- Aims along the ray, bending down as a thrown ball does unless it is `straight`, and returns the place on the floor where the person would stand, or nil.
function Teleport:aim(ray, straight)
    self.arc.gravity = straight and 0 or Teleport.gravity
    self.arc.speed = straight and Teleport.straightSpeed or Teleport.speed
    self.arc:trace(ray, self.world, {navMesh = self.mesh})
    local landing = self.arc.landing
    self.landing = landing and m.vec3(landing.x, 0, landing.z)
    self:drawBeads(not straight)
    self:mark(self.landing)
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

-- Shows the ring at a place on the floor, or hides it for nil.
function Teleport:mark(place)
    self.marker.visible = place ~= nil
    if place then
        self.marker.transform = m.compose(place + m.vec3(0, Teleport.ring.lift, 0))
    end
end

function Teleport:hide()
    self.landing = nil
    self.beads.visible = false
    self:mark(nil)
end

return Teleport
