-- Areas and filters of a navigation mesh: a field of grass with a road, a pond and a door in a wall, whose areas color the mesh, and the paths of three filters between a start and a goal that the person drags or taps. The shortest path weighs every area alike, the walker pays the costs of grass and water that the person sets, and the cart keeps to the road. Locking the door excludes its area from the shortest path and the walker, so they go around. The code card shows the calls with the values on screen.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')
local spatial3d = require('haylen.spatial3d')
local ui = require('haylen.ui')

local NavDrawing = require('categories.navigation.nav-drawing')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local AreasFilters = haylen.class('AreasFilters', Stage3D)

AreasFilters.yaw = math.rad(-10)
AreasFilters.pitch = math.rad(55)

-- The field, the two parts of the wall around the doorway, and the outlines of the road, the pond and the doorway, in meters.
AreasFilters.field = {-12, -8, 12, 8}
AreasFilters.walls = {
    {center = {0, 1, -7}, half = {0.25, 1, 1}},
    {center = {0, 1, 0.5}, half = {0.25, 1, 4.5}},
}
AreasFilters.volumes = {
    {area = 'road', outline = {-12, 5.5, 12, 7.5}},
    {area = 'water', outline = {3, -3, 9, 3}},
    {area = 'door', outline = {-1, -6, 1, -4}},
}

-- The name of the palette of the stage that paints each area on the mesh, with its opacity, and each path.
AreasFilters.areaPaints = {
    grass = {name = 'good', opacity = 0.55},
    road = {name = 'scenery', opacity = 0.75},
    water = {name = 'water', opacity = 0.75},
    door = {name = 'wood', opacity = 0.85},
}
AreasFilters.routes = {
    {key = 'shortest', text = 'Shortest', paint = 'metal'},
    {key = 'walker', text = 'Walker', paint = 'accent'},
    {key = 'cart', text = 'Cart', paint = 'soft'},
}

-- How far from the road the cart looks for it, from the start and the goal.
AreasFilters.roadReach = {14, 2, 14}

function AreasFilters:enter()
    self.costs = {grass = 3, water = 6}
    self.locked = false
    self.start = m.vec3(-9, 0, -5)
    self.goal = m.vec3(10.5, 0, 0.5)
    self:showLevel()
    self:makeFilters()
    self:plan()
    self:look({bounds = m.box3d({-12, 0, -8}, {12, 2, 8})})
    self:ground({size = m.vec2(24, 16)})
    self:label({text = 'Road', at = m.vec3(-6, 0, 6.5), size = 1})
    self:label({text = 'Pond', at = m.vec3(6, 0, 0), size = 3})
    self:label({text = 'Door', at = m.vec3(0, 2, -5), size = 1})
    self:legend({{'metal', 'Shortest'}, {'accent', 'Walker'}, {'soft', 'Cart'}})

    local reach = m.box3d({-12, 0, -8}, {12, 0, 8})
    self:addHandle({id = 'start', text = 'Start', color = Test.green, box = reach, get = function() return self.start end, set = function(point) self:moveEnd('start', point) end})
    self:addHandle({id = 'goal', text = 'Goal', color = Test.red, box = reach, get = function() return self.goal end, set = function(point) self:moveEnd('goal', point) end})
    self:frame({
        hint = 'The mesh shows its areas: green grass, a gray road, a blue pond and the brown doorway. The white path weighs every area alike, the yellow walker pays the costs you set for grass and water, and the violet cart keeps to the road.',
        act = 'Put the goal where the view meets the mesh',
        code = self:source(),
        controls = {
            ui.formField{label = 'Cost of grass', ui.slider{id = 'grass', min = 1, max = 10, step = 0.5, value = self.costs.grass, showValue = true, decimals = 1, onChange = function(event) self:setCost('grass', event.value) end}},
            ui.formField{label = 'Cost of water', ui.slider{id = 'water', min = 1, max = 10, step = 0.5, value = self.costs.water, showValue = true, decimals = 1, onChange = function(event) self:setCost('water', event.value) end}},
            ui.toggle{id = 'locked', text = 'Lock the door', checked = self.locked, onChange = function(event) self:lock(event.checked) end},
        },
    })
end

-- Draws the wall of the field on the plinth of the stage, whose top is the field, and bakes the field with an area for the grass and a volume for each other area, and colors the mesh by the area under each of its triangles.
function AreasFilters:showLevel()
    local world = self:renderWorld()
    local geometry = navigation3d.newSourceGeometry()
    local box = shapes.box(1)
    local field = AreasFilters.field
    local corners = {m.vec3(field[1], 0, field[2]), m.vec3(field[1], 0, field[4]), m.vec3(field[3], 0, field[4]), m.vec3(field[3], 0, field[2])}
    geometry:addMesh(corners, {1, 2, 3, 1, 3, 4}, {area = 'grass'})
    local stone = self:material('stone')
    for _, wall in ipairs(AreasFilters.walls) do
        NavDrawing.block(world, box, stone, wall.center, wall.half, geometry)
    end
    for _, volume in ipairs(AreasFilters.volumes) do
        local outline = volume.outline
        geometry:addVolume({m.vec3(outline[1], 0, outline[2]), m.vec3(outline[1], 0, outline[4]), m.vec3(outline[3], 0, outline[4]), m.vec3(outline[3], 0, outline[2])}, -1, 1, {area = volume.area})
    end
    self.door = world:add({mesh = box, materials = {self:material('wood')}, transform = m.compose({0, 1, -5}, nil, {0.3, 2, 2}), visible = false})

    self.mesh = navigation3d.buildNavMesh(geometry, {agentRadius = 0.4, tileSize = 16})
    self:showAreas(world)
    self.picker = spatial3d.newMeshBvh(self.mesh:triangles())
    self.lines = {}
    for _, route in ipairs(AreasFilters.routes) do
        self.lines[route.key] = NavDrawing.Line(world, box, self:material(route.paint), 0.12)
    end
    local ball = shapes.sphere(0.3)
    self.startMarker = world:add({mesh = ball, materials = {self:material('good')}})
    self.goalMarker = world:add({mesh = ball, materials = {self:material('bad')}})
end

-- Sorts the triangles of the mesh by the area that the mesh answers at the middle of each one, into one submesh for each area with the color of the area.
function AreasFilters:showAreas(world)
    local triangles = self.mesh:triangles()
    local buckets = {}
    for index = 0, #triangles // 9 - 1 do
        local x1, y1, z1, x2, y2, z2, x3, y3, z3 = triangles:get(index * 9 + 1, 9)
        local middle = m.vec3((x1 + x2 + x3) / 3, (y1 + y2 + y3) / 3, (z1 + z2 + z3) / 3)
        local spot = self.mesh:findNearest(middle, {searchExtents = {0.2, 0.5, 0.2}})
        local area = spot and spot.area or 'grass'
        local bucket = buckets[area] or {}
        buckets[area] = bucket
        bucket[#bucket + 1] = {m.vec3(x1, y1, z1), m.vec3(x2, y2, z2), m.vec3(x3, y3, z3)}
    end
    local positions, submeshes, materials = {}, {}, {}
    for _, area in ipairs(self.mesh.areas) do
        local bucket = buckets[area] or {}
        local first = #positions + 1
        for _, triangle in ipairs(bucket) do
            for _, corner in ipairs(triangle) do
                positions[#positions + 1] = corner
            end
        end
        if #bucket > 0 then
            local paint = AreasFilters.areaPaints[area]
            materials[#materials + 1] = self:material(paint.name, {opacity = paint.opacity, doubleSided = true})
            submeshes[#submeshes + 1] = {firstIndex = first, indexCount = #positions - first + 1, material = #materials}
        end
    end
    local indices = {}
    for index = 1, #positions do
        indices[index] = index
    end
    local mesh = graphics3d.newMesh({positions = positions, indices = indices, submeshes = submeshes, indexType = 'uint32'})
    world:add({mesh = mesh, materials = materials, transform = m.compose({0, NavDrawing.lift, 0}), castsShadows = false})
end

-- The filters of the three paths, made again whenever a cost or the door changes. The cart crosses no area but the road.
function AreasFilters:makeFilters()
    local excluded = self.locked and {'door'} or {}
    self.filters = {
        shortest = self.mesh:newFilter({excluded = excluded}),
        walker = self.mesh:newFilter({costs = {grass = self.costs.grass, water = self.costs.water}, excluded = excluded}),
        cart = self.mesh:newFilter({excluded = {'grass', 'water', 'door'}}),
    }
end

function AreasFilters:moveEnd(key, point)
    local spot = self.mesh:findNearest(point)
    self[key] = spot and spot.position or point
    self:plan()
end

-- Plans the path of every filter, the cart from the road closest to the start to the road closest to the goal.
function AreasFilters:plan()
    self.paths = {}
    for _, route in ipairs(AreasFilters.routes) do
        local filter = self.filters[route.key]
        local from, to = self.start, self.goal
        if route.key == 'cart' then
            local first = self.mesh:findNearest(self.start, {filter = filter, searchExtents = AreasFilters.roadReach})
            local last = self.mesh:findNearest(self.goal, {filter = filter, searchExtents = AreasFilters.roadReach})
            from, to = first and first.position, last and last.position
        end
        local path = from and to and self.mesh:findPath(from, to, {filter = filter}) or nil
        if path and path.status == 'outside' then
            path = nil
        end
        self.paths[route.key] = path
        if path then
            self.lines[route.key]:show(path.points)
        else
            self.lines[route.key]:hide()
        end
    end
    self.startMarker.transform = m.compose(self.start + m.vec3(0, 0.3, 0))
    self.goalMarker.transform = m.compose(self.goal + m.vec3(0, 0.3, 0))
end

function AreasFilters:setCost(area, value)
    self.costs[area] = value
    self:makeFilters()
    self:plan()
end

function AreasFilters:lock(locked)
    self.locked = locked
    self.door.visible = locked
    self:makeFilters()
    self:plan()
end

function AreasFilters:act(ray)
    local hit = self.picker:raycast(ray)
    if hit then
        self:moveEnd('goal', hit.point)
    end
end

-- The calls with the costs and the door on screen.
function AreasFilters:source()
    local excluded = self.locked and ", excluded = {'door'}" or ''
    local lines = {
        "level:addVolume(pond, -1, 1, {area = 'water'})",
        "level:addVolume(doorway, -1, 1, {area = 'door'})",
        string.format('local walker = mesh:newFilter({costs = {grass = %.1f, water = %.1f}%s})', self.costs.grass, self.costs.water, excluded),
        "local cart = mesh:newFilter({excluded = {'grass', 'water', 'door'}})",
        'local path = mesh:findPath(start, goal, {filter = walker})',
    }
    return table.concat(lines, '\n')
end

function AreasFilters:showCode()
    local source = self:source()
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function AreasFilters:update(dt)
    AreasFilters.super.update(self, dt)
    self:showCode()
    local parts = {}
    for _, route in ipairs(AreasFilters.routes) do
        local path = self.paths[route.key]
        if path then
            parts[#parts + 1] = string.format('%s %.1f m%s', route.text, path.length, path.status == 'partial' and ' partial' or '')
        else
            parts[#parts + 1] = route.text .. ' has no path'
        end
    end
    self:status(table.concat(parts, ', ') .. '.')
end

return AreasFilters
