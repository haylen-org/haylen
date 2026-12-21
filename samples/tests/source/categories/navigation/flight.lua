-- A bird and a fish in a navigation volume on the stage: the bird flies over the ridge and around the floating rock and never dives into the pond, and the fish swims only in the water, with the cells of the volume on request. The world is many times wider than the agents, so a marker of a fixed size on the screen shows the bird and the fish at a glance, and labels name them beside their markers. The volume is thin across the view, so the goal moves on its middle plane, where a tap or the action puts it too.
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')
local profiler = require('haylen.debug')
local ui = require('haylen.ui')

local NavDrawing = require('categories.navigation.nav-drawing')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local Flight = haylen.class('Flight', Stage3D)

Flight.yaw = math.rad(-12)
Flight.pitch = math.rad(25)

-- The world in meters: the ground, two walls of the ridge, the tall rock, the floating rock, the pond and the bounds of the volume. The plinth of the stage draws the ground, which the volume still takes.
Flight.boxes = {
    {center = {0, -0.5, 0}, half = {40, 0.5, 3}},
    {center = {-35, 7, 0}, half = {1, 7, 3}},
    {center = {-7, 7, 0}, half = {1, 7, 3}},
    {center = {6, 15, 0}, half = {2, 15, 3}},
    {center = {21, 20, 0}, half = {5, 2, 3}},
}
Flight.pond = {-34, -8, 10}
Flight.bounds = {{-38, 0, -1.5}, {38, 36, 1.5}}

-- The goal that the bird and the fish head for as the test opens, under the surface of the pond, so the fish swims to it and the bird waits over the water.
Flight.firstGoal = m.vec3(-14, 8, 0)

-- How far around the goal the agents look for a cell they may enter.
Flight.searchExtents = {3, 3, 3}

-- The width of the line of a path, the radius of an agent and the room around an agent that its label keeps clear of, about the size of its marker on the screen, in meters, and the radius of the marker on the screen with the width of its rim, in points.
Flight.pathWidth = 0.36
Flight.agentRadius = 0.6
Flight.labelRoom = 1.5
Flight.markerRadius = 9
Flight.markerRim = 2.5

function Flight:enter()
    self.smooth = true
    self.timings = {}
    self.bird = {position = m.vec3(-26, 24, 0), corner = 1, speed = 9, color = 'accent'}
    self.fish = {position = m.vec3(-24, 4, 0), corner = 1, speed = 5, color = 'soft'}
    self:bake()
    self:showWorld()
    self:plan(Flight.firstGoal)
    self:look({bounds = m.box3d(Flight.bounds[1], Flight.bounds[2])})
    self:ground({size = m.vec2(80, 8)})
    self:legend({{'accent', 'Bird'}, {'soft', 'Fish'}, {'water', 'Water'}})
    self:addHandle({id = 'goal', text = 'Goal', color = Test.red, plane = 'wall', box = m.box3d(Flight.bounds[1], Flight.bounds[2]), get = function() return self.goal end, set = function(point) self:plan(m.vec3(point.x, point.y, 0)) end})
    self:frame({
        hint = 'The bird keeps out of the pond and the fish keeps in it, so the fish swims only to goals in or near the water and the bird stops over the water when the goal lies in it.',
        act = 'Put the goal where the view meets the middle of the volume',
        code = self:source(),
        controls = {
            ui.toggle{id = 'cells', text = 'Show the cells', checked = false, onChange = function(event) self:showCells(event.checked) end},
            ui.toggle{id = 'smooth', text = 'Smooth paths', checked = true, onChange = function(event)
                self.smooth = event.checked
                self:plan(self.goal)
            end},
        },
    })
end

-- Bakes the volume from the boxes and the pond, with a filter for each agent.
function Flight:bake()
    local geometry = navigation3d.newSourceGeometry()
    for _, box in ipairs(Flight.boxes) do
        geometry:addBox(m.obb3d(box.center, nil, box.half))
    end
    local pond = Flight.pond
    geometry:addVolume({m.vec3(pond[1], 0, -3), m.vec3(pond[1], 0, 3), m.vec3(pond[2], 0, 3), m.vec3(pond[2], 0, -3)}, 0, pond[3], {area = 'water'})
    self.space = profiler.profile('bake', navigation3d.buildVolume, geometry, {cellSize = 0.5, agentRadius = 0.5, bounds = m.box3d(Flight.bounds[1], Flight.bounds[2])})
    self.bird.filter = self.space:newFilter({excluded = {'water'}})
    self.fish.filter = self.space:newFilter({excluded = {'open'}})
end

-- The rocks, the pond and the agents with a line for each path, in the render world of the stage, and a label beside each agent.
function Flight:showWorld()
    local world = self:renderWorld()
    self.box = shapes.box(1)
    local stone = self:material('stone')
    for index = 2, #Flight.boxes do
        local box = Flight.boxes[index]
        NavDrawing.block(world, self.box, stone, box.center, box.half)
    end
    local pond = Flight.pond
    world:add({mesh = self.box, materials = {self:material('water', {opacity = 0.55})}, transform = m.compose({(pond[1] + pond[2]) / 2, pond[3] / 2, 0}, nil, {pond[2] - pond[1], pond[3], 6}), castsShadows = false})
    local ball = shapes.sphere(Flight.agentRadius)
    for _, agent in ipairs({self.bird, self.fish}) do
        local material = self:material(agent.color)
        agent.instance = world:add({mesh = ball, materials = {material}})
        agent.line = NavDrawing.Line(world, self.box, material, Flight.pathWidth)
    end
    self.bird.label = self:label({text = 'Bird, keeps out of the pond', at = self.bird.position, size = Flight.labelRoom})
    self.fish.label = self:label({text = 'Fish, keeps in the water', at = self.fish.position, size = Flight.labelRoom})
end

-- Shows the cells of the volume as faint boxes in one mesh, made the first time they show.
function Flight:showCells(shown)
    if shown and not self.cells then
        self.cells = self:cellMesh()
    end
    if self.cells then
        self.cells.visible = shown
    end
end

function Flight:cellMesh()
    local cells = self.space:cells()
    local open, water = {}, {}
    for index = 0, #cells // 7 - 1 do
        local base = index * 7
        local list = cells[base + 7] == 2 and water or open
        list[#list + 1] = {cells[base + 1], cells[base + 2], cells[base + 3], cells[base + 4], cells[base + 5], cells[base + 6]}
    end
    local positions, indices, submeshes = {}, {}, {}
    for slot, list in ipairs({open, water}) do
        local first = #indices + 1
        for _, cell in ipairs(list) do
            Flight.addBox(positions, indices, cell)
        end
        submeshes[slot] = {firstIndex = first, indexCount = #indices - first + 1, material = slot}
    end
    local mesh = graphics3d.newMesh({positions = positions, indices = indices, submeshes = submeshes, generateNormals = 0.5, indexType = 'uint32'})
    local materials = {self:material('glass', {opacity = 0.12}), self:material('water', {opacity = 0.3})}
    return self:renderWorld():add({mesh = mesh, materials = materials, castsShadows = false})
end

-- Adds the twelve triangles of the box from the corner `{minX, minY, minZ, maxX, maxY, maxZ}`, slightly inside it so the faces of two cells never meet.
function Flight.addBox(positions, indices, cell)
    local inset = 0.04
    local low = {cell[1] + inset, cell[2] + inset, cell[3] + inset}
    local high = {cell[4] - inset, cell[5] - inset, cell[6] - inset}
    for _, face in ipairs(shapes.faces) do
        local base = #positions
        local n, u, v = face.normal, face.u, face.v
        for corner, sign in ipairs({{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}) do
            local point = {}
            for axis = 1, 3 do
                local along = n[axis] + u[axis] * sign[1] + v[axis] * sign[2]
                point[axis] = along > 0 and high[axis] or low[axis]
            end
            positions[base + corner] = m.vec3(point[1], point[2], point[3])
        end
        for _, index in ipairs({1, 2, 3, 1, 3, 4}) do
            indices[#indices + 1] = base + index
        end
    end
end

-- Both agents search the volume for the goal, each with the filter of its element.
function Flight:plan(goal)
    self.goal = goal
    profiler.profile('paths', function()
        for _, agent in ipairs({self.bird, self.fish}) do
            local path = self.space:findPath(agent.position, goal, {filter = agent.filter, smooth = self.smooth, searchExtents = Flight.searchExtents})
            agent.path = path.status ~= 'outside' and path or nil
            agent.corner = 1
        end
    end)
end

-- A tap or the action puts the goal where the ray crosses the middle plane of the volume, unless it runs along the plane.
function Flight:act(ray)
    if math.abs(ray.direction.z) < 1.0e-4 then
        return
    end
    local distance = -ray.origin.z / ray.direction.z
    if distance > 0 then
        self:plan(ray.origin + ray.direction * distance)
    end
end

function Flight.move(agent, dt)
    local path = agent.path
    if path == nil or agent.corner > #path.points then
        return
    end
    local target = path.points[agent.corner]
    local offset = target - agent.position
    local distance = offset:length()
    local step = agent.speed * dt
    if distance <= step then
        agent.position = target
        agent.corner = agent.corner + 1
        return
    end
    agent.position = agent.position + offset / distance * step
end

-- Moves each agent to its place with its label, and shows the line along the part of its path it has left.
function Flight:place()
    for _, agent in ipairs({self.bird, self.fish}) do
        agent.instance.transform = m.compose(agent.position)
        Stage3D.moveLabel(agent.label, agent.position)
        local points = {agent.position}
        if agent.path then
            for corner = agent.corner, #agent.path.points do
                points[#points + 1] = agent.path.points[corner]
            end
        end
        agent.line:show(points)
    end
end

-- The calls with the goal and the smoothing on screen.
function Flight:source()
    local goal = self.goal
    local lines = {
        'local world = navigation3d.newSourceGeometry()',
        'world:addBox(m.obb3d({6, 15, 0}, nil, {2, 15, 3}))',
        "world:addVolume(pond, 0, 10, {area = 'water'})",
        'local space = navigation3d.buildVolume(world, {cellSize = 0.5, agentRadius = 0.5, bounds = bounds})',
        "local bird = space:newFilter({excluded = {'water'}})",
        string.format('local path = space:findPath(from, m.vec3(%.1f, %.1f, 0), {filter = bird, smooth = %s})', goal.x, goal.y, tostring(self.smooth)),
    }
    return table.concat(lines, '\n')
end

-- The card follows the values on screen, written again only when a value it shows changes.
function Flight:showCode()
    local source = self:source()
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function Flight:update(dt)
    Flight.super.update(self, dt)
    Flight.move(self.bird, dt)
    Flight.move(self.fish, dt)
    self:place()
    self:showCode()

    local bird, fish = self.bird.path, self.fish.path
    local birdText = bird and string.format('The bird flies %.1f m over %d corners%s', bird.length, #bird.points, bird.status == 'partial' and ' and stops over the water' or '') or 'The goal is out of reach of the bird'
    local fishText = fish and string.format('the fish swims %.1f m%s', fish.length, fish.status == 'partial' and ' and stops at the water closest to the goal' or '') or 'the fish finds no water near the goal'
    self:status(string.format('%s, %s. %d cells, baked in %.1f ms, paths in %.2f ms.', birdText, fishText, self.space.cellCount, NavDrawing.timing(self.timings, 'bake'), NavDrawing.timing(self.timings, 'paths')))
end

-- A marker of one size on the screen over the bird and the fish, which the world shows far smaller than its rocks.
function Flight:draw()
    local eye = self:eye()
    Flight.drawMarker(eye, self.fish.position, Stage3D.legendColor(self.fish.color))
    Flight.drawMarker(eye, self.bird.position, Stage3D.legendColor(self.bird.color))
end

-- A disc of the color of what it marks inside a white rim, over a point of the world in front of the camera.
function Flight.drawMarker(eye, point, color)
    local x, y, depth = eye:project(point)
    if depth <= 0 then
        return
    end
    graphics2d.drawCircle(x, y, Flight.markerRadius, color, {layer = 10})
    graphics2d.drawRing(x, y, Flight.markerRadius, Flight.markerRim, '#FFFFFFFF', {layer = 11})
end

return Flight
