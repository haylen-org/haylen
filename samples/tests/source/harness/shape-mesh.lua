-- The mesh that draws a collision shape of 3D physics as it collides, made from the geometry that the physics holds rather than from its collision triangles: smooth spheres and capsules, boxes whose edges round by the convex radius the box resolved to, cylinders turned with rounded rims, convex hulls as cut stones with flat facets, the children of compounds in place, and the triangles of meshes and heightfields. Every shape gets its mesh once.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')

local ShapeMesh = haylen.class('ShapeMesh')

-- The segments of round shapes, the rounding that a sharp edge still takes so it catches light, and the angles under which the faces of a hull and of a mesh share their normals.
ShapeMesh.roundSegments = 48
ShapeMesh.rimSegments = 4
ShapeMesh.bevel = 0.01
ShapeMesh.hullSmoothing = math.rad(20)
ShapeMesh.meshSmoothing = math.rad(30)

-- The meshes made so far, by shape, which the shapes keep alive.
ShapeMesh.meshes = setmetatable({}, {__mode = 'k'})

-- The mesh of the shape, made the first time a shape asks for it.
function ShapeMesh.of(shape)
    local mesh = ShapeMesh.meshes[shape]
    if not mesh then
        mesh = graphics3d.newMesh(ShapeMesh.data(shape))
        ShapeMesh.meshes[shape] = mesh
    end
    return mesh
end

-- The mesh data of the shape in the space of the shape.
function ShapeMesh.data(shape)
    local kind = shape.kind
    local geometry = shape:geometry()
    local primitives = graphics3d.primitives
    if kind == 'sphere' then
        return primitives.sphere({radius = geometry.radius, widthSegments = ShapeMesh.roundSegments, heightSegments = ShapeMesh.roundSegments / 2})
    elseif kind == 'box' then
        local size = geometry.size
        local radius = math.min(math.max(geometry.convexRadius, ShapeMesh.bevel), math.min(size.x, size.y, size.z) / 2)
        return primitives.roundedBox({size = size, radius = radius, segments = ShapeMesh.rimSegments})
    elseif kind == 'capsule' then
        return primitives.capsule({radius = geometry.radius, height = geometry.height, radialSegments = ShapeMesh.roundSegments, capSegments = ShapeMesh.roundSegments / 4})
    elseif kind == 'taperedCapsule' then
        return ShapeMesh.taperedCapsule(geometry)
    elseif kind == 'cylinder' then
        return ShapeMesh.turned(geometry.height, geometry.radius, geometry.radius, geometry.convexRadius)
    elseif kind == 'taperedCylinder' then
        return ShapeMesh.turned(geometry.height, geometry.bottomRadius, geometry.topRadius, geometry.convexRadius)
    elseif kind == 'staticCompound' or kind == 'mutableCompound' then
        return ShapeMesh.compound(geometry.children)
    elseif kind == 'scaled' then
        local scale = geometry.scale
        return graphics3d.meshTools.merge({ShapeMesh.data(geometry.shape)}, {m.compose({0, 0, 0}, nil, {scale.x, scale.y, scale.z})})
    elseif kind == 'offsetCenterOfMass' then
        return ShapeMesh.data(geometry.shape)
    end
    local data = graphics3d.newMeshData({positions = shape:triangles()})
    data:generateNormals(kind == 'convexHull' and ShapeMesh.hullSmoothing or ShapeMesh.meshSmoothing)
    return data
end

-- The children of a compound merged into one mesh, each where it lies in the space of the compound.
function ShapeMesh.compound(children)
    local datas, transforms = {}, {}
    for index, child in ipairs(children) do
        datas[index] = ShapeMesh.data(child.shape)
        transforms[index] = m.compose(child.position, child.rotation)
    end
    return graphics3d.meshTools.merge(datas, transforms)
end

-- Adds the points of a quarter of a circle around the center from one angle to another to the outline.
function ShapeMesh.arc(outline, center, radius, from, to)
    for step = 0, ShapeMesh.rimSegments do
        local angle = from + (to - from) * step / ShapeMesh.rimSegments
        outline[#outline + 1] = m.vec2(center.x + math.cos(angle) * radius, center.y + math.sin(angle) * radius)
    end
end

-- A cylinder or a tapered one turned around `y` from its outline, whose rims round by the convex radius, or by the small bevel of a sharp rim, so its edges catch light as a turned part does.
function ShapeMesh.turned(height, bottomRadius, topRadius, convexRadius)
    local half = height / 2
    local rim = math.min(math.max(convexRadius, ShapeMesh.bevel), half, math.min(bottomRadius, topRadius))
    local outline = {m.vec2(0, -half)}
    ShapeMesh.arc(outline, m.vec2(bottomRadius - rim, -half + rim), rim, -math.pi / 2, 0)
    ShapeMesh.arc(outline, m.vec2(topRadius - rim, half - rim), rim, 0, math.pi / 2)
    outline[#outline + 1] = m.vec2(0, half)
    return graphics3d.primitives.lathe(outline, {segments = ShapeMesh.roundSegments})
end

-- A capsule whose ends have different radii, turned around `y` from the outline of its two half spheres joined by their equators.
function ShapeMesh.taperedCapsule(geometry)
    local half = geometry.height / 2
    local bottom, top = geometry.bottomRadius, geometry.topRadius
    local outline = {}
    ShapeMesh.arc(outline, m.vec2(0, -half + bottom), bottom, -math.pi / 2, 0)
    ShapeMesh.arc(outline, m.vec2(0, half - top), top, 0, math.pi / 2)
    return graphics3d.primitives.lathe(outline, {segments = ShapeMesh.roundSegments, smoothingAngle = math.pi / 2})
end

return ShapeMesh
