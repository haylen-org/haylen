-- The queries of a navigation mesh in a courtyard of walls, a pillar and a crate: a walker that the person steers slides along the walls it meets, a guard casts a ray along the ground toward it and stops at the wall between them, the nearest wall of the walker shows with its distance, and random points scatter within a radius that the center reaches, never across a wall, or over the whole mesh. The code card shows the calls with the values on screen.
local haylen = require('haylen')
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')
local spatial3d = require('haylen.spatial3d')
local ui = require('haylen.ui')

local NavDrawing = require('categories.navigation.nav-drawing')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local MeshQueries = haylen.class('MeshQueries', Stage3D)

MeshQueries.yaw = math.rad(-15)
MeshQueries.pitch = math.rad(48)

-- The ground and the walls, the crate and the pillar of the courtyard, in meters.
MeshQueries.floor = {center = {0, -0.25, 0}, half = {10, 0.25, 7}}
MeshQueries.walls = {
    {center = {-6, 1, -1}, half = {4, 1, 0.25}},
    {center = {6, 1, -1}, half = {4, 1, 0.25}},
    {center = {3, 1, 3}, half = {0.25, 1, 4}},
    {center = {6.5, 0.6, -4.5}, half = {1, 0.6, 1}},
}
MeshQueries.pillar = {position = {-5, 0, 3.5}, radius = 1.2, height = 2.4}

-- How far the walker looks for walls, how many points scatter and the seed they start from.
MeshQueries.wallReach = 3
MeshQueries.scatterCount = 32
MeshQueries.seed = 7

function MeshQueries:enter()
    self.walker = m.vec3(-2, 0, 4)
    self.guard = m.vec3(-7, 0, -4)
    self.radius = 4
    self.random = m.random(MeshQueries.seed)
    self.scatterCall = 'around'
    self:showLevel()
    self:look({bounds = m.box3d({-10, 0, -7}, {10, 2.4, 7})})
    self:ground({size = m.vec2(20, 14)})
    self:label({text = 'Pillar', at = m.vec3(-5, 2.4, 3.5), size = 1.2})
    self:legend({{'water', 'Walkable mesh'}, {'good', 'Seen'}, {'bad', 'Hidden'}, {'accent', 'Nearest wall'}})
    self:scatterAround(self.walker)
    self:castSight()

    local reach = m.box3d({-10, 0, -7}, {10, 0, 7})
    self:addHandle({id = 'walker', text = 'Walker', color = Test.green, box = reach, get = function() return self.walker end, set = function(point) self:steer(point) end})
    self:addHandle({id = 'guard', text = 'Guard', color = Test.accent, box = reach, get = function() return self.guard end, set = function(point) self:placeGuard(point) end})
    self:frame({
        hint = 'The walker slides along the walls instead of passing through them. The line of the guard runs along the ground and turns red where a wall hides the walker, with a tick along the normal of the wall. The yellow line goes to the nearest wall of the walker. The scattered points stay on the side of the walls that the center reaches.',
        act = 'Scatter the points around the spot',
        code = self:source(),
        controls = {
            ui.formField{label = 'Scatter radius in meters', ui.slider{id = 'radius', min = 1, max = 8, step = 0.5, value = self.radius, showValue = true, decimals = 1, onChange = function(event)
                self.radius = event.value
                self:scatterAround(self.scatterCenter)
            end}},
            ui.button{id = 'scatterWalker', text = 'Scatter around the walker', onClick = function() self:scatterAround(self.walker) end},
            ui.button{id = 'scatterAll', text = 'Scatter over the mesh', onClick = function() self:scatterAll() end},
        },
    })
end

-- Draws the walls and the pillar of the courtyard on the plinth of the stage, whose top is its ground, and bakes them with the ground, and keeps a hierarchy of the triangles of the mesh that a tap casts against.
function MeshQueries:showLevel()
    local world = self:renderWorld()
    local geometry = navigation3d.newSourceGeometry()
    local box = shapes.box(1)
    local stone = self:material('stone')
    geometry:addBox(m.obb3d(MeshQueries.floor.center, nil, MeshQueries.floor.half))
    for _, wall in ipairs(MeshQueries.walls) do
        NavDrawing.block(world, box, stone, wall.center, wall.half, geometry)
    end
    local pillar = MeshQueries.pillar
    local base = m.vec3(pillar.position[1], pillar.position[2], pillar.position[3])
    geometry:addCylinder(base, base + m.vec3(0, pillar.height, 0), pillar.radius)
    world:add({mesh = NavDrawing.cylinder(pillar.radius, pillar.height), materials = {stone}, transform = m.compose(base)})

    self.mesh = navigation3d.buildNavMesh(geometry, {agentRadius = 0.4, tileSize = 16})
    self.meshSurface = NavDrawing.surface(world, self.mesh, self:material('water', {opacity = 0.5, doubleSided = true}))
    self.picker = spatial3d.newMeshBvh(self.mesh:triangles())

    self.clearSight = self:material('good')
    self.blockedSight = self:material('bad')
    self.sight = NavDrawing.Line(world, box, self.clearSight, 0.1)
    self.blocked = NavDrawing.Line(world, box, self.blockedSight, 0.1)
    self.normalTick = NavDrawing.Line(world, box, self.blockedSight, 0.06)
    self.wallLine = NavDrawing.Line(world, box, self:material('accent'), 0.08)
    self.walkerMarker = world:add({mesh = NavDrawing.cylinder(0.4, 1.6), materials = {self:material('good')}})
    self.guardMarker = world:add({mesh = NavDrawing.cylinder(0.4, 1.6), materials = {self:material('body')}})
    local dot = shapes.sphere(0.15)
    local dotMaterial = self:material('soft')
    self.dots = {}
    for index = 1, MeshQueries.scatterCount do
        self.dots[index] = world:add({mesh = dot, materials = {dotMaterial}, visible = false})
    end
end

-- The walker moves toward the point along the surface and slides along the walls it meets.
function MeshQueries:steer(point)
    local moved = self.mesh:moveAlongSurface(self.walker, point)
    if moved then
        self.walker = moved.position
    end
    self:castSight()
end

function MeshQueries:placeGuard(point)
    local spot = self.mesh:findNearest(point)
    if spot then
        self.guard = spot.position
    end
    self:castSight()
end

-- Casts the ray of the guard toward the walker and finds the nearest wall of the walker, and places the lines and the agents.
function MeshQueries:castSight()
    local up = m.vec3(0, 0.9, 0)
    self.sightHit = self.mesh:raycast(self.guard, self.walker)
    local hit = self.sightHit
    if hit and hit.polygon ~= 0 then
        self.sight:hide()
        self.blocked:show({self.guard + up, hit.point + up})
        self.normalTick:show({hit.point + up, hit.point + up + hit.normal * 0.8})
    else
        self.blocked:hide()
        self.normalTick:hide()
        self.sight:show({self.guard + up, self.walker + up})
    end
    self.wall = self.mesh:findDistanceToWall(self.walker, MeshQueries.wallReach)
    if self.wall then
        self.wallLine:show({self.walker, self.wall.position})
    else
        self.wallLine:hide()
    end
    self.walkerMarker.transform = m.compose(self.walker)
    self.guardMarker.transform = m.compose(self.guard)
end

-- Scatters the points within the radius of the center among the polygons that the center reaches.
function MeshQueries:scatterAround(center)
    self.scatterCenter = center
    self.scatterCall = 'around'
    self.random:reseed(MeshQueries.seed)
    self.scattered = 0
    for index, dot in ipairs(self.dots) do
        local spot = self.mesh:findRandomPointAround(center, self.radius, {random = self.random})
        dot.visible = spot ~= nil
        if spot then
            dot.transform = m.compose(spot.position + m.vec3(0, 0.15, 0))
            self.scattered = index
        end
    end
end

-- Scatters the points over the whole mesh, where every square meter is as likely as any other.
function MeshQueries:scatterAll()
    self.scatterCall = 'all'
    self.random:reseed(MeshQueries.seed)
    self.scattered = 0
    for index, dot in ipairs(self.dots) do
        local spot = self.mesh:findRandomPoint({random = self.random})
        dot.visible = spot ~= nil
        if spot then
            dot.transform = m.compose(spot.position + m.vec3(0, 0.15, 0))
            self.scattered = index
        end
    end
end

-- A tap or the action button scatters the points around the spot of the mesh that it meets.
function MeshQueries:act(ray)
    local hit = self.picker:raycast(ray)
    if hit then
        self:scatterAround(hit.point)
    end
end

-- The calls with the walker, the guard, the answers of the queries and the scatter on screen.
function MeshQueries:source()
    local hit = self.sightHit
    local sight = 'nil'
    if hit then
        sight = string.format('fraction = %.2f, polygon = %d', hit.fraction, hit.polygon)
    end
    local lines = {
        string.format('local moved = mesh:moveAlongSurface(walker, target) -- m.vec3(%.1f, %.1f, %.1f)', self.walker.x, self.walker.y, self.walker.z),
        string.format('local sight = mesh:raycast(guard, walker) -- %s', sight),
        string.format('local wall = mesh:findDistanceToWall(walker, %d) -- %s', MeshQueries.wallReach, self.wall and string.format('%.2f m', self.wall.distance) or 'nil'),
    }
    if self.scatterCall == 'around' then
        lines[#lines + 1] = string.format('local spot = mesh:findRandomPointAround(center, %.1f, {random = random})', self.radius)
    else
        lines[#lines + 1] = 'local spot = mesh:findRandomPoint({random = random})'
    end
    return table.concat(lines, '\n')
end

function MeshQueries:showCode()
    local source = self:source()
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function MeshQueries:update(dt)
    MeshQueries.super.update(self, dt)
    self:showCode()
    local hit = self.sightHit
    local sight = 'The guard sees the walker'
    if hit then
        sight = hit.polygon == 0 and 'The guard stands off the mesh' or string.format('A wall hides the walker %.0f%% of the way', hit.fraction * 100)
    end
    local wall = self.wall and string.format('the nearest wall is %.2f m away', self.wall.distance) or string.format('no wall within %d m', MeshQueries.wallReach)
    self:status(string.format('%s, %s, %d points scattered.', sight, wall, self.scattered))
end

return MeshQueries
