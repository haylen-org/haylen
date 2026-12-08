-- The spatial structures of 3D: three hundred boxes of many sizes floating over a floor, stored in the structure that the person picks, a spatial hash, a loose octree, a tree of boxes, a bounding volume hierarchy or a k-d tree, and asked by the query that the person picks, a box, a sphere, the frustum of a small camera, a ray or the nearest boxes. The person drags the probe and the point it aims at, sets the size of the query and how many it finds, and lets the boxes drift, which every structure follows. The boxes that the query finds light up. The code card shows the calls with the values on screen.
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

local SpatialStructures = haylen.class('SpatialStructures', Stage3D)

SpatialStructures.yaw = math.rad(-30)
SpatialStructures.pitch = math.rad(30)

SpatialStructures.structures = {{id = 'hashGrid', text = 'Spatial hash'}, {id = 'octree', text = 'Octree'}, {id = 'aabbTree', text = 'AABB tree'}, {id = 'bvh', text = 'BVH'}, {id = 'kdTree', text = 'K-d tree'}}
SpatialStructures.queries = {{id = 'box', text = 'Box'}, {id = 'sphere', text = 'Sphere'}, {id = 'frustum', text = 'Frustum'}, {id = 'ray', text = 'Ray'}, {id = 'nearest', text = 'Nearest'}}

-- The space the boxes float in, how many there are and the seed they scatter from.
SpatialStructures.space = m.box({-10, 0.2, -10}, {10, 6, 10})
SpatialStructures.itemCount = 300
SpatialStructures.seed = 5

-- The angle and the shape of the view of the small camera whose frustum the query takes.
SpatialStructures.fieldOfView = math.rad(40)
SpatialStructures.aspect = 1.5
SpatialStructures.nearPlane = 0.3

-- The colors of the boxes and of what the query finds, in sRGB.
SpatialStructures.plain = {r = 1, g = 1, b = 1, a = 1}
SpatialStructures.found = {r = 1, g = 0.5, b = 0.15, a = 1}

function SpatialStructures:enter()
    self.structureKind = 'bvh'
    self.query = 'sphere'
    self.size = 3
    self.limit = 8
    self.drifting = false
    self.clock = 0
    self.timings = {}
    self.probe = m.vec3(-3, 3, 2)
    self.aim = m.vec3(6, 3, -4)
    self.answers = {}
    self.lit = {}
    self:showItems()
    self:makeStructure()
    self.orbit:frame(m.box({-10, 0, -10}, {10, 6, 10}))

    self:addHandle({id = 'probe', text = 'Probe', color = Test.warm, box = m.box({-10, 0.5, -10}, {10, 6, 10}), get = function() return self.probe end, set = function(point) self.probe = point end})
    self:addHandle({id = 'aim', text = 'Aim', color = Test.accent, box = m.box({-10, 0.5, -10}, {10, 6, 10}), get = function() return self.aim end, set = function(point) self.aim = point end})
    self:frame({
        hint = 'Every structure finds the same boxes, and the k-d tree keeps a sphere around each box, so it finds a few more. They differ in how fast they move entries and answer queries, which the status line times. The frustum and the ray look from the probe toward the aim, the box and the sphere stand around the probe, and the nearest boxes join the probe with lines.',
        act = 'Move the probe to the spot',
        code = self:source(),
        controls = {
            ui.formField{label = 'Structure', ui.stepper{id = 'structure', items = SpatialStructures.structures, selected = self.structureKind, wrap = true, onChange = function(event)
                self.structureKind = event.value
                self:makeStructure()
            end}},
            ui.formField{label = 'Query', ui.stepper{id = 'query', items = SpatialStructures.queries, selected = self.query, wrap = true, onChange = function(event) self.query = event.value end}},
            ui.formField{label = 'Size in meters', ui.slider{id = 'size', min = 0.5, max = 10, step = 0.5, value = self.size, showValue = true, decimals = 1, onChange = function(event) self.size = event.value end}},
            ui.formField{label = 'Nearest and ray hits', ui.slider{id = 'limit', min = 1, max = 20, step = 1, value = self.limit, showValue = true, decimals = 0, onChange = function(event) self.limit = event.value end}},
            ui.toggle{id = 'drift', text = 'Boxes drift', checked = self.drifting, onChange = function(event) self.drifting = event.checked end},
        },
    })
end

-- Scatters the boxes and draws them, and makes the shapes that show the query.
function SpatialStructures:showItems()
    local world = self:renderWorld()
    local box = shapes.box(1)
    world:add({mesh = shapes.floor(24), materials = {NavDrawing.material(NavDrawing.colors.ground, {roughness = 0.95})}})
    local random = m.random(SpatialStructures.seed)
    local space = SpatialStructures.space
    local palette = {{r = 0.62, g = 0.8, b = 1, a = 1}, {r = 0.8, g = 0.7, b = 1, a = 1}, {r = 0.7, g = 0.95, b = 0.8, a = 1}}
    local materials = {}
    for index, color in ipairs(palette) do
        materials[index] = NavDrawing.material(color, {roughness = 0.6})
    end
    self.items = {}
    self.instances = {}
    self.bounds = collections.newFloatBuffer(SpatialStructures.itemCount * 6)
    self.spheres = collections.newFloatBuffer(SpatialStructures.itemCount * 4)
    self.matrices = collections.newFloatBuffer(SpatialStructures.itemCount * 16)
    for index = 1, SpatialStructures.itemCount do
        local center = random:inBox(space)
        local item = {
            x = center.x, y = center.y, z = center.z, homeY = center.y,
            width = random:range(0.2, 1), height = random:range(0.2, 1), depth = random:range(0.2, 1),
            phase = random:range(0, math.pi * 2),
        }
        item.instance = world:add({mesh = box, materials = {materials[index % 3 + 1]}})
        self.matrices:set((index - 1) * 16 + 1, item.width, 0, 0, 0, 0, item.height, 0, 0, 0, 0, item.depth, 0, item.x, item.y, item.z, 1)
        self.items[index] = item
        self.instances[index] = item.instance
    end
    world:setTransforms(self.instances, self.matrices)
    self:writeBounds()

    local unlit = {model = 'unlit', doubleSided = true}
    local shell = NavDrawing.material({r = 1, g = 0.79, b = 0.24, a = 0.18}, unlit)
    self.boxShape = world:add({mesh = box, materials = {shell}, castsShadows = false, visible = false})
    self.sphereShape = world:add({mesh = shapes.sphere(1), materials = {shell}, castsShadows = false, visible = false})
    local edge = NavDrawing.material({r = 1, g = 0.79, b = 0.24, a = 1}, {model = 'unlit'})
    self.edges = {}
    for index = 1, 20 do
        self.edges[index] = NavDrawing.Line(world, box, edge, 0.05)
    end
    self.probeMarker = world:add({mesh = shapes.sphere(0.2), materials = {NavDrawing.material(NavDrawing.colors.path)}})
end

-- Writes the box of every item and the sphere around it into the buffers that the structures read in one call.
function SpatialStructures:writeBounds()
    for index, item in ipairs(self.items) do
        local halfWidth, halfHeight, halfDepth = item.width / 2, item.height / 2, item.depth / 2
        local radius = math.sqrt(halfWidth * halfWidth + halfHeight * halfHeight + halfDepth * halfDepth)
        self.bounds:set((index - 1) * 6 + 1, item.x - halfWidth, item.y - halfHeight, item.z - halfDepth, item.x + halfWidth, item.y + halfHeight, item.z + halfDepth)
        self.spheres:set((index - 1) * 4 + 1, item.x, item.y, item.z, radius)
    end
end

-- Makes the structure on screen and stores every item in one call, a k-d tree by the sphere around each box.
function SpatialStructures:makeStructure()
    local kind = self.structureKind
    if kind == 'hashGrid' then
        self.structure = spatial3d.newHashGrid(1.5)
    elseif kind == 'octree' then
        self.structure = spatial3d.newOctree(m.box({-11, 0, -11}, {11, 7, 11}), {maxEntries = 8})
    elseif kind == 'aabbTree' then
        self.structure = spatial3d.newAabbTree(0.1)
    elseif kind == 'bvh' then
        self.structure = spatial3d.newBvh()
    else
        self.structure = spatial3d.newKdTree()
    end
    self:store()
end

-- Stores or moves every item, then builds a hierarchy or a k-d tree again and fits a hierarchy whose entries only moved.
function SpatialStructures:store()
    local kind = self.structureKind
    local fresh = self.structure.size == 0
    self.structure:setAll(self.items, kind == 'kdTree' and self.spheres or self.bounds)
    if kind == 'bvh' and fresh then
        self.structure:build()
    elseif kind == 'bvh' then
        self.structure:refit()
    elseif kind == 'kdTree' then
        self.structure:build()
    end
end

-- The items drift up and down around their homes, every box on screen moves in one call, and the structure follows them.
function SpatialStructures:drift(dt)
    self.clock = self.clock + dt
    for index, item in ipairs(self.items) do
        item.y = item.homeY + math.sin(self.clock * 1.5 + item.phase) * 0.6
        self.matrices:set((index - 1) * 16 + 14, item.y)
    end
    self:renderWorld():setTransforms(self.instances, self.matrices)
    self:writeBounds()
    profiler.profile('store', self.store, self)
end

-- The frustum of the small camera at the probe that looks at the aim, out to the size on screen.
function SpatialStructures:frustum()
    local projection = m.perspective({fieldOfView = SpatialStructures.fieldOfView, aspect = SpatialStructures.aspect, nearPlane = SpatialStructures.nearPlane, farPlane = self.size + SpatialStructures.nearPlane})
    return m.frustum(projection * m.lookAt(self.probe, self.aim))
end

-- Runs the query on screen into the reused list of results and returns the hits of a ray when the query is a ray.
function SpatialStructures:ask()
    local query = self.query
    if query == 'box' then
        return self.structure:query(m.boxFromCenter(self.probe, {self.size, self.size, self.size}), self.answers)
    elseif query == 'sphere' then
        return self.structure:querySphere(m.sphere(self.probe, self.size), self.answers)
    elseif query == 'frustum' then
        return self.structure:queryFrustum(self:frustum(), self.answers)
    elseif query == 'ray' then
        local hits = self.structure:raycast(m.ray3d(self.probe, self.aim - self.probe), self.limit)
        self.hits = hits
        for index, hit in ipairs(hits) do
            self.answers[index] = hit.value
        end
        for index = #hits + 1, #self.answers do
            self.answers[index] = nil
        end
        return self.answers
    end
    return self.structure:kNearest(self.probe, self.limit, math.huge, self.answers)
end

-- Lights the items that the query found and puts the others back to their plain color, touching only the items that changed.
function SpatialStructures:light(found)
    local now = {}
    for _, item in ipairs(found) do
        now[item] = true
        if not self.lit[item] then
            item.instance.tint = SpatialStructures.found
        end
    end
    for item in pairs(self.lit) do
        if not now[item] then
            item.instance.tint = SpatialStructures.plain
        end
    end
    self.lit = now
end

-- Shows the shape of the query: the box or the sphere around the probe, the edges of the frustum, the ray to its last hit or the lines to the nearest boxes.
function SpatialStructures:showQuery(found)
    local query = self.query
    self.boxShape.visible = query == 'box'
    self.sphereShape.visible = query == 'sphere'
    self.boxShape.transform = m.compose(self.probe, nil, {self.size, self.size, self.size})
    self.sphereShape.transform = m.compose(self.probe, nil, {self.size, self.size, self.size})
    self.probeMarker.transform = m.compose(self.probe)
    local segments = {}
    if query == 'frustum' then
        segments = self:frustumEdges()
    elseif query == 'ray' then
        local last = self.hits[#self.hits]
        local reach = last and last.point or self.probe + (self.aim - self.probe):normalized() * 30
        segments[1] = {self.probe, reach}
    elseif query == 'nearest' then
        for index, item in ipairs(found) do
            segments[index] = {self.probe, m.vec3(item.x, item.y, item.z)}
        end
    end
    for index, line in ipairs(self.edges) do
        if segments[index] then
            line:show(segments[index])
        else
            line:hide()
        end
    end
end

-- The twelve edges of the frustum of the small camera, from the corners of its near and far planes.
function SpatialStructures:frustumEdges()
    local forward = (self.aim - self.probe):normalized()
    local right = forward:cross(m.up()):normalized()
    local up = right:cross(forward)
    local tangent = math.tan(SpatialStructures.fieldOfView / 2)
    local corners = {}
    for _, distance in ipairs({SpatialStructures.nearPlane, SpatialStructures.nearPlane + self.size}) do
        local height = distance * tangent
        local width = height * SpatialStructures.aspect
        local middle = self.probe + forward * distance
        corners[#corners + 1] = {middle - right * width - up * height, middle + right * width - up * height, middle + right * width + up * height, middle - right * width + up * height}
    end
    local edges = {}
    for corner = 1, 4 do
        local following = corner % 4 + 1
        edges[#edges + 1] = {corners[1][corner], corners[1][following]}
        edges[#edges + 1] = {corners[2][corner], corners[2][following]}
        edges[#edges + 1] = {corners[1][corner], corners[2][corner]}
    end
    return edges
end

-- A tap or the action button moves the probe where the ray meets the floor, at the height it floats at.
function SpatialStructures:act(ray)
    local hit = ray:cast(m.planeFromPoint(m.up(), m.vec3(0, self.probe.y, 0)))
    if hit then
        self.probe = m.vec3(m.clamp(hit.point.x, -10, 10), self.probe.y, m.clamp(hit.point.z, -10, 10))
    end
end

-- The calls with the structure, the query and its values on screen.
function SpatialStructures:source()
    local makers = {
        hashGrid = 'local structure = spatial3d.newHashGrid(1.5)',
        octree = 'local structure = spatial3d.newOctree(m.box({-11, 0, -11}, {11, 7, 11}), {maxEntries = 8})',
        aabbTree = 'local structure = spatial3d.newAabbTree(0.1)',
        bvh = 'local structure = spatial3d.newBvh()',
        kdTree = 'local structure = spatial3d.newKdTree()',
    }
    local probe = string.format('m.vec3(%.1f, %.1f, %.1f)', self.probe.x, self.probe.y, self.probe.z)
    local queries = {
        box = string.format('structure:query(m.boxFromCenter(%s, {%.1f, %.1f, %.1f}), results)', probe, self.size, self.size, self.size),
        sphere = string.format('structure:querySphere(m.sphere(%s, %.1f), results)', probe, self.size),
        frustum = string.format('structure:queryFrustum(m.frustum(projection * m.lookAt(%s, aim)), results)', probe),
        ray = string.format('local hits = structure:raycast(m.ray3d(%s, aim - probe), %d)', probe, self.limit),
        nearest = string.format('structure:kNearest(%s, %d, math.huge, results)', probe, self.limit),
    }
    local lines = {makers[self.structureKind]}
    if self.structureKind == 'kdTree' then
        lines[#lines + 1] = 'structure:setAll(items, spheres)'
        lines[#lines + 1] = 'structure:build()'
    else
        lines[#lines + 1] = 'structure:setAll(items, bounds)'
    end
    if self.structureKind == 'bvh' then
        lines[#lines + 1] = self.drifting and 'structure:refit()' or 'structure:build()'
    end
    lines[#lines + 1] = queries[self.query]
    return table.concat(lines, '\n')
end

function SpatialStructures:showCode()
    local source = self:source()
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

-- A short name of the shape of the structure, such as the height of a tree or its count of nodes.
function SpatialStructures:shape()
    local structure, kind = self.structure, self.structureKind
    if kind == 'hashGrid' then
        return string.format('cells of %.1f m', structure.cellSize)
    elseif kind == 'octree' then
        return string.format('%d nodes', structure.nodeCount)
    elseif kind == 'aabbTree' then
        return string.format('height %d', structure.height)
    elseif kind == 'bvh' then
        return string.format('%d nodes, depth %d', structure.nodeCount, structure.depth)
    end
    return 'built'
end

function SpatialStructures:update(dt)
    SpatialStructures.super.update(self, dt)
    if self.drifting then
        self:drift(dt)
    end
    local found = profiler.profile('query', self.ask, self)
    self:light(found)
    self:showQuery(found)
    self:showCode()
    local store = self.drifting and string.format(', moved in %.2f ms', NavDrawing.timing(self.timings, 'store')) or ''
    self:status(string.format('%s of %d boxes, %s%s. %s finds %d in %.3f ms.', SpatialStructures.textOf(SpatialStructures.structures, self.structureKind), self.structure.size, self:shape(), store, SpatialStructures.textOf(SpatialStructures.queries, self.query), #found, NavDrawing.timing(self.timings, 'query')))
end

-- The text of an item of a list by its id.
function SpatialStructures.textOf(items, id)
    for _, item in ipairs(items) do
        if item.id == id then
            return item.text
        end
    end
end

return SpatialStructures
