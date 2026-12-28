-- What shows where a hand acts: the ring on the land and the seed that a hand carries. Each hand has one.
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')

local Marker = haylen.class('Marker')

-- The thickness of the ring as a share of its radius, its cells around and how far it floats over the ground.
Marker.width = 0.09
Marker.cells = 72
Marker.float = 0.0022

-- The colors of the ring by what the hand would do.
Marker.colors = {raise = '#F0FFF3C4', lower = '#F0FFD0A8', pull = '#F0FFF3C4', rain = '#F0BFE6FF', plant = '#F0D6FFA8', time = '#F0FFE08A'}

function Marker:init(world, heightField)
    self.material = graphics3d.newMaterial({shader = assets.shader('shaders/ring.shader'), model = 'unlit', alphaMode = 'blend', doubleSided = true})
    self.material:set('ground_field', heightField)
    self.material:set('ring_float', {Marker.float, 0, 0, 0})
    self.ring = world:add({mesh = Marker.mesh(), materials = {self.material}, castsShadows = false, visible = false, culled = false})
    self.seed = world:add({mesh = assets.load('models/seed.glb').meshes[1], materials = {graphics3d.newMaterial({roughness = 0.7})}, visible = false})
end

-- A flat band of the radius 1, whose first texture coordinate runs around it.
function Marker.mesh()
    local mesh = {positions = {}, normals = {}, uv0 = {}, indices = {}}
    for cell = 0, Marker.cells do
        local angle = 2 * math.pi * cell / Marker.cells
        for side = 0, 1 do
            local reach = 1 - side * Marker.width
            local place = #mesh.positions + 1
            mesh.positions[place] = m.vec3(math.cos(angle) * reach, 0, math.sin(angle) * reach)
            mesh.normals[place] = m.up()
            mesh.uv0[place] = m.vec2(cell / Marker.cells, side)
        end
        if cell > 0 then
            local last = #mesh.positions
            for _, corner in ipairs({last - 3, last - 2, last, last - 3, last, last - 1}) do
                mesh.indices[#mesh.indices + 1] = corner
            end
        end
    end
    return graphics3d.newMesh(mesh)
end

-- Shows the ring around a point of the land for a tool, or hides it for nil.
function Marker:showRing(point, tool, radius)
    self.ring.visible = point ~= nil
    if point then
        local color = m.color(Marker.colors[tool]):linear()
        self.material:set('ring_place', {point.x, 0, point.z, radius})
        self.material:set('ring_color', {color.r, color.g, color.b, color.a})
    end
end

-- Shows a seed in the hand at a point, or hides it for nil.
function Marker:showSeed(point)
    self.seed.visible = point ~= nil
    if point then
        self.seed.transform = m.compose(point - m.vec3(0, 0.006, 0))
    end
end

function Marker:hide()
    self:showRing(nil)
    self:showSeed(nil)
end

return Marker
