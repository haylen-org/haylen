-- The meshes that the lit tests of the category share: a sphere, a floor and a box, each with the normals of its surface, whose triangles run counter-clockwise seen from outside.
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')

local shapes = {}

-- A sphere of the radius, made of rings from the top to the bottom.
function shapes.sphere(radius)
    local rings, segments = 16, 32
    local positions, normals, indices = {}, {}, {}
    for ring = 0, rings do
        local polar = math.pi * ring / rings
        for segment = 0, segments do
            local azimuth = math.pi * 2 * segment / segments
            local x, y, z = math.sin(polar) * math.sin(azimuth), math.cos(polar), math.sin(polar) * math.cos(azimuth)
            positions[#positions + 1] = m.vec3(x * radius, y * radius, z * radius)
            normals[#normals + 1] = m.vec3(x, y, z)
        end
    end
    for ring = 0, rings - 1 do
        for segment = 0, segments - 1 do
            local top = ring * (segments + 1) + segment + 1
            local bottom = top + segments + 1
            for _, index in ipairs({top, bottom, bottom + 1, top, bottom + 1, top + 1}) do
                indices[#indices + 1] = index
            end
        end
    end
    return graphics3d.newMesh({positions = positions, normals = normals, indices = indices})
end

-- A square floor of the size that faces up.
function shapes.floor(size)
    local half = size * 0.5
    local up = m.vec3(0, 1, 0)
    return graphics3d.newMesh({positions = {m.vec3(-half, 0, half), m.vec3(half, 0, half), m.vec3(half, 0, -half), m.vec3(-half, 0, -half)}, normals = {up, up, up, up}, indices = {1, 2, 3, 1, 3, 4}})
end

-- The six faces of a box, each with its normal axis and the two axes along it.
shapes.faces = {
    {normal = {1, 0, 0}, u = {0, 0, -1}, v = {0, 1, 0}},
    {normal = {-1, 0, 0}, u = {0, 0, 1}, v = {0, 1, 0}},
    {normal = {0, 1, 0}, u = {1, 0, 0}, v = {0, 0, -1}},
    {normal = {0, -1, 0}, u = {1, 0, 0}, v = {0, 0, 1}},
    {normal = {0, 0, 1}, u = {1, 0, 0}, v = {0, 1, 0}},
    {normal = {0, 0, -1}, u = {-1, 0, 0}, v = {0, 1, 0}},
}

-- A box of the size whose faces keep their own normals, so its edges stay sharp.
function shapes.box(size)
    local half = size * 0.5
    local positions, normals, indices = {}, {}, {}
    for _, face in ipairs(shapes.faces) do
        local n, u, v = face.normal, face.u, face.v
        local base = #positions
        for corner, sign in ipairs({{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}) do
            local su, sv = sign[1] * half, sign[2] * half
            positions[base + corner] = m.vec3(n[1] * half + u[1] * su + v[1] * sv, n[2] * half + u[2] * su + v[2] * sv, n[3] * half + u[3] * su + v[3] * sv)
            normals[base + corner] = m.vec3(n[1], n[2], n[3])
        end
        for _, index in ipairs({1, 2, 3, 1, 3, 4}) do
            indices[#indices + 1] = base + index
        end
    end
    return graphics3d.newMesh({positions = positions, normals = normals, indices = indices})
end

return shapes
