-- What the tests of 3D navigation and spatial queries draw: blocks that stand both in the render world and in the geometry of a navigation mesh, the surface of a baked mesh, lines along paths and the timing of the work that a profiler scope measured.
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')

local NavDrawing = haylen.class('NavDrawing')

-- How high above the ground the surface of a mesh and the lines of paths float, so they never fight the floor for depth.
NavDrawing.lift = 0.04

-- The colors that the tests share, in sRGB.
NavDrawing.colors = {
    ground = {r = 0.56, g = 0.62, b = 0.5, a = 1},
    wall = {r = 0.78, g = 0.72, b = 0.62, a = 1},
    surface = {r = 0.35, g = 0.75, b = 1, a = 0.35},
    path = {r = 1, g = 0.79, b = 0.24, a = 1},
    start = {r = 0.42, g = 0.86, b = 0.62, a = 1},
    goal = {r = 1, g = 0.45, b = 0.4, a = 1},
}

-- A material of the color, lit by default, blended when the color is see-through.
function NavDrawing.material(color, options)
    options = options or {}
    return graphics3d.newMaterial({baseColor = color, roughness = options.roughness or 0.8, model = options.model or 'lit', alphaMode = color.a < 1 and 'blend' or 'opaque', doubleSided = options.doubleSided or false})
end

-- Adds a block of the half extents around the center to the render world with the box mesh and the material, and to the geometry of a navigation mesh when one is given, with the options of the geometry, such as its area.
function NavDrawing.block(world, box, material, center, half, geometry, options)
    if geometry then
        geometry:addBox(m.obb(center, nil, half), options)
    end
    return world:add({mesh = box, materials = {material}, transform = m.compose(center, nil, {half[1] * 2, half[2] * 2, half[3] * 2})})
end

-- A cylinder of the radius and the height that stands on the origin, with a smooth side and flat caps, whose triangles run counter-clockwise seen from outside.
function NavDrawing.cylinder(radius, height)
    local segments = 24
    local positions, normals, indices = {}, {}, {}
    for segment = 0, segments do
        local angle = math.pi * 2 * segment / segments
        local x, z = math.sin(angle), math.cos(angle)
        positions[#positions + 1] = m.vec3(x * radius, 0, z * radius)
        positions[#positions + 1] = m.vec3(x * radius, height, z * radius)
        normals[#normals + 1] = m.vec3(x, 0, z)
        normals[#normals + 1] = m.vec3(x, 0, z)
    end
    for segment = 0, segments - 1 do
        local base = segment * 2 + 1
        for _, index in ipairs({base, base + 2, base + 3, base, base + 3, base + 1}) do
            indices[#indices + 1] = index
        end
    end
    for _, cap in ipairs({{y = height, normal = m.vec3(0, 1, 0)}, {y = 0, normal = m.vec3(0, -1, 0)}}) do
        local center = #positions + 1
        positions[center] = m.vec3(0, cap.y, 0)
        normals[center] = cap.normal
        for segment = 0, segments do
            local angle = math.pi * 2 * segment / segments
            positions[#positions + 1] = m.vec3(math.sin(angle) * radius, cap.y, math.cos(angle) * radius)
            normals[#normals + 1] = cap.normal
        end
        for segment = 1, segments do
            local first, second = center + segment, center + segment + 1
            if cap.y > 0 then
                indices[#indices + 1], indices[#indices + 2], indices[#indices + 3] = center, first, second
            else
                indices[#indices + 1], indices[#indices + 2], indices[#indices + 3] = center, second, first
            end
        end
    end
    return graphics3d.newMesh({positions = positions, normals = normals, indices = indices})
end

-- Shows the surface of a navigation mesh as one see-through mesh over the ground, made again from its triangles, and returns the instance, which takes the place of the one given.
function NavDrawing.surface(world, mesh, material, previous)
    if previous then
        world:remove(previous)
    end
    local triangles = mesh:triangles()
    if #triangles == 0 then
        return nil
    end
    local surface = graphics3d.newMesh({positions = triangles, indexType = 'uint32'})
    return world:add({mesh = surface, materials = {material}, transform = m.compose({0, NavDrawing.lift, 0}), castsShadows = false})
end

-- Turns and stretches an instance of a box along the segment from one point to the other, as thick as the width, or hides it when the segment has no length.
function NavDrawing.stretch(instance, from, to, width)
    local span = to - from
    local length = span:length()
    if length < 1.0e-3 then
        instance.visible = false
        return
    end
    instance.visible = true
    local direction = span / length
    local up = math.abs(direction.y) > 0.9 and m.vec3(1, 0, 0) or m.vec3(0, 1, 0)
    instance.transform = m.compose((from + to) * 0.5, m.lookRotation(direction, up), {width, width, length})
end

-- The milliseconds that the profiler scope of the name took in the last frame that ran it, kept in the table `timings` until it runs again, since the profiler holds only the last frame.
function NavDrawing.timing(timings, name)
    for _, scope in ipairs(debugging.frame().scopes) do
        if scope.name == name and scope.milliseconds > 0 then
            timings[name] = scope.milliseconds
        end
    end
    return timings[name] or 0
end

-- A line through the points of a path, one stretched box for each leg, which keeps its boxes from one path to the next.
NavDrawing.Line = haylen.class('NavLine')

function NavDrawing.Line:init(world, box, material, width)
    self.world = world
    self.box = box
    self.material = material
    self.width = width or 0.12
    self.legs = {}
end

-- Shows the legs between the points of the list from the point `first` on, lifted over the ground, and hides the legs that the path no longer needs.
function NavDrawing.Line:show(points, first)
    first = first or 1
    local lift = m.vec3(0, NavDrawing.lift + self.width * 0.5, 0)
    local count = math.max(#points - first, 0)
    for leg = 1, math.max(count, #self.legs) do
        local instance = self.legs[leg]
        if not instance then
            instance = self.world:add({mesh = self.box, materials = {self.material}, castsShadows = false})
            self.legs[leg] = instance
        end
        if leg <= count then
            NavDrawing.stretch(instance, points[first + leg - 1] + lift, points[first + leg] + lift, self.width)
        else
            instance.visible = false
        end
    end
end

function NavDrawing.Line:hide()
    for _, instance in ipairs(self.legs) do
        instance.visible = false
    end
end

return NavDrawing
