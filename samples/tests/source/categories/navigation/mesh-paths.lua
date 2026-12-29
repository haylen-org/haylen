-- A yard of walls, a pillar and a platform with a ramp, baked into a navigation mesh that shows over the ground, and the path from a start to a goal that the person drags or taps, which snap to the mesh. The person bakes the mesh again for another radius of the agent and another partition, and hides the mesh. The code card shows the calls with the values on screen.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')
local profiler = require('haylen.debug')
local spatial3d = require('haylen.spatial3d')
local ui = require('haylen.ui')

local NavDrawing = require('categories.navigation.nav-drawing')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local MeshPaths = haylen.class('MeshPaths', Stage3D)

MeshPaths.yaw = math.rad(-20)
MeshPaths.pitch = math.rad(42)

MeshPaths.partitions = {{id = 'watershed', text = 'Watershed'}, {id = 'monotone', text = 'Monotone'}, {id = 'layers', text = 'Layers'}}

-- The ground, the walls with their centers and half extents, the platform, the ramp that climbs to it and the pillar, in meters.
MeshPaths.floor = {-12, -8, 12, 8}
MeshPaths.walls = {
    {center = {-5, 1, -2.5}, half = {0.3, 1, 5.5}},
    {center = {1, 1, 2.5}, half = {0.3, 1, 5.5}},
}
MeshPaths.platform = {center = {8, 0.75, -4.5}, half = {3, 0.75, 2.5}}
MeshPaths.ramp = {{6, 1.5, -2}, {6, 0, 3}, {9, 0, 3}, {9, 1.5, -2}}
MeshPaths.pillar = {position = {-8.5, 0, 4}, radius = 1, height = 2.2}

-- How far around a point the start and the goal look for the mesh.
MeshPaths.searchExtents = {1.5, 3, 1.5}

function MeshPaths:enter()
    self.radius = 0.5
    self.partition = 'watershed'
    self.timings = {}
    self.start = m.vec3(-9, 0, -5)
    self.goal = m.vec3(8, 1.5, -5)
    self:showLevel()
    self:bake()
    local floor = MeshPaths.floor
    self:look({bounds = m.box3d({floor[1], 0, floor[2]}, {floor[3], 2.2, floor[4]})})
    self:ground({size = m.vec2(floor[3] - floor[1], floor[4] - floor[2])})
    self:labelLevel()
    self:legend({{'water', 'Walkable mesh'}, {'accent', 'Path'}})

    self:addHandle({id = 'start', text = 'Start', color = Test.green, box = m.box3d({-12, 0, -8}, {12, 3, 8}), get = function() return self.start end, set = function(point) self:moveEnd('start', point) end})
    self:addHandle({id = 'goal', text = 'Goal', color = Test.red, box = m.box3d({-12, 0, -8}, {12, 3, 8}), get = function() return self.goal end, set = function(point) self:moveEnd('goal', point) end})
    self:frame({
        hint = 'The blue surface is the ground that an agent of the radius walks: it keeps the radius away from the walls, the pillar and the edge of the platform, and climbs the ramp. The yellow line is the path, pulled tight so it turns only at corners.',
        act = 'Put the goal where the view meets the mesh',
        code = self:source(),
        controls = {
            ui.formField{label = 'Agent radius in meters', ui.slider{id = 'radius', min = 0.2, max = 1.2, step = 0.1, value = self.radius, showValue = true, decimals = 1, onChange = function(event) self:setRadius(event.value) end}},
            ui.formField{label = 'Partition', ui.stepper{id = 'partition', items = MeshPaths.partitions, selected = self.partition, loop = true, onChange = function(event) self:setPartition(event.selected) end}},
            ui.toggle{id = 'surface', text = 'Show the mesh', checked = true, onChange = function(event) self:showSurface(event.checked) end},
        },
    })
end

-- Draws the walls, the platform, the ramp and the pillar on the plinth of the stage, whose top is the ground of the yard, and collects the same pieces with the ground into the geometry that the mesh bakes from.
function MeshPaths:showLevel()
    local world = self:renderWorld()
    local geometry = navigation3d.newSourceGeometry()
    local box = shapes.box(1)
    local stone = self:material('stone')
    local ground = MeshPaths.floor
    local corners = {m.vec3(ground[1], 0, ground[2]), m.vec3(ground[1], 0, ground[4]), m.vec3(ground[3], 0, ground[4]), m.vec3(ground[3], 0, ground[2])}
    geometry:addMesh(corners, {1, 2, 3, 1, 3, 4})
    for _, wall in ipairs(MeshPaths.walls) do
        NavDrawing.block(world, box, stone, wall.center, wall.half, geometry)
    end
    local platform = MeshPaths.platform
    NavDrawing.block(world, box, stone, platform.center, platform.half, geometry)

    local ramp = {}
    for index, corner in ipairs(MeshPaths.ramp) do
        ramp[index] = m.vec3(corner[1], corner[2], corner[3])
    end
    geometry:addMesh(ramp, {1, 2, 3, 1, 3, 4})
    world:add({mesh = graphics3d.newMesh({positions = ramp, indices = {1, 2, 3, 1, 3, 4}, generateNormals = 0.5}), materials = {stone}})

    local pillar = MeshPaths.pillar
    local base = m.vec3(pillar.position[1], pillar.position[2], pillar.position[3])
    geometry:addCylinder(base, base + m.vec3(0, pillar.height, 0), pillar.radius)
    world:add({mesh = NavDrawing.cylinder(pillar.radius, pillar.height), materials = {stone}, transform = m.compose(base)})

    self.geometry = geometry
    self.surfaceMaterial = self:material('water', {opacity = 0.5, doubleSided = true})
    self.route = NavDrawing.Line(world, box, self:material('accent'), 0.14)
    local ball = shapes.sphere(0.3)
    self.startMarker = world:add({mesh = ball, materials = {self:material('good')}})
    self.goalMarker = world:add({mesh = ball, materials = {self:material('bad')}})
    self.surfaceShown = true
end

-- Bakes the mesh again with the radius and the partition on screen, shows its surface, keeps a hierarchy of its triangles that a tap casts against, and snaps the start and the goal to it.
function MeshPaths:bake()
    self.mesh = profiler.profile('bake', navigation3d.buildNavMesh, self.geometry, {agentRadius = self.radius, partition = self.partition, tileSize = 16})
    self.meshSurface = NavDrawing.surface(self:renderWorld(), self.mesh, self.surfaceMaterial, self.meshSurface)
    if self.meshSurface then
        self.meshSurface.visible = self.surfaceShown
    end
    self.picker = spatial3d.newMeshBvh(self.mesh:triangles())
    self:moveEnd('start', self.start)
    self:moveEnd('goal', self.goal)
end

-- Moves the start or the goal to the point of the mesh closest to the point, or to the point itself when the mesh is not near, and plans the path again.
function MeshPaths:moveEnd(key, point)
    local spot = self.mesh:findNearest(point, {searchExtents = MeshPaths.searchExtents})
    self[key] = spot and spot.position or point
    self:plan()
end

function MeshPaths:plan()
    local path = self.mesh:findPath(self.start, self.goal, {searchExtents = MeshPaths.searchExtents})
    self.path = path.status ~= 'outside' and path or nil
    if self.path then
        self.route:show(self.path.points)
    else
        self.route:hide()
    end
    self.startMarker.transform = m.compose(self.start + m.vec3(0, 0.3, 0))
    self.goalMarker.transform = m.compose(self.goal + m.vec3(0, 0.3, 0))
end

-- Names the platform, the ramp and the pillar that the mesh keeps the radius of the agent away from.
function MeshPaths:labelLevel()
    local platform = MeshPaths.platform
    local center = m.vec3(platform.center[1], platform.center[2], platform.center[3])
    local half = m.vec3(platform.half[1], platform.half[2], platform.half[3])
    self:label({text = 'Platform', at = center + m.vec3(0, half.y, 0), around = m.box3d(center - half, center + half)})
    self:label({text = 'Ramp', at = m.vec3(7.5, 0.75, 0.5), size = 1})
    local pillar = MeshPaths.pillar
    local base = m.vec3(pillar.position[1], pillar.position[2], pillar.position[3])
    self:label({text = 'Pillar', at = base + m.vec3(0, pillar.height, 0), around = m.box3d(base - m.vec3(pillar.radius, 0, pillar.radius), base + m.vec3(pillar.radius, pillar.height, pillar.radius))})
end

function MeshPaths:setRadius(value)
    self.radius = value
    self:bake()
end

function MeshPaths:setPartition(value)
    self.partition = value
    self:bake()
end

function MeshPaths:showSurface(shown)
    self.surfaceShown = shown
    if self.meshSurface then
        self.meshSurface.visible = shown
    end
end

-- A tap or the action button puts the goal where the ray meets the surface of the mesh.
function MeshPaths:act(ray)
    local hit = self.picker:raycast(ray)
    if hit then
        self:moveEnd('goal', hit.point)
    end
end

-- The calls with the settings of the bake and the ends of the path on screen.
function MeshPaths:source()
    local lines = {
        'local level = navigation3d.newSourceGeometry()',
        'level:addBox(m.obb3d({-5, 1, -2.5}, nil, {0.3, 1, 5.5}))',
        'level:addMesh(ramp, {1, 2, 3, 1, 3, 4})',
        string.format("local mesh = navigation3d.buildNavMesh(level, {agentRadius = %.1f, partition = '%s'})", self.radius, self.partition),
        string.format('local path = mesh:findPath(m.vec3(%.1f, %.1f, %.1f), m.vec3(%.1f, %.1f, %.1f))', self.start.x, self.start.y, self.start.z, self.goal.x, self.goal.y, self.goal.z),
        'local spot = mesh:findNearest(point, {searchExtents = {1.5, 3, 1.5}})',
    }
    return table.concat(lines, '\n')
end

-- The card follows the values on screen, written again only when a value it shows changes.
function MeshPaths:showCode()
    local source = self:source()
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function MeshPaths:update(dt)
    MeshPaths.super.update(self, dt)
    self:showCode()
    local path = self.path
    local route = 'No path, since an end is off the mesh'
    if path then
        route = string.format('Path %d points, %.1f m%s', #path.points, path.length, path.status == 'partial' and ', partial since the goal is cut off' or '')
    end
    self:status(string.format('%s. Polygons %d in %d tiles, baked in %.1f ms.', route, self.mesh.polygonCount, self.mesh.tileCount, NavDrawing.timing(self.timings, 'bake')))
end

return MeshPaths
