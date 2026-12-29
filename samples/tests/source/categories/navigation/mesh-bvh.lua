-- The bounding volume hierarchy of a mesh: a hilly terrain built in Lua, whose triangles a hierarchy holds. A laser casts a ray onto the exact surface and lights the triangle it hits with its normal, a ball finds the closest point of the surface and the triangles it touches, a line of sight from the ball to the laser tells whether a hill blocks it, and the walk of a voxel grid lists the cells the beam crosses. The person drags the laser, the spot it aims at and the ball, taps the terrain to aim, and changes the height and the detail of the hills, which builds the hierarchy again. The code card shows the calls with the values on screen.
local collections = require('haylen.collections')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local profiler = require('haylen.debug')
local spatial3d = require('haylen.spatial3d')
local ui = require('haylen.ui')

local NavDrawing = require('categories.navigation.nav-drawing')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local MeshBvh = haylen.class('MeshBvh', Stage3D)

MeshBvh.yaw = math.rad(-35)
MeshBvh.pitch = math.rad(32)

-- The side of the square terrain in meters, and the cells along each side that the stepper offers.
MeshBvh.side = 24
MeshBvh.details = {{id = '24', text = '24 cells'}, {id = '48', text = '48 cells'}, {id = '96', text = '96 cells'}}

-- The cells of the voxel grid that the beam walks are one meter wide, and the longest beam crosses fewer cells than the boxes kept for them.
MeshBvh.cellSize = 1
MeshBvh.cellCount = 128

-- How far over the terrain the lit triangles draw, so they never fight with it for depth, and how many meters from each side the hills settle onto the plinth.
MeshBvh.overlayLift = 0.03
MeshBvh.edgeSettle = 3

function MeshBvh:enter()
    self.hills = 2.5
    self.detail = 48
    self.radius = 2
    self.probeShape = 'sphere'
    self.walking = true
    self.timings = {}
    self.laser = m.vec3(-9, 8, 7)
    self.spot = m.vec3(3, 0, -3)
    self.ball = m.vec3(4, 2.5, 3)
    self.touched = {}
    self.shownTouched = {}
    self:showScene()
    self:buildTerrain()
    self.spot = self:onTerrain(self.spot)
    local half = MeshBvh.side / 2
    self:look({bounds = m.box3d({-half, 0, -half}, {half, 6, half})})
    self:ground({size = m.vec2(MeshBvh.side, MeshBvh.side)})
    self:legend({{'bad', 'Laser'}, {'body', 'Hit triangle'}, {'accent', 'Touched'}})

    local reach = m.box3d({-12, 0, -12}, {12, 10, 12})
    self:addHandle({id = 'laser', text = 'Laser', color = Test.red, plane = 'wall', box = reach, get = function() return self.laser end, set = function(point) self.laser = point end})
    self:addHandle({id = 'spot', text = 'Spot', color = Test.accent, box = reach, get = function() return self.spot end, set = function(point) self.spot = self:onTerrain(point) end})
    self:addHandle({id = 'ball', text = 'Ball', color = Test.warm, plane = 'wall', box = reach, get = function() return self.ball end, set = function(point) self.ball = point end})
    self:frame({
        hint = 'The laser stops on the exact surface and lights the triangle it hits, the ball lights the triangles it touches and joins the closest point of the terrain, and the line from the ball to the laser turns red when a hill blocks it. Raise the hills or add detail to build the hierarchy again.',
        act = 'Aim the laser at the spot',
        code = self:source(),
        controls = {
            ui.formField{label = 'Hill height in meters', ui.slider{id = 'hills', min = 0, max = 5, step = 0.25, value = self.hills, showValue = true, decimals = 2, onChange = function(event)
                self.hills = event.value
                self:buildTerrain()
            end}},
            ui.formField{label = 'Detail', ui.stepper{id = 'detail', items = MeshBvh.details, selected = tostring(self.detail), loop = true, onChange = function(event)
                self.detail = tonumber(event.selected)
                self:buildTerrain()
            end}},
            ui.formField{label = 'Ball radius in meters', ui.slider{id = 'radius', min = 0.5, max = 4, step = 0.25, value = self.radius, showValue = true, decimals = 2, onChange = function(event) self.radius = event.value end}},
            ui.formField{label = 'Ball query', ui.stepper{id = 'probeShape', items = {{id = 'sphere', text = 'Sphere'}, {id = 'box', text = 'Box'}}, selected = self.probeShape, loop = true, onChange = function(event) self.probeShape = event.selected end}},
            ui.toggle{id = 'walk', text = 'Voxel walk of the beam', checked = self.walking, onChange = function(event) self.walking = event.checked end},
        },
    })
end

-- Makes the materials, the ball, the markers, the lines and the boxes of the voxel walk, which every terrain shares.
function MeshBvh:showScene()
    local world = self:renderWorld()
    local box = shapes.box(1)
    local sphere = shapes.sphere(1)
    self.terrainMaterial = self:material('good')
    self.touchedMaterial = self:material('accent', {opacity = 0.75, doubleSided = true})
    self.hitMaterial = self:material('body', {doubleSided = true})
    local shell = self:material('accent', {opacity = 0.16, doubleSided = true})
    self.ballShell = world:add({mesh = sphere, materials = {shell}, castsShadows = false})
    self.boxShell = world:add({mesh = box, materials = {shell}, castsShadows = false, visible = false})
    self.ballMarker = world:add({mesh = sphere, materials = {self:material('soft')}})
    self.closestMarker = world:add({mesh = sphere, materials = {self:material('accent')}})
    self.laserMarker = world:add({mesh = sphere, materials = {self:material('bad')}})
    self.beam = NavDrawing.Line(world, box, self:material('bad'), 0.06)
    self.normalLine = NavDrawing.Line(world, box, self.hitMaterial, 0.05)
    self.reachLine = NavDrawing.Line(world, box, self:material('accent'), 0.04)
    self.clearSight = NavDrawing.Line(world, box, self:material('resting'), 0.04)
    self.blockedSight = NavDrawing.Line(world, box, self:material('bad'), 0.04)
    local cellMaterial = self:material('body', {opacity = 0.14, doubleSided = true})
    self.cells = world:newInstanceList()
    self.cellMatrices = collections.newFloatBuffer(MeshBvh.cellCount * 16)
    for index = 1, MeshBvh.cellCount do
        self.cells[index] = world:add({mesh = box, materials = {cellMaterial}, castsShadows = false, visible = false})
    end
    self.shownCells = 0
end

-- The height of the hills at a point of the ground, a sum of waves from 0 up to the height of the hills, which settles to 0 within the last meters of each side, so the terrain meets the top of the plinth all around.
function MeshBvh:height(x, z)
    local broad = math.sin(x * 0.32) * math.cos(z * 0.28) * 0.6
    local ripples = math.sin(x * 0.9 + 1.3) * math.sin(z * 0.75) * 0.28
    local bumps = math.cos((x + z) * 1.7) * 0.12
    local half = MeshBvh.side / 2
    local edge = math.min(half - math.abs(x), half - math.abs(z))
    local settle = m.smoothstep(0, MeshBvh.edgeSettle, edge)
    return (broad + ripples + bumps + 1) * 0.5 * self.hills * settle
end

-- Builds the terrain of the height and the detail on screen into one buffer of positions and one of normals, draws it and builds the hierarchy over its triangles.
function MeshBvh:buildTerrain()
    local cells = self.detail
    local step = MeshBvh.side / cells
    local half = MeshBvh.side / 2
    local vertices = (cells + 1) * (cells + 1)
    local positions = collections.newFloatBuffer(vertices * 3)
    local normals = collections.newFloatBuffer(vertices * 3)
    for row = 0, cells do
        for column = 0, cells do
            local x, z = column * step - half, row * step - half
            local slopeX = (self:height(x + step, z) - self:height(x - step, z)) / (2 * step)
            local slopeZ = (self:height(x, z + step) - self:height(x, z - step)) / (2 * step)
            local normal = m.vec3(-slopeX, 1, -slopeZ):normalized()
            local first = (row * (cells + 1) + column) * 3 + 1
            positions:set(first, x, self:height(x, z), z)
            normals:set(first, normal.x, normal.y, normal.z)
        end
    end

    -- Each cell holds two triangles whose corners run counter-clockwise seen from above.
    local indices = {}
    for row = 0, cells - 1 do
        for column = 0, cells - 1 do
            local corner = row * (cells + 1) + column + 1
            local below = corner + cells + 1
            for _, index in ipairs({corner, below, below + 1, corner, below + 1, corner + 1}) do
                indices[#indices + 1] = index
            end
        end
    end
    self.indices = indices
    self.bvh = profiler.profile('build', spatial3d.newMeshBvh, positions, indices)

    local world = self:renderWorld()
    for _, instance in ipairs({self.terrain, self.touchedOverlay, self.hitOverlay}) do
        world:remove(instance)
    end
    local lifted = m.compose({0, MeshBvh.overlayLift, 0})
    self.terrain = world:add({mesh = graphics3d.newMesh({positions = positions, normals = normals, indices = indices}), materials = {self.terrainMaterial}})
    self.touchedMesh = graphics3d.newMesh({positions = positions, normals = normals, indices = indices, dynamic = true})
    self.touchedOverlay = world:add({mesh = self.touchedMesh, materials = {self.touchedMaterial}, transform = lifted, castsShadows = false, visible = false})
    self.hitMesh = graphics3d.newMesh({positions = positions, normals = normals, indices = {1, 2, 3}, dynamic = true})
    self.hitOverlay = world:add({mesh = self.hitMesh, materials = {self.hitMaterial}, transform = lifted, castsShadows = false, visible = false})
    self.shownTouched = {}
    self.shownHit = nil
    self.spot = self:onTerrain(self.spot)
end

-- The point of the terrain under a point, found by a ray straight down onto the hierarchy.
function MeshBvh:onTerrain(point)
    local hit = self.bvh:raycast(m.ray3d({point.x, 50, point.z}, -m.up()))
    if hit then
        return hit.point
    end
    return m.vec3(point.x, 0, point.z)
end

-- Puts the corners of the triangles of the list into the overlay mesh and draws only them, so one mesh shows any set of triangles of the terrain.
function MeshBvh:showTriangles(mesh, overlay, triangles)
    if #triangles == 0 then
        overlay.visible = false
        return
    end
    local corners = {}
    for _, triangle in ipairs(triangles) do
        local first = triangle * 3 - 2
        corners[#corners + 1] = self.indices[first]
        corners[#corners + 1] = self.indices[first + 1]
        corners[#corners + 1] = self.indices[first + 2]
    end
    mesh:updateIndices(corners)
    mesh.drawRange = {firstIndex = 1, indexCount = #corners}
    overlay.visible = true
end

-- Whether two lists of triangles hold the same triangles in the same order.
function MeshBvh.same(first, second)
    if #first ~= #second then
        return false
    end
    for index = 1, #first do
        if first[index] ~= second[index] then
            return false
        end
    end
    return true
end

-- Casts the laser and the ball onto the hierarchy and returns what they found.
function MeshBvh:ask()
    local found = {}
    found.hit = self.bvh:raycast(m.ray3d(self.laser, self.spot - self.laser))
    found.blocked = self.bvh:intersects(m.ray3dBetween(self.ball, self.laser))
    found.closest = self.bvh:closestPoint(self.ball)
    if self.probeShape == 'sphere' then
        found.touched = self.bvh:querySphere(m.sphere3d(self.ball, self.radius), self.touched)
    else
        local size = self.radius * 2
        found.touched = self.bvh:queryBox(m.box3dFromCenter(self.ball, {size, size, size}), self.touched)
    end
    local reach = found.hit and found.hit.point or self.spot
    if self.walking then
        found.cells = spatial3d.traverseGrid(self.laser, reach, MeshBvh.cellSize)
    end
    found.reach = reach
    return found
end

-- Shows the boxes of the cells that the beam crosses, placed in one call.
function MeshBvh:showCells(cells)
    local count = cells and math.min(#cells, MeshBvh.cellCount) or 0
    for index = 1, count do
        local cell = cells[index]
        local size = MeshBvh.cellSize * 0.96
        local x, y, z = (cell.x + 0.5) * MeshBvh.cellSize, (cell.y + 0.5) * MeshBvh.cellSize, (cell.z + 0.5) * MeshBvh.cellSize
        self.cellMatrices:set((index - 1) * 16 + 1, size, 0, 0, 0, 0, size, 0, 0, 0, 0, size, 0, x, y, z, 1)
    end
    if count > 0 then
        self:renderWorld():setTransforms(self.cells, self.cellMatrices)
    end
    for index = math.min(count, self.shownCells) + 1, math.max(count, self.shownCells) do
        self.cells[index].visible = index <= count
    end
    self.shownCells = count
end

-- Shows the beam with the normal of its hit, the ball with its line of sight and its closest point, and lights the triangles they found.
function MeshBvh:show(found)
    self.laserMarker.transform = m.compose(self.laser, nil, {0.25, 0.25, 0.25})
    self.ballMarker.transform = m.compose(self.ball, nil, {0.18, 0.18, 0.18})
    local diameter = self.radius * 2
    self.ballShell.visible = self.probeShape == 'sphere'
    self.boxShell.visible = self.probeShape == 'box'
    self.ballShell.transform = m.compose(self.ball, nil, {self.radius, self.radius, self.radius})
    self.boxShell.transform = m.compose(self.ball, nil, {diameter, diameter, diameter})
    self.beam:show({self.laser, found.reach})
    if found.hit then
        self.normalLine:show({found.hit.point, found.hit.point + found.hit.normal * 1.5})
    else
        self.normalLine:hide()
    end
    if found.closest then
        self.closestMarker.visible = true
        self.closestMarker.transform = m.compose(found.closest.point, nil, {0.15, 0.15, 0.15})
        self.reachLine:show({self.ball, found.closest.point})
    else
        self.closestMarker.visible = false
        self.reachLine:hide()
    end
    local sight, other = self.clearSight, self.blockedSight
    if found.blocked then
        sight, other = other, sight
    end
    sight:show({self.ball, self.laser})
    other:hide()

    local hitTriangle = found.hit and found.hit.triangle
    if hitTriangle ~= self.shownHit then
        self.shownHit = hitTriangle
        self:showTriangles(self.hitMesh, self.hitOverlay, hitTriangle and {hitTriangle} or {})
    end
    if not MeshBvh.same(found.touched, self.shownTouched) then
        self.shownTouched = {table.unpack(found.touched)}
        self:showTriangles(self.touchedMesh, self.touchedOverlay, found.touched)
    end
    self:showCells(found.cells)
end

-- A tap or the action button aims the laser where the ray of the screen meets the terrain, found by the same hierarchy.
function MeshBvh:act(ray)
    local hit = self.bvh:raycast(ray)
    if hit then
        self.spot = hit.point
    end
end

-- The calls with the laser, the spot, the ball and the radius on screen.
function MeshBvh:source()
    local vector = MeshBvh.vector
    local probe = self.probeShape == 'sphere' and string.format('terrain:querySphere(m.sphere3d(ball, %.2f), results)', self.radius) or string.format('terrain:queryBox(m.box3dFromCenter(ball, {%.1f, %.1f, %.1f}), results)', self.radius * 2, self.radius * 2, self.radius * 2)
    local lines = {
        string.format('local terrain = spatial3d.newMeshBvh(positions, indices) -- %d triangles', self.bvh.triangleCount),
        string.format('local hit = terrain:raycast(m.ray3d(%s, spot - laser))', vector(self.laser)),
        string.format('local blocked = terrain:intersects(m.ray3dBetween(%s, laser))', vector(self.ball)),
        'local closest = terrain:closestPoint(ball)',
        probe,
    }
    if self.walking then
        lines[#lines + 1] = string.format('local cells = spatial3d.traverseGrid(laser, hit.point, %d)', MeshBvh.cellSize)
    end
    return table.concat(lines, '\n')
end

-- A point written as the list of its three numbers.
function MeshBvh.vector(point)
    return string.format('{%.1f, %.1f, %.1f}', point.x, point.y, point.z)
end

function MeshBvh:showCode()
    local source = self:source()
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function MeshBvh:update(dt)
    MeshBvh.super.update(self, dt)
    local found = profiler.profile('queries', self.ask, self)
    self:show(found)
    self:showCode()
    local hit = found.hit and string.format('hits triangle %d at %.1f m', found.hit.triangle, found.hit.distance) or 'misses'
    local closest = found.closest and string.format('%.2f m', found.closest.distance) or 'none'
    local cells = found.cells and string.format(', crosses %d cells', #found.cells) or ''
    local sight = found.blocked and 'blocked' or 'clear'
    self:status(string.format('%d triangles, %d nodes, built in %.1f ms. Laser %s%s. Ball touches %d, closest %s, sight %s. Queries %.3f ms.', self.bvh.triangleCount, self.bvh.nodeCount, NavDrawing.timing(self.timings, 'build'), hit, cells, #found.touched, closest, sight, NavDrawing.timing(self.timings, 'queries')))
end

return MeshBvh
