-- The chair in a render world: rounded boxes for the upholstery, two arms and four tapered legs in meters, standing on the ground at its origin with its front toward positive z. Every choice of a part has a material of its own, so a new fabric or finish is a swap of the materials of the parts it covers, and the arms hide when the person picks the chair without them. The showroom and the room of the person each hold one.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')

local Product = require('product')

local Chair = haylen.class('Chair')

-- The four legs, under the corners of the seat.
Chair.legCorners = {{-0.33, 0.3}, {0.33, 0.3}, {-0.33, -0.3}, {0.33, -0.3}}

-- Builds the chair in the render world `world` at the origin, in the choices that the person picked.
function Chair:init(world)
    self.world = world
    self.fabrics = Chair.materials(Product.part('fabric'))
    self.finishes = Chair.materials(Product.part('finish'))
    self.pieces = {}
    self.shown = true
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

-- A seat base on four legs, a seat cushion, a back that leans away with its cushion, and two arms.
function Chair:build()
    local primitives = graphics3d.primitives
    local base = primitives.roundedBox({size = m.vec3(0.82, 0.16, 0.78), radius = 0.05, segments = 6})
    local seat = primitives.roundedBox({size = m.vec3(0.6, 0.12, 0.62), radius = 0.055, segments = 6})
    local back = primitives.roundedBox({size = m.vec3(0.82, 0.48, 0.14), radius = 0.06, segments = 6})
    local cushion = primitives.roundedBox({size = m.vec3(0.58, 0.36, 0.13), radius = 0.055, segments = 6})
    self.upholstery = {
        self:add(graphics3d.newMesh(base), m.vec3(0, 0.28, 0)),
        self:add(graphics3d.newMesh(seat), m.vec3(0, 0.41, 0.06)),
        self:add(graphics3d.newMesh(back), m.vec3(0, 0.56, -0.33), Chair.lean(0.12)),
        self:add(graphics3d.newMesh(cushion), m.vec3(0, 0.62, -0.22), Chair.lean(0.2)),
    }

    local arm = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(0.11, 0.26, 0.74), radius = 0.045, segments = 6}))
    self.arms = {self:add(arm, m.vec3(-0.355, 0.47, 0)), self:add(arm, m.vec3(0.355, 0.47, 0))}

    local leg = graphics3d.newMesh(primitives.cylinder({topRadius = 0.024, bottomRadius = 0.014, height = 0.2, radialSegments = 24}))
    self.legs = {}
    for _, corner in ipairs(Chair.legCorners) do
        self.legs[#self.legs + 1] = self:add(leg, m.vec3(corner[1], 0.1, corner[2]))
    end
end

-- The turn of a part that leans back by the angle in radians, its top away from the front of the chair.
function Chair.lean(angle)
    return m.fromAxisAngle(m.vec3(1, 0, 0), -angle)
end

-- Adds a part of the chair at its place in the chair, with the fabric that `apply` replaces by the one the person picked.
function Chair:add(mesh, position, rotation)
    local placement = rotation and m.compose(position, rotation) or m.compose(position)
    local instance = self.world:add({mesh = mesh, materials = {self.fabrics[Product.defaults.fabric]}, transform = placement})
    self.pieces[#self.pieces + 1] = {instance = instance, placement = placement}
    return instance
end

-- Stands the chair where the matrix `transform` of the world puts its origin.
function Chair:moveTo(transform)
    for _, piece in ipairs(self.pieces) do
        piece.instance.transform = transform * piece.placement
    end
end

-- Gives the chair the materials of the choices that the person picked.
function Chair:apply()
    local fabric = self.fabrics[Product.selection.fabric]
    local finish = self.finishes[Product.selection.finish]
    local arms = Product.selection.arms
    for _, instance in ipairs(self.upholstery) do
        instance.visible = self.shown
        instance.materials = {fabric}
    end
    for _, instance in ipairs(self.legs) do
        instance.visible = self.shown
        instance.materials = {finish}
    end
    for _, instance in ipairs(self.arms) do
        instance.visible = self.shown and arms ~= 'none'
        instance.materials = {arms == 'matching' and finish or fabric}
    end
end

-- Shows or hides the whole chair, such as before the person placed it in their room.
function Chair:setShown(shown)
    self.shown = shown
    self:apply()
end

return Chair
