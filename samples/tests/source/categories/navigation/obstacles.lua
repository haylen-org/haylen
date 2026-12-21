-- Obstacles that carve a navigation mesh while the app runs: a crate and a barrel that the person drags and turns across a yard split by a wall with two gaps, and barrels that a tap drops. The tiles around each obstacle rebuild in the background, the surface of the mesh shows them once they are in place, the path between the posts plans again and three walkers that patrol between them go around. The code card shows the calls with the values on screen.
local haylen = require('haylen')
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')
local ui = require('haylen.ui')

local NavDrawing = require('categories.navigation.nav-drawing')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local Obstacles = haylen.class('Obstacles', Stage3D)

Obstacles.yaw = math.rad(-20)
Obstacles.pitch = math.rad(50)

-- The ground and the parts of the wall around its two gaps, the posts that the walkers patrol between, and the size of the crate and the barrels, in meters.
Obstacles.floor = {center = {0, -0.25, 0}, half = {10, 0.25, 7}}
Obstacles.walls = {
    {center = {0, 1, -5.25}, half = {0.25, 1, 1.75}},
    {center = {0, 1, 0}, half = {0.25, 1, 1.25}},
    {center = {0, 1, 5.25}, half = {0.25, 1, 1.75}},
}
Obstacles.posts = {m.vec3(-8, 0, 0), m.vec3(8, 0, 0)}
Obstacles.crateHalf = {1.2, 0.8, 1.8}
Obstacles.barrelRadius = 0.7
Obstacles.barrelHeight = 1.4

-- How many obstacles the mesh holds, and how many barrels a tap drops at most.
Obstacles.maxObstacles = 32
Obstacles.maxDropped = 12

-- The radius and the speed of the walkers, and how close to a post a walker turns back.
Obstacles.agentRadius = 0.4
Obstacles.agentSpeed = 2.5
Obstacles.turnDistance = 0.8

function Obstacles:enter()
    self.crate = {position = m.vec3(-4, 0, 4), yaw = 0.4}
    self.barrel = {position = m.vec3(3, 0, -2.5)}
    self.dropped = {}
    self:showLevel()
    self:look({bounds = m.box3d({-10, 0, -7}, {10, 2.2, 7})})
    self:ground({size = m.vec2(20, 14)})
    self:label({text = 'Post', at = Obstacles.posts[1] + m.vec3(0, 2.2, 0), size = 0.4})
    self:label({text = 'Post', at = Obstacles.posts[2] + m.vec3(0, 2.2, 0), size = 0.4})
    self:legend({{'water', 'Walkable mesh'}, {'accent', 'Path'}, {'soft', 'Walkers'}})

    local reach = m.box3d({-9.5, 0, -6.5}, {9.5, 0, 6.5})
    self:addHandle({id = 'crate', text = 'Crate', color = Test.warm, box = reach, get = function() return self.crate.position end, set = function(point) self:moveCrate(point) end})
    self:addHandle({id = 'barrel', text = 'Barrel', color = Test.accent, box = reach, get = function() return self.barrel.position end, set = function(point) self:moveBarrel(point) end})
    self:frame({
        hint = 'Drag the crate into a gap of the wall: the tiles around it rebuild in the background, the blue mesh opens a hole around it as wide as a walker, and the path and the walkers take the other gap. Close both gaps and the path ends as near the far post as it gets.',
        act = 'Drop a barrel on the ground',
        code = self:source(),
        controls = {
            ui.formField{label = 'Turn of the crate in degrees', ui.slider{id = 'yaw', min = 0, max = 180, step = 5, value = math.deg(self.crate.yaw), showValue = true, decimals = 0, onChange = function(event) self:turnCrate(math.rad(event.value)) end}},
            ui.button{id = 'clear', text = 'Remove the dropped barrels', onClick = function() self:clearDropped() end},
        },
    })
end

-- Draws the wall of the yard on the plinth of the stage, whose top is its ground, bakes the yard with obstacles, places the crate and the barrel, and starts the walkers.
function Obstacles:showLevel()
    local world = self:renderWorld()
    local geometry = navigation3d.newSourceGeometry()
    self.box = shapes.box(1)
    local stone = self:material('stone')
    geometry:addBox(m.obb3d(Obstacles.floor.center, nil, Obstacles.floor.half))
    for _, wall in ipairs(Obstacles.walls) do
        NavDrawing.block(world, self.box, stone, wall.center, wall.half, geometry)
    end
    self.mesh = navigation3d.buildNavMesh(geometry, {agentRadius = Obstacles.agentRadius, obstacles = true, tileSize = 8, maxObstacles = Obstacles.maxObstacles})
    self.surfaceMaterial = self:material('water', {opacity = 0.5, doubleSided = true})
    self.meshSurface = NavDrawing.surface(world, self.mesh, self.surfaceMaterial)
    self.route = NavDrawing.Line(world, self.box, self:material('accent'), 0.12)

    self.barrelMesh = NavDrawing.cylinder(Obstacles.barrelRadius, Obstacles.barrelHeight)
    self.barrelMaterial = self:material('bad')
    self.crate.instance = world:add({mesh = self.box, materials = {self:material('wood')}})
    self.crate.id = self.mesh:addObstacle(self:crateObstacle())
    self.barrel.instance = world:add({mesh = self.barrelMesh, materials = {self.barrelMaterial}})
    self.barrel.id = self.mesh:addObstacle(self:barrelObstacle(self.barrel.position))
    self:placeObstacles()

    local postMaterial = self:material('good')
    for _, post in ipairs(Obstacles.posts) do
        world:add({mesh = NavDrawing.cylinder(0.2, 2.2), materials = {postMaterial}, transform = m.compose(post)})
    end
    self.crowd = navigation3d.newCrowd(self.mesh, {maxAgents = 8, maxAgentRadius = Obstacles.agentRadius})
    self.walkers = {}
    local body = NavDrawing.cylinder(Obstacles.agentRadius, 1.6)
    local walkerMaterial = self:material('soft')
    for index = 1, 3 do
        local post = index % 2 + 1
        local start = Obstacles.posts[3 - post] + m.vec3(0, 0, (index - 2) * 1.5)
        local id = self.crowd:addAgent({position = start, radius = Obstacles.agentRadius, maxSpeed = Obstacles.agentSpeed})
        self.crowd:setTarget(id, Obstacles.posts[post])
        self.walkers[index] = {id = id, post = post, instance = world:add({mesh = body, materials = {walkerMaterial}})}
    end
    self.waiting = false
    self:plan()
end

function Obstacles:crateObstacle()
    local at = self.crate.position
    return {shape = 'box', position = {at.x, Obstacles.crateHalf[2], at.z}, halfExtents = Obstacles.crateHalf, yaw = self.crate.yaw}
end

function Obstacles:barrelObstacle(at)
    return {shape = 'cylinder', position = {at.x, 0, at.z}, radius = Obstacles.barrelRadius, height = Obstacles.barrelHeight}
end

-- The crate turns by its yaw around the up axis, the way its obstacle turns.
function Obstacles:placeObstacles()
    local half = Obstacles.crateHalf
    local at = self.crate.position
    self.crate.instance.transform = m.compose({at.x, half[2], at.z}, m.fromAxisAngle(m.up(), self.crate.yaw), {half[1] * 2, half[2] * 2, half[3] * 2})
    self.barrel.instance.transform = m.compose(self.barrel.position)
end

function Obstacles:moveCrate(point)
    self.crate.position = m.vec3(point.x, 0, point.z)
    self.mesh:setObstacle(self.crate.id, self:crateObstacle())
    self:placeObstacles()
end

function Obstacles:turnCrate(yaw)
    self.crate.yaw = yaw
    self.mesh:setObstacle(self.crate.id, self:crateObstacle())
    self:placeObstacles()
end

function Obstacles:moveBarrel(point)
    self.barrel.position = m.vec3(point.x, 0, point.z)
    self.mesh:setObstacle(self.barrel.id, self:barrelObstacle(self.barrel.position))
    self:placeObstacles()
end

-- A tap or the action button drops a barrel where the ray meets the ground, up to the most that the yard keeps.
function Obstacles:act(ray)
    local hit = ray:cast(m.plane3dFromPoint(m.up(), m.vec3(0, 0, 0)))
    if not hit or #self.dropped >= Obstacles.maxDropped then
        return
    end
    local at = m.vec3(m.clamp(hit.point.x, -9.5, 9.5), 0, m.clamp(hit.point.z, -6.5, 6.5))
    local id = self.mesh:addObstacle(self:barrelObstacle(at))
    local instance = self:renderWorld():add({mesh = self.barrelMesh, materials = {self.barrelMaterial}, transform = m.compose(at)})
    self.dropped[#self.dropped + 1] = {id = id, instance = instance}
end

function Obstacles:clearDropped()
    for _, barrel in ipairs(self.dropped) do
        self.mesh:removeObstacle(barrel.id)
        self:renderWorld():remove(barrel.instance)
    end
    self.dropped = {}
end

function Obstacles:plan()
    local path = self.mesh:findPath(Obstacles.posts[1], Obstacles.posts[2])
    self.path = path.status ~= 'outside' and path or nil
    if self.path then
        self.route:show(self.path.points)
    else
        self.route:hide()
    end
end

-- Each walker turns back to the other post once it comes close to its own.
function Obstacles:patrol()
    for _, walker in ipairs(self.walkers) do
        local at = self.crowd:position(walker.id)
        local post = Obstacles.posts[walker.post]
        if (at - post):length() < Obstacles.turnDistance then
            walker.post = 3 - walker.post
            self.crowd:setTarget(walker.id, Obstacles.posts[walker.post])
        end
        walker.instance.transform = m.compose(at)
    end
end

-- The calls with the crate and the barrel on screen.
function Obstacles:source()
    local crate, barrel = self.crate, self.barrel.position
    local lines = {
        string.format('local mesh = navigation3d.buildNavMesh(level, {obstacles = true, tileSize = 8, maxObstacles = %d})', Obstacles.maxObstacles),
        string.format("mesh:setObstacle(crate, {shape = 'box', position = {%.1f, 0.8, %.1f}, halfExtents = {1.2, 0.8, 1.8}, yaw = %.2f})", crate.position.x, crate.position.z, crate.yaw),
        string.format("mesh:setObstacle(barrel, {shape = 'cylinder', position = {%.1f, 0, %.1f}, radius = 0.7, height = 1.4})", barrel.x, barrel.z),
        "local dropped = mesh:addObstacle({shape = 'cylinder', position = point, radius = 0.7, height = 1.4})",
        'local path = mesh:findPath(left, right)',
    }
    return table.concat(lines, '\n')
end

function Obstacles:showCode()
    local source = self:source()
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

-- Once every tile that waited is in place, the surface shows the carved mesh and the path plans again.
function Obstacles:update(dt)
    Obstacles.super.update(self, dt)
    if self.mesh.upToDate and self.waiting then
        self.meshSurface = NavDrawing.surface(self:renderWorld(), self.mesh, self.surfaceMaterial, self.meshSurface)
        self:plan()
    end
    self.waiting = not self.mesh.upToDate
    self.crowd:step(dt)
    self:patrol()
    self:showCode()

    local path = self.path
    local route = path and string.format('path %.1f m%s', path.length, path.status == 'partial' and ', partial since both gaps are closed' or '') or 'no path'
    self:status(string.format('Obstacles %d of %d, tiles waiting %d, polygons %d, %s.', self.mesh.obstacleCount, Obstacles.maxObstacles, self.mesh.pendingTiles, self.mesh.polygonCount, route))
end

return Obstacles
