-- A navigation mesh over a village seen from above, built in tiles from its yard with the houses as holes, funnel paths that keep the radius of the adventurer clear, and crates that rebuild only the tiles they touch.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local navigation2d = require('haylen.navigation2d')
local profiler = require('haylen.debug')
local ui = require('haylen.ui')

local AlgorithmTest = require('categories.algorithms.algorithm-test')
local Art = require('categories.algorithms.art')
local Cover = require('categories.algorithms.cover')

local NavMesh = haylen.class('NavMesh', AlgorithmTest)

NavMesh.code = [[
local floor = navigation2d.newSourceGeometry()
floor:addPolygon(boundary)
floor:addBox(house.center, house.halfExtents, {rotation = house.rotation, area = 'none'})
local mesh = navigation2d.buildNavMeshAsync(floor, {tileSize = 256}):await()  -- Inside a coroutine.
local crate = mesh:addObstacle({shape = 'box', position = {140, 30}, halfExtents = {40, 30}})
local goal = mesh:findNearest({400, 380}).position
local path = mesh:findPath(agent.position, goal, {radius = 20})  -- Keeps a radius of 20 clear.
mesh:removeObstacle(crate)]]

local kBoundary = {{-740, -400}, {740, -400}, {740, 400}, {140, 400}, {140, 300}, {-140, 300}, {-140, 400}, {-740, 400}}
local kSpeed = 260
local kYard = {-800, -460, 1600, 920}
-- The painted roofs of the houses side by side in their image, and the crate, each the area it covers there.
local kRoofs = {{6, 6, 238, 183}, {256, 6, 234, 183}, {502, 6, 243, 184}}
local kCrate = {4, 4, 152, 143}
local kHouses, kCrateSize = 13, 74
-- The dashed ring of the agent radius, whose points the draw moves in place.
NavMesh.ringSteps = 48

function NavMesh:enter()
    self:frame{
        hint = 'Tap or click to send the adventurer there, or to add and remove crates with the other brushes. The houses come from the first build on worker threads, and each crate rebuilds only the tiles it touches. Paths turn only at corners and skip gaps narrower than the ring around the adventurer. R or the X button builds a new village.',
        code = NavMesh.code,
        controls = {
            ui.formField{label = 'Brush', ui.radioGroup{id = 'brush', items = {{id = 'walk', text = 'Walk there'}, {id = 'add', text = 'Add a crate'}, {id = 'remove', text = 'Remove a crate'}}, selected = 'walk', onChange = function(event) self.brush = event.value end}},
            ui.formField{label = 'Agent radius', ui.slider{id = 'radius', value = 20, min = 0, max = 60, step = 2, showValue = true, decimals = 0, onChange = function(event)
                self.radius = event.value
                self:route()
            end}},
            ui.checkbox{id = 'triangles', text = 'Show the triangles', checked = true, onChange = function(event) self.showTriangles = event.checked end},
            ui.button{id = 'reset', text = 'New village', onClick = function() self:build() end},
        },
        focus = 'brush',
    }
    self.brush, self.radius, self.showTriangles = 'walk', 20, true
    self.random = m.random(67)
    self.art = Art()
    self.lawn, self.hedge = Cover('lawn'), Cover('hedge')
    self.hedge:addOutlines(m.polygon.subtract(Cover.rounded(kYard, 4), kBoundary))
    self.roofs = assets.texture('tiled/tiles/roofs.png', {filter = 'linear', mipmaps = true})
    self.crate = assets.texture('physics-2d/crate.png', {filter = 'linear', mipmaps = true})
    self.agent = {x = -680, y = -340, facing = 1}
    self.ring = {}
    self:build()
end

-- A box of a size around a point, turned at random, with its corners for its shadow and for finding the box under a tap.
function NavMesh:randomObstacle(x, y, width, height)
    local angle = self.random:range(0, math.pi)
    local cos, sin = math.cos(angle), math.sin(angle)
    local points = {}
    for _, corner in ipairs({{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}) do
        local cx, cy = corner[1] * width / 2, corner[2] * height / 2
        points[#points + 1] = {x + cx * cos - cy * sin, y + cx * sin + cy * cos}
    end
    return {center = {x, y}, halfExtents = {width / 2, height / 2}, rotation = angle, points = points}
end

-- The houses build into the first mesh in tiles on worker threads, and later crates rebuild the tiles they touch.
function NavMesh:build()
    self.houses, self.crates = {}, {}
    -- Houses keep apart from each other and from the corner where the agent starts, so none overlap.
    local centers = {}
    while #self.houses < kHouses do
        local x, y = self.random:range(-600, 600), self.random:range(-300, 250)
        local clear = math.abs(x + 680) + math.abs(y + 340) > 220
        for _, center in ipairs(centers) do
            clear = clear and (center[1] - x) ^ 2 + (center[2] - y) ^ 2 > 190 * 190
        end
        if clear then
            centers[#centers + 1] = {x, y}
            self.houses[#self.houses + 1] = self:randomObstacle(x, y, self.random:range(120, 176), self.random:range(92, 120))
            self.houses[#self.houses].roof = kRoofs[#self.houses % #kRoofs + 1]
        end
    end
    local floor = navigation2d.newSourceGeometry()
    floor:addPolygon(kBoundary)
    for _, house in ipairs(self.houses) do
        floor:addBox(house.center, house.halfExtents, {rotation = house.rotation, area = 'none'})
    end
    self.mesh, self.path, self.triangles = nil, nil, nil
    local houses, started = self.houses, haylen.elapsed()
    haylen.spawn(function()
        local mesh = navigation2d.buildNavMeshAsync(floor, {tileSize = 256}):await()
        if mesh == nil or houses ~= self.houses then
            return
        end
        self.mesh = mesh
        self.buildLatency = (haylen.elapsed() - started) * 1000
        -- The agent sets off for the far corner as soon as the mesh is ready, so the funnel shows at once.
        self.goal = mesh:findNearest({660, 330}).position
        self:refresh()
    end, {owner = self})
end

-- Reads the triangles of the mesh once for each change for the drawing, and routes the agent again.
function NavMesh:refresh()
    local corners = self.mesh:triangles()
    self.triangles = {}
    for first = 1, #corners, 6 do
        self.triangles[#self.triangles + 1] = {corners[first], corners[first + 1], corners[first + 2], corners[first + 3], corners[first + 4], corners[first + 5]}
    end
    self:route()
end

-- Waits until the crates rebuilt the tiles they touch, then shows the new mesh.
function NavMesh:rebuilt()
    local mesh = self.mesh
    haylen.spawn(function()
        mesh:updatedAsync():await()
        if mesh == self.mesh then
            self:refresh()
        end
    end, {owner = self})
end

function NavMesh:route()
    if self.mesh == nil or self.goal == nil then
        return
    end
    profiler.beginScope('navmesh')
    local path = self.mesh:findPath({self.agent.x, self.agent.y}, self.goal, {radius = self.radius})
    profiler.endScope()
    self.path = path.status ~= 'outside' and path.points or nil
    self.length = path.length
    self.waypoint = 2
end

function NavMesh:apply(x, y)
    if self.brush == 'walk' then
        local nearest = self.mesh:findNearest({x, y}, {searchExtents = {400, 400}})
        if nearest then
            self.goal = nearest.position
            self:route()
        end
    elseif self.brush == 'add' then
        local crate = self:randomObstacle(x, y, kCrateSize, kCrateSize)
        crate.id = self.mesh:addObstacle({shape = 'box', position = crate.center, halfExtents = crate.halfExtents, rotation = crate.rotation})
        self.crates[#self.crates + 1] = crate
        self:rebuilt()
    else
        for index, crate in ipairs(self.crates) do
            if m.polygonContains(crate.points, {x, y}) then
                self.mesh:removeObstacle(crate.id)
                table.remove(self.crates, index)
                self:rebuilt()
                break
            end
        end
    end
end

function NavMesh:update(dt)
    NavMesh.super.update(self, dt)
    if input.pressed('reset') then
        self:build()
    end
    if self.mesh == nil then
        self:status('Building on worker threads.')
        return
    end
    if self.pointer.pressed then
        self:apply(self.pointer.worldX, self.pointer.worldY)
    end
    self:walk(dt)
    self:status(string.format('The mesh has %d triangles around %d obstacles and was built first in %.0f ms, and a query of %s %s.', self.mesh.polygonCount, self.mesh.obstacleCount, self.buildLatency or 0, AlgorithmTest.milliseconds(self:timing('navmesh')), self.path and string.format('found a path of %d corners, %.0f long', #self.path, self.length) or 'found no path'))
end

function NavMesh:walk(dt)
    local target = self.path and self.path[self.waypoint]
    if target == nil then
        return
    end
    local dx, dy = target.x - self.agent.x, target.y - self.agent.y
    local distance = math.sqrt(dx * dx + dy * dy)
    local step = kSpeed * dt
    if distance <= step then
        self.agent.x, self.agent.y = target.x, target.y
        self.waypoint = self.waypoint + 1
    else
        self.agent.x, self.agent.y = self.agent.x + dx / distance * step, self.agent.y + dy / distance * step
    end
    if math.abs(dx) > 1 then
        self.agent.facing = dx < 0 and -1 or 1
    end
end

-- Draws a box seen from above, turned and stretched to its size, over its shadow on the ground.
function NavMesh:drawBox(texture, source, box, layer)
    local shadow = {}
    for index, point in ipairs(box.points) do
        shadow[index] = {point[1] + 9, point[2] + 12}
    end
    graphics2d.drawPolygon(shadow, '#50101828', {layer = layer})
    graphics2d.draw(texture, box.center[1], box.center[2], {source = source, width = box.halfExtents[1] * 2, height = box.halfExtents[2] * 2, rotation = box.rotation, layer = layer + 1})
end

function NavMesh:draw(area)
    self.lawn:spread(-20)
    self.hedge:draw(-10, {height = 8, side = '#FF2C6B33', lineWidth = 3, line = Art.outline, shadow = 6})
    for _, house in ipairs(self.houses) do
        self:drawBox(self.roofs, house.roof, house, 2)
    end
    for _, crate in ipairs(self.crates) do
        self:drawBox(self.crate, kCrate, crate, 2)
    end
    if self.triangles and self.showTriangles then
        for _, triangle in ipairs(self.triangles) do
            graphics2d.drawStroke(triangle, {width = 2.5, color = '#90FFFFFF', closed = true, layer = 1})
        end
    end
    if self.path then
        Art.trail(NavMesh.flat(self.path), 8, 4)
    end
    if self.goal then
        self.art:goal(self.goal.x, self.goal.y + 6, 72, 6)
    end
    local agent = self.agent
    if self.radius > 0 then
        local ring = self.ring
        for step = 0, NavMesh.ringSteps - 1 do
            local angle = step / NavMesh.ringSteps * math.pi * 2
            ring[step * 2 + 1], ring[step * 2 + 2] = agent.x + math.cos(angle) * self.radius, agent.y + math.sin(angle) * self.radius
        end
        graphics2d.drawCircle(agent.x, agent.y, self.radius, '#702FB3F4', {layer = 7})
        graphics2d.drawStroke(ring, {width = 4, color = '#FFFFFFFF', closed = true, dashes = {10, 8}, layer = 7})
    end
    Art.shadow(agent.x, agent.y, 36, 8)
    self.art:runner(agent.x, agent.y + 4, 92, self.path and self.path[self.waypoint] and haylen.elapsed() or nil, 9, agent.facing < 0)
end

function NavMesh.flat(points)
    local flat = {}
    for _, point in ipairs(points) do
        flat[#flat + 1] = point.x or point[1]
        flat[#flat + 1] = point.y or point[2]
    end
    return flat
end

return NavMesh
