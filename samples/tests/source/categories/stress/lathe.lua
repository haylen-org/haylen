-- The meshes of revolution of the 3D stress tests, such as spinning tops, trees, balloons and the limbs of the walkers: profiles of rings turned around the vertical axis and shaded flat, so every face shows, in the chunky style of the toys of the samples. A mesh holds its levels of detail in one set of buffers, the same profiles turned with fewer segments and rings, and the 3D renderer picks the level by the share of the view that an instance covers.
local collections = require('haylen.collections')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')

local Lathe = haylen.class('Lathe')

-- Makes a mesh of the parts of `shape`, each a table with `profile`, a list of rings `{radius, height, color}` from the top down, or a function of the count of rings of a level that returns one, and the optional `center`, the point of the vertical axis it turns around. Every ring colors the faces between it and the ring below it, with a linear color `{r, g, b}`. The list `levels` names the `segments` of each level and the `rings` that a profile function takes, and every level after the first its `screenSize`, the share of the height of the view below which it draws.
function Lathe.mesh(shape, levels, label)
    local mesh = {positions = {}, normals = {}, colors = {}, indices = {}}
    local ranges = {}
    for _, level in ipairs(levels) do
        local first = #mesh.indices
        for _, part in ipairs(shape) do
            local profile = part.profile
            if type(profile) == 'function' then
                profile = profile(level.rings)
            end
            Lathe.turn(mesh, profile, level.segments, part.center)
        end
        ranges[#ranges + 1] = {firstIndex = first + 1, indexCount = #mesh.indices - first, material = 1}
    end

    local lods = {}
    for index = 2, #levels do
        lods[#lods + 1] = {screenSize = levels[index].screenSize, submeshes = {ranges[index]}}
    end
    return graphics3d.newMesh({
        positions = Lathe.buffer(mesh.positions),
        normals = Lathe.buffer(mesh.normals),
        colors = Lathe.buffer(mesh.colors),
        indices = mesh.indices,
        submeshes = {ranges[1]},
        lods = #lods > 0 and lods or nil,
        label = label,
    })
end

function Lathe.buffer(values)
    local buffer = collections.newFloatBuffer(#values)
    buffer:set(1, values)
    return buffer
end

-- The point of a ring at the angle around the axis, as the spheres of the category turn theirs, so the faces run counter-clockwise seen from outside.
function Lathe.point(ring, angle, center)
    return ring[1] * math.sin(angle) + center[1], ring[2] + center[2], ring[1] * math.cos(angle) + center[3]
end

-- Adds the faces between every two rings of the profile, turned in `segments` around the axis through `center`. A ring of radius 0 closes the shape there with a fan.
function Lathe.turn(mesh, profile, segments, center)
    center = center or {0, 0, 0}
    for ring = 1, #profile - 1 do
        local upper, lower = profile[ring], profile[ring + 1]
        for segment = 0, segments - 1 do
            local from, to = math.pi * 2 * segment / segments, math.pi * 2 * (segment + 1) / segments
            local ux, uy, uz = Lathe.point(upper, from, center)
            local nx, ny, nz = Lathe.point(upper, to, center)
            local lx, ly, lz = Lathe.point(lower, from, center)
            local mx, my, mz = Lathe.point(lower, to, center)
            if lower[1] > 0 then
                Lathe.face(mesh, ux, uy, uz, lx, ly, lz, mx, my, mz, upper[3])
            end
            if upper[1] > 0 then
                Lathe.face(mesh, ux, uy, uz, mx, my, mz, nx, ny, nz, upper[3])
            end
        end
    end
end

-- Adds one triangle with the normal of its face at each corner.
function Lathe.face(mesh, ax, ay, az, bx, by, bz, cx, cy, cz, color)
    local ex, ey, ez = bx - ax, by - ay, bz - az
    local fx, fy, fz = cx - ax, cy - ay, cz - az
    local nx, ny, nz = ey * fz - ez * fy, ez * fx - ex * fz, ex * fy - ey * fx
    local length = math.sqrt(nx * nx + ny * ny + nz * nz)
    nx, ny, nz = nx / length, ny / length, nz / length

    local positions, normals, colors, indices = mesh.positions, mesh.normals, mesh.colors, mesh.indices
    for _, corner in ipairs({{ax, ay, az}, {bx, by, bz}, {cx, cy, cz}}) do
        local at = #positions
        positions[at + 1], positions[at + 2], positions[at + 3] = corner[1], corner[2], corner[3]
        normals[at + 1], normals[at + 2], normals[at + 3] = nx, ny, nz
        local tint = #colors
        colors[tint + 1], colors[tint + 2], colors[tint + 3], colors[tint + 4] = color[1], color[2], color[3], 1
        indices[#indices + 1] = #indices + 1
    end
end

-- A ball of the radius whose rings run from the top to the bottom, with the color of each band by its place from the top, counted from 1.
function Lathe.ball(radius, rings, paint)
    local profile = {{0, radius, paint(1, rings)}}
    for ring = 1, rings - 1 do
        local polar = math.pi * ring / rings
        profile[#profile + 1] = {math.sin(polar) * radius, math.cos(polar) * radius, paint(ring + 1, rings)}
    end
    profile[#profile + 1] = {0, -radius, paint(rings, rings)}
    return profile
end

return Lathe
