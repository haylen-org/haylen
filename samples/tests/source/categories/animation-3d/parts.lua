-- The meshes, colors and placements that the tests of 3D animation and of 3D nodes share: a cylinder and a cone of unit size, a rod placed between two points, and the palette of the character of `buddy.glb`, so every toy of the two categories looks like one family.
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')

local parts = {}

-- The colors in sRGB.
parts.colors = {
    mint = {r = 0.36, g = 0.74, b = 0.66, a = 1},
    cream = {r = 0.99, g = 0.91, b = 0.76, a = 1},
    coral = {r = 0.96, g = 0.48, b = 0.38, a = 1},
    pink = {r = 0.98, g = 0.62, b = 0.64, a = 1},
    ink = {r = 0.13, g = 0.11, b = 0.16, a = 1},
    wood = {r = 0.55, g = 0.33, b = 0.22, a = 1},
    grass = {r = 0.46, g = 0.66, b = 0.36, a = 1},
    pond = {r = 0.32, g = 0.6, b = 0.82, a = 1},
    sun = {r = 1, g = 0.78, b = 0.3, a = 1},
    stone = {r = 0.62, g = 0.6, b = 0.58, a = 1},
    leaf = {r = 0.3, g = 0.58, b = 0.34, a = 1},
    lilac = {r = 0.72, g = 0.6, b = 0.95, a = 1},
}

-- A lit material of a color of the palette or of a color table, a little rough like painted wood.
function parts.material(color, options)
    local values = {baseColor = parts.colors[color] or color, roughness = 0.62}
    for key, value in pairs(options or {}) do
        values[key] = value
    end
    return graphics3d.newMaterial(values)
end

-- A cylinder of radius 0.5 and height 1 around the axis `y`, centered on the origin, with flat caps, so a scale makes it any rod or disc.
function parts.cylinder()
    local segments = 24
    local positions, normals, indices = {}, {}, {}
    for segment = 0, segments do
        local angle = math.pi * 2 * segment / segments
        local x, z = math.sin(angle), math.cos(angle)
        positions[#positions + 1] = m.vec3(x * 0.5, -0.5, z * 0.5)
        positions[#positions + 1] = m.vec3(x * 0.5, 0.5, z * 0.5)
        normals[#normals + 1] = m.vec3(x, 0, z)
        normals[#normals + 1] = m.vec3(x, 0, z)
    end
    for segment = 0, segments - 1 do
        local a = segment * 2 + 1
        for _, index in ipairs({a, a + 2, a + 3, a, a + 3, a + 1}) do
            indices[#indices + 1] = index
        end
    end

    -- Each cap is a fan around its middle that faces out along `y`.
    for _, side in ipairs({1, -1}) do
        local middle = #positions + 1
        positions[middle] = m.vec3(0, side * 0.5, 0)
        normals[middle] = m.vec3(0, side, 0)
        for segment = 0, segments do
            local angle = math.pi * 2 * segment / segments
            positions[#positions + 1] = m.vec3(math.sin(angle) * 0.5, side * 0.5, math.cos(angle) * 0.5)
            normals[#normals + 1] = m.vec3(0, side, 0)
        end
        for segment = 0, segments - 1 do
            local a, b = middle + 1 + segment, middle + 2 + segment
            local triangle = side > 0 and {middle, a, b} or {middle, b, a}
            for _, index in ipairs(triangle) do
                indices[#indices + 1] = index
            end
        end
    end
    return graphics3d.newMesh({positions = positions, normals = normals, indices = indices})
end

-- A cone of radius 0.5 and height 1 that points up the axis `y` from a base at the origin.
function parts.cone()
    local segments = 24
    local positions, indices = {m.vec3(0, 1, 0)}, {}
    for segment = 0, segments do
        local angle = math.pi * 2 * segment / segments
        positions[#positions + 1] = m.vec3(math.sin(angle) * 0.5, 0, math.cos(angle) * 0.5)
    end
    local base = #positions + 1
    positions[base] = m.vec3(0, 0, 0)
    for segment = 0, segments - 1 do
        for _, index in ipairs({1, segment + 2, segment + 3, base, segment + 3, segment + 2}) do
            indices[#indices + 1] = index
        end
    end
    return graphics3d.newMesh({positions = positions, indices = indices, generateNormals = math.rad(50)})
end

-- The matrix that stretches the unit cylinder into a rod of the radius from one point to another.
function parts.rod(from, to, radius)
    local along = to - from
    local length = along:length()
    if length < 1.0e-5 then
        return m.compose(from, nil, {radius * 2, 1.0e-4, radius * 2})
    end
    local turn = m.rotationBetween(m.vec3(0, 1, 0), along / length)
    return m.compose((from + to) * 0.5, turn, {radius * 2, length, radius * 2})
end

return parts
