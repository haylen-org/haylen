-- The props of the tests of 3D nodes that primitives make well, the lattice beams and the crate of the crane and the rounded boxes and cylinders of the other props, made from the primitives and the mesh tools of `haylen.graphics3d` once and shared by every test of the category. The models that primitives cannot make well come from the files of `models.lua`, and the colors and materials come from the shared palette of `parts.lua`.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')

local primitives = graphics3d.primitives
local meshTools = graphics3d.meshTools

local Props = haylen.class('NodeProps3D')

Props.meshes = {}

-- The mesh that `make` returns as the data of the CPU, made once for the key.
function Props.mesh(key, make)
    local mesh = Props.meshes[key]
    if not mesh then
        mesh = graphics3d.newMesh(make())
        Props.meshes[key] = mesh
    end
    return mesh
end

-- A box of the size whose edges round with the radius.
function Props.roundedBox(size, radius)
    return Props.mesh(string.format('box %.3f %.3f %.3f %.3f', size.x, size.y, size.z, radius), function()
        return primitives.roundedBox({size = size, radius = radius, segments = 4})
    end)
end

-- A cylinder of height 1 standing on `y` around its middle, with the radii of its top and its bottom, a cone for a top radius of 0.
function Props.cylinder(top, bottom, segments)
    return Props.mesh(string.format('cylinder %.3f %.3f %d', top, bottom, segments), function()
        return primitives.cylinder({topRadius = top, bottomRadius = bottom, height = 1, radialSegments = segments})
    end)
end

-- The matrix that stretches a cylinder of height 1 standing on `y` from one point to another.
function Props.between(from, to, width)
    local along = to - from
    local length = along:length()
    local turn = m.rotationBetween(m.vec3(0, 1, 0), along / length)
    return m.compose((from + to) * 0.5, turn, {width, length, width})
end

-- A lattice beam of `length` meters along `+x`, square in section with the side `side`, made of four chords and the diagonals of each bay between them, as the mast and the jib of a tower crane are.
function Props.lattice(length, side, bays)
    return Props.mesh(string.format('lattice %.3f %.3f %d', length, side, bays), function()
        local rod = primitives.cylinder({topRadius = 0.5, bottomRadius = 0.5, height = 1, radialSegments = 10})
        local chord, brace = side * 0.16, side * 0.09
        local meshes, transforms = {}, {}
        local function add(from, to, width)
            meshes[#meshes + 1] = rod
            transforms[#transforms + 1] = Props.between(from, to, width)
        end
        local half = side / 2
        local corners = {{-half, -half}, {half, -half}, {half, half}, {-half, half}}
        for _, corner in ipairs(corners) do
            add(m.vec3(0, corner[1], corner[2]), m.vec3(length, corner[1], corner[2]), chord)
        end
        local bay = length / bays
        for step = 0, bays - 1 do
            local x0, x1 = step * bay, (step + 1) * bay
            for face = 1, 4 do
                local a, b = corners[face], corners[face % 4 + 1]
                local first, second = step % 2 == 0 and a or b, step % 2 == 0 and b or a
                add(m.vec3(x0, first[1], first[2]), m.vec3(x1, second[1], second[2]), brace)
            end
        end
        return meshTools.merge(meshes, transforms)
    end)
end

-- A crate of the side with planks around its faces and a frame on its edges.
function Props.crate(side)
    return Props.mesh(string.format('crate %.3f', side), function()
        local body = primitives.roundedBox({size = m.vec3(side * 0.94, side * 0.94, side * 0.94), radius = side * 0.03, segments = 2})
        local meshes, transforms = {body}, {m.mat4()}
        local bar = side * 0.12
        local edge = primitives.roundedBox({size = m.vec3(bar, side, bar), radius = bar * 0.25, segments = 2})
        local half = side / 2 - bar / 2
        for _, x in ipairs({-half, half}) do
            for _, z in ipairs({-half, half}) do
                meshes[#meshes + 1] = edge
                transforms[#transforms + 1] = m.compose({x, 0, z})
                for _, turn in ipairs({m.fromAxisAngle(m.vec3(0, 0, 1), math.pi / 2), m.fromAxisAngle(m.vec3(1, 0, 0), math.pi / 2)}) do
                    meshes[#meshes + 1] = edge
                    local along = turn:rotate(m.vec3(x, 0, z))
                    transforms[#transforms + 1] = m.compose(along, turn)
                end
            end
        end
        return meshTools.merge(meshes, transforms)
    end)
end

return Props
