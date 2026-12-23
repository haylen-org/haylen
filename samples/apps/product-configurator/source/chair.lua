-- The chair as a tree of 3D nodes: rounded boxes for the upholstery, two arms and four tapered legs in meters, standing on the ground at its origin with its front toward positive z. Every choice of a part has a material of its own, so a new fabric or finish is a swap of the materials of the parts it covers, and the arms leave the tree when the person picks the chair without them, so a file of the chair holds only what the person ordered. The showroom and the room of the person each hold one.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')

local Product = require('product')

local Chair = haylen.class('Chair')

-- The four legs, under the corners of the seat.
Chair.legCorners = {{-0.33, 0.3}, {0.33, 0.3}, {-0.33, -0.3}, {0.33, -0.3}}

-- Builds the chair at the origin of the `world`, in the choices that the person picked. Its node `root` holds every part.
function Chair:init(world)
    self.root = nodes3d.tree(world):add({name = Product.name})
    self.fabrics = Chair.materials(Product.part('fabric'))
    self.finishes = Chair.materials(Product.part('finish'))
    self:build()
    self:apply()
end

-- One material for each choice of a part, by the id of the choice.
function Chair.materials(part)
    local materials = {}
    for _, choice in ipairs(part.choices) do
        materials[choice.id] = graphics3d.newMaterial({baseColor = m.color(choice.color), roughness = choice.roughness, metallic = choice.metallic or 0})
    end
    return materials
end

-- A mesh that keeps its data in memory, which the export of the chair writes into its file.
function Chair.mesh(data)
    return graphics3d.newMesh(data, {keepData = true})
end

-- A seat base on four legs, a seat cushion and a back that leans away with its cushion, and the mesh of the arms.
function Chair:build()
    local primitives = graphics3d.primitives
    local base = primitives.roundedBox({size = m.vec3(0.82, 0.16, 0.78), radius = 0.05, segments = 6})
    local seat = primitives.roundedBox({size = m.vec3(0.6, 0.12, 0.62), radius = 0.055, segments = 6})
    local back = primitives.roundedBox({size = m.vec3(0.82, 0.48, 0.14), radius = 0.06, segments = 6})
    local cushion = primitives.roundedBox({size = m.vec3(0.58, 0.36, 0.13), radius = 0.055, segments = 6})
    self.upholstery = {
        self:add('Seat base', Chair.mesh(base), m.vec3(0, 0.28, 0)),
        self:add('Seat cushion', Chair.mesh(seat), m.vec3(0, 0.41, 0.06)),
        self:add('Back', Chair.mesh(back), m.vec3(0, 0.56, -0.33), Chair.lean(0.12)),
        self:add('Back cushion', Chair.mesh(cushion), m.vec3(0, 0.62, -0.22), Chair.lean(0.2)),
    }

    self.armMesh = Chair.mesh(primitives.roundedBox({size = m.vec3(0.11, 0.26, 0.74), radius = 0.045, segments = 6}))
    self.arms = {}

    local leg = Chair.mesh(primitives.cylinder({topRadius = 0.024, bottomRadius = 0.014, height = 0.2, radialSegments = 24}))
    self.legs = {}
    for index, corner in ipairs(Chair.legCorners) do
        self.legs[index] = self:add('Leg ' .. index, leg, m.vec3(corner[1], 0.1, corner[2]))
    end
end

-- The turn of a part that leans back by the angle in radians, its top away from the front of the chair.
function Chair.lean(angle)
    return m.fromAxisAngle(m.vec3(1, 0, 0), -angle)
end

-- Adds a part of the chair under its root, which shows once `cover` gives it a material.
function Chair:add(name, mesh, position, rotation)
    local node = self.root:add({name = name, position = position, rotation = rotation})
    return {node = node, component = node:addComponent('mesh3d'), mesh = mesh}
end

-- Gives every part of the list the material.
function Chair.cover(parts, material)
    for _, part in ipairs(parts) do
        graphics3d.setMesh(part.component, part.mesh, {material})
    end
end

-- Puts the arms on the chair or takes them away.
function Chair:setArmed(armed)
    if armed == (#self.arms > 0) then
        return
    end
    if armed then
        self.arms = {self:add('Left arm', self.armMesh, m.vec3(-0.355, 0.47, 0)), self:add('Right arm', self.armMesh, m.vec3(0.355, 0.47, 0))}
        return
    end
    for _, arm in ipairs(self.arms) do
        arm.node:destroy()
    end
    self.arms = {}
end

-- Stands the chair at the `position` of the world, turned by the `rotation`.
function Chair:moveTo(position, rotation)
    self.root.position = position
    self.root.rotation = rotation
end

-- Gives the chair the arms and the materials of the choices that the person picked.
function Chair:apply()
    local fabric = self.fabrics[Product.selection.fabric]
    local finish = self.finishes[Product.selection.finish]
    local arms = Product.selection.arms
    self:setArmed(arms ~= 'none')
    Chair.cover(self.upholstery, fabric)
    Chair.cover(self.legs, finish)
    Chair.cover(self.arms, arms == 'matching' and finish or fabric)
end

-- Shows or hides the whole chair, such as before the person placed it in their room.
function Chair:setShown(shown)
    self.root.visible = shown
end

return Chair
