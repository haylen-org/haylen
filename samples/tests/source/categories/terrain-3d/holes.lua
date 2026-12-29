-- Holes and queries: a square of hills on the plinth where a tap cuts a hole through the terrain or closes it again, and a drone that the person drags over the hills, whose ray straight down meets the ground through a ray cast of the terrain, while a cone stands on the ground under it along the normal that the terrain gives there. Over a hole the ray falls through to the plinth, the cone turns red and stands upright, and the terrain answers no height and no normal. The code card shows the queries with the values under the drone.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local TerrainChunks = require('categories.terrain-3d.chunks')
local Test = require('harness.test')
local diorama = require('categories.terrain-3d.diorama')

local Holes = haylen.class('Holes', Stage3D)

Holes.yaw = math.rad(-25)
Holes.pitch = math.rad(34)

-- The height that the drone flies at and the box that it moves in.
Holes.droneHeight = 3
Holes.reach = m.box3d({-5.5, 3, -5.5}, {5.5, 3, 5.5})

-- The length of the cone that marks the ground under the drone, in meters.
Holes.coneLength = 0.5

Holes.tools = {{id = 'hole', text = 'Cut a hole'}, {id = 'fill', text = 'Close a hole'}}

Holes.code = [[
local hit = hills:raycast(m.ray3d(drone, m.vec3(0, -1, 0)))
local height = hills:heightAt(drone.x, drone.z)
local normal = hills:normalAt(drone.x, drone.z)
hills:applyBrush({kind = 'hole', center = point, radius = 0.8, strength = 1})]]

function Holes:enter()
    self:look({bounds = m.box3d({-6, 0, -6}, {6, Holes.droneHeight + 0.3, 6}), yaw = Holes.yaw, pitch = Holes.pitch})
    self:ground()
    local world = self:renderWorld()
    local grass = diorama.material()
    self.hills = diorama.newTerrain()
    self.chunks = TerrainChunks({world = world, source = self.hills, lodDistance = diorama.lodDistance, materials = function() return {grass} end})
    self.tool = 'hole'
    self.radius = 0.8
    self.dronePoint = m.vec3(1.5, Holes.droneHeight, 0.5)

    local primitives = graphics3d.primitives
    self.drone = world:add({mesh = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(0.6, 0.18, 0.6), radius = 0.06, segments = 3})), materials = {self:material('metal')}})
    self.beam = world:add({mesh = graphics3d.newMesh(primitives.cylinder({topRadius = 0.015, bottomRadius = 0.015, height = 1, radialSegments = 12})), materials = {self:material('accent', {emissive = 8})}, castsShadows = false})
    local cone = graphics3d.newMesh(primitives.cylinder({topRadius = 0, bottomRadius = 0.12, height = Holes.coneLength, radialSegments = 24}))
    self.found = self:material('good')
    self.missed = self:material('bad')
    self.cone = world:add({mesh = cone, materials = {self.found}})
    self.coneFound = true
    self.reading = self:label({text = '', at = self.dronePoint, size = 0.3})
    self:legend({{'good', 'Ground'}, {'bad', 'Hole'}})

    self:probe()
    self:addHandle({id = 'drone', text = 'Drone', color = Test.warm, box = Holes.reach, size = 0.4, get = function() return self.dronePoint end, set = function(point) self.dronePoint = point end})
    self:frame({
        hint = 'The cone leans with the slope under the drone. A hole drops every triangle that touches it from the queries and the meshes, so the ray falls through to the plinth, the cone turns red and the height and the normal are none, until a tap closes the hole again.',
        act = 'Cut or close a hole where the ray meets the ground',
        controls = {
            ui.formField{label = 'Tap', ui.stepper{id = 'tool', items = Holes.tools, selected = 'hole', onChange = function(event) self.tool = event.selected end}},
            ui.formField{label = 'Radius in meters', ui.slider{id = 'radius', min = 0.3, max = 2.5, step = 0.1, value = 0.8, showValue = true, onChange = function(event) self.radius = event.value end}},
        },
    })
end

-- A tap or the action button cuts a hole or closes one where the ray meets the ground, or the plinth through a hole.
function Holes:act(ray)
    local point = diorama.hit(self.hills, ray)
    if point then
        self.hills:applyBrush({kind = self.tool, center = point, radius = self.radius, strength = 1, falloff = 0})
    end
end

-- Asks the terrain what lies under the drone and places the beam, the cone and the label from the answers: the hit of the ray, and the height and the normal at the point of x and z, which are none over a hole.
function Holes:probe()
    local drone = self.dronePoint
    local hit = self.hills:raycast(m.ray3d(drone, m.vec3(0, -1, 0)))
    local height = self.hills:heightAt(drone.x, drone.z)
    local normal = self.hills:normalAt(drone.x, drone.z)
    local ground = hit and hit.point or m.vec3(drone.x, 0, drone.z)
    local up = normal or m.up()

    self.drone.transform = m.compose(drone)
    local length = drone.y - ground.y
    self.beam.transform = m.compose(m.vec3(drone.x, ground.y + length / 2, drone.z), nil, {1, length, 1})
    self.cone.transform = m.compose(ground + up * (Holes.coneLength / 2), m.rotationBetween(m.up(), up))
    if self.coneFound ~= (hit ~= nil) then
        self.coneFound = hit ~= nil
        self.cone.materials = {self.coneFound and self.found or self.missed}
    end

    local text
    if height then
        text = string.format('Height %.2f m\nSlope %.0f degrees', height, math.deg(math.acos(m.clamp(normal.y, -1, 1))))
    else
        text = 'Over a hole'
    end
    if text ~= self.readingText then
        self.readingText = text
        Stage3D.setLabel(self.reading, text)
    end
    Stage3D.moveLabel(self.reading, drone)
    self:showQueries(hit, height, normal)
end

-- The card shows the queries with what the terrain answered under the drone, and is written again only when an answer changes.
function Holes:showQueries(hit, height, normal)
    local drone = self.dronePoint
    local lines = {
        string.format('local hit = hills:raycast(m.ray3d(m.vec3(%.2f, %.2f, %.2f), m.vec3(0, -1, 0)))', drone.x, drone.y, drone.z),
        hit and string.format('-- hit.distance = %.2f', hit.distance) or '-- hit = nil',
        string.format('local height = hills:heightAt(%.2f, %.2f) -- %s', drone.x, drone.z, height and string.format('%.2f', height) or 'nil'),
        string.format('local normal = hills:normalAt(%.2f, %.2f) -- %s', drone.x, drone.z, normal and string.format('m.vec3(%.2f, %.2f, %.2f)', normal.x, normal.y, normal.z) or 'nil'),
        string.format("hills:applyBrush({kind = '%s', center = point, radius = %.1f, strength = 1})", self.tool, self.radius),
    }
    local source = table.concat(lines, '\n')
    if source ~= self.shownQueries then
        self.shownQueries = source
        self:setCode(source)
    end
end

function Holes:update(dt)
    Holes.super.update(self, dt)
    self.chunks:update(self:eye().position)
    self:probe()
    self:status(string.format('Holes %d samples, chunks %d, meshes built %d', self.hills.holeCount, self.chunks.count, self.chunks.built))
end

return Holes
