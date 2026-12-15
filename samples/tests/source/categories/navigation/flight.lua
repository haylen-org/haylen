-- A bird and a fish in a navigation volume shown in 3D: the bird flies over the ridge and around the floating rock and never dives into the pond, and the fish swims only in the water, with the cells of the volume on request. The world is many times wider than the agents, so a marker of a fixed size on the screen shows the bird, the fish and the goal at a glance, and labels name them beside their markers. The volume is thin across the view, so a tap or the right trigger picks a goal on its middle plane.
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')
local profiler = require('haylen.debug')
local ui = require('haylen.ui')

local AlgorithmTest = require('categories.algorithms.algorithm-test')
local Labels3D = require('harness.labels3d')
local OrbitView = require('harness.orbit-view')
local shapes = require('categories.graphics-3d.shapes')

local Flight = haylen.class('Flight', AlgorithmTest)

Flight.code = [[
local world = navigation3d.newGeometry()
world:addBox(m.obb({6, 15, 0}, nil, {2, 15, 3}))
world:addVolume(pond, 0, 10, {area = 'water'})
local space = navigation3d.buildVolume(world, {cellSize = 0.5, agentRadius = 0.5, bounds = bounds})
local bird = space:newFilter({excluded = {'water'}})
local path = space:findPath(from, to, {filter = bird})]]

-- The world in meters: the ground, two walls of the ridge, the tall rock, the floating rock, the pond and the bounds of the volume.
Flight.boxes = {
    {center = {0, -0.5, 0}, half = {40, 0.5, 3}},
    {center = {-35, 7, 0}, half = {1, 7, 3}},
    {center = {-7, 7, 0}, half = {1, 7, 3}},
    {center = {6, 15, 0}, half = {2, 15, 3}},
    {center = {21, 20, 0}, half = {5, 2, 3}},
}
Flight.pond = {-34, -8, 10}
Flight.bounds = {{-38, 0, -1.5}, {38, 36, 1.5}}

-- The goal that the bird and the fish head for as the test opens, over the right side of the ridge.
Flight.firstGoal = m.vec3(30, 6, 0)

-- The colors of the ground, the rocks, the water, the cells of the volume and the agents in sRGB, the ground and the rocks in the sand and stone of the 3D stage.
Flight.colors = {
    ground = {r = 0.79, g = 0.76, b = 0.71, a = 1},
    rock = {r = 0.85, g = 0.82, b = 0.75, a = 1},
    water = {r = 0.18, g = 0.7, b = 0.77, a = 0.55},
    cell = {r = 0.95, g = 0.97, b = 1, a = 0.12},
    waterCell = {r = 0.18, g = 0.53, b = 0.96, a = 0.3},
    bird = {r = 1, g = 0.79, b = 0.24, a = 1},
    fish = {r = 1, g = 0.54, b = 0.36, a = 1},
    goal = {r = 0.12, g = 0.11, b = 0.2, a = 1},
}

-- The radius of the line of a path and of an agent, in meters, and the radius of the marker of an agent and of the goal on the screen with the width of its rim, in points.
Flight.pathRadius = 0.18
Flight.agentRadius = 0.6
Flight.markerRadius = 9
Flight.markerRim = 2.5

function Flight:enter()
    self:frame{
        hint = 'Tap where the bird and the fish go, or aim with the right stick and press the right trigger. The bird keeps out of the pond and the fish keeps in it, so the fish swims only to goals in or near the water. Drag to turn the view, and use the wheel, a pinch, Z or X to move it.',
        code = Flight.code,
        controls = {
            ui.checkbox{id = 'cells', text = 'Show the cells', checked = false, onChange = function(event) self:showCells(event.checked) end},
            ui.checkbox{id = 'smooth', text = 'Smooth paths', checked = true, onChange = function(event)
                self.smooth = event.checked
                self:plan(self.goal)
            end},
        },
        focus = 'cells',
    }
    local actions = {}
    for _, action in ipairs(AlgorithmTest.actions) do
        actions[#actions + 1] = action
    end
    for _, list in ipairs({require('harness.pointer').actions, OrbitView.actions({stick = false, triggers = false})}) do
        for _, action in ipairs(list) do
            actions[#actions + 1] = action
        end
    end
    self:loadActions({actions = actions})
    self.smooth = true
    local geometry = navigation3d.newGeometry()
    for _, box in ipairs(Flight.boxes) do
        geometry:addBox(m.obb(box.center, nil, box.half))
    end
    local pond = Flight.pond
    geometry:addVolume({m.vec3(pond[1], 0, -3), m.vec3(pond[1], 0, 3), m.vec3(pond[2], 0, 3), m.vec3(pond[2], 0, -3)}, 0, pond[3], {area = 'water'})
    profiler.beginScope('bake')
    self.space = navigation3d.buildVolume(geometry, {cellSize = 0.5, agentRadius = 0.5, bounds = m.box(Flight.bounds[1], Flight.bounds[2])})
    profiler.endScope()
    self.birdFilter = self.space:newFilter({excluded = {'water'}})
    self.fishFilter = self.space:newFilter({excluded = {'open'}})
    self.bird = {position = m.vec3(-26, 24, 0), path = nil, corner = 1, speed = 9, color = Flight.colors.bird}
    self.fish = {position = m.vec3(-24, 4, 0), path = nil, corner = 1, speed = 5, color = Flight.colors.fish}
    self:showWorld()
    self:plan(Flight.firstGoal)
end

-- The material of a color of `Flight.colors`, blended when the color is see-through.
function Flight.material(color)
    return graphics3d.newMaterial({baseColor = color, roughness = 0.7, alphaMode = color.a < 1 and 'blend' or 'opaque'})
end

-- The rocks, the pond, the agents with a line for each path and the goal, in the render world of the orbit view.
function Flight:showWorld()
    self.orbit = OrbitView({bounds = m.box(Flight.bounds[1], Flight.bounds[2]), yaw = math.rad(-12), pitch = math.rad(25)})
    local pane = self.orbit.panes[1]
    pane.ownRig = true
    pane.sun.shadowDistance = 120
    local world = pane.world
    self.box = shapes.box(1)
    local ground, rock = Flight.material(Flight.colors.ground), Flight.material(Flight.colors.rock)
    for index, box in ipairs(Flight.boxes) do
        world:add({mesh = self.box, materials = {index == 1 and ground or rock}, transform = m.compose(box.center, nil, {box.half[1] * 2, box.half[2] * 2, box.half[3] * 2})})
    end
    local pond = Flight.pond
    world:add({mesh = self.box, materials = {Flight.material(Flight.colors.water)}, transform = m.compose({(pond[1] + pond[2]) / 2, pond[3] / 2, 0}, nil, {pond[2] - pond[1], pond[3], 6}), castsShadows = false})
    local ball = shapes.sphere(Flight.agentRadius)
    for _, agent in ipairs({self.bird, self.fish}) do
        local material = Flight.material(agent.color)
        agent.instance = world:add({mesh = ball, materials = {material}})
        agent.links = {}
        agent.material = material
    end
    self.goalMarker = world:add({mesh = ball, materials = {Flight.material(Flight.colors.goal)}})
    self.labels = Labels3D(self, pane.eye)
    local ring = Flight.markerRadius + Flight.markerRim
    self.bird.label = self.labels:add({at = self.bird.position, text = 'Bird, keeps out of the pond', size = Flight.agentRadius, ring = ring})
    self.fish.label = self.labels:add({at = self.fish.position, text = 'Fish, keeps in the water', size = Flight.agentRadius, ring = ring})
    self.goalLabel = self.labels:add({at = Flight.firstGoal, text = 'Goal', size = Flight.agentRadius, ring = ring})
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
    return self.orbit.panes[1].world:add({mesh = mesh, materials = {Flight.material(Flight.colors.cell), Flight.material(Flight.colors.waterCell)}, castsShadows = false})
end

-- Adds the twelve triangles of the box from the corner `{minX, minY, minZ, maxX, maxY, maxZ}`, slightly inside it so the faces of two cells never meet.
function Flight.addBox(positions, indices, cell)
    local inset = 0.04
    local low = m.vec3(cell[1] + inset, cell[2] + inset, cell[3] + inset)
    local high = m.vec3(cell[4] - inset, cell[5] - inset, cell[6] - inset)
    for _, face in ipairs(shapes.faces) do
        local base = #positions
        local n, u, v = face.normal, face.u, face.v
        for corner, sign in ipairs({{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}) do
            local point = {}
            for axis = 1, 3 do
                local along = n[axis] + u[axis] * sign[1] + v[axis] * sign[2]
                point[axis] = along > 0 and ({high.x, high.y, high.z})[axis] or ({low.x, low.y, low.z})[axis]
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
    profiler.beginScope('paths')
    for _, agent in ipairs({self.bird, self.fish}) do
        local filter = agent == self.bird and self.birdFilter or self.fishFilter
        agent.path = self.space:findPath(agent.position, goal, {filter = filter, smooth = self.smooth, searchExtents = {3, 3, 3}})
        agent.corner = 1
    end
    profiler.endScope()
end

function Flight:move(agent, dt)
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

function Flight:update(dt)
    Flight.super.update(self, dt)
    self.orbit:update(dt, self.stage)
    if self.orbit.tapped then
        self:pick(self.orbit.tapX, self.orbit.tapY)
    elseif self.pointer.pressed and self.pointer.source == 'gamepad' then
        self:pick(self.pointer.x, self.pointer.y)
    end
    self:move(self.bird, dt)
    self:move(self.fish, dt)
    self:place()
    local free = self.orbit.panes[1].free
    if free then
        self.labels:place(1, free)
    end

    local bird, fish = self.bird.path, self.fish.path
    local birdText = bird and string.format('The bird flies %.1f m over %d corners', bird.length, #bird.points) or 'The goal is out of reach of the bird'
    local fishText = fish and string.format('the fish swims %.1f m%s', fish.length, fish.partial and ' and stops at the water closest to the goal' or '') or 'the fish finds no water near the goal'
    self:status(string.format('%s, %s. %d cells, baked in %s, paths in %s.', birdText, fishText, self.space.cellCount, AlgorithmTest.milliseconds(self:timing('bake')), AlgorithmTest.milliseconds(self:timing('paths'))))
end

-- The goal is where the ray under the point of the screen crosses the middle plane of the volume, unless it runs along the plane.
function Flight:pick(x, y)
    local ray = self.orbit:ray(x, y)
    if math.abs(ray.direction.z) < 1.0e-4 then
        return
    end
    local distance = -ray.origin.z / ray.direction.z
    if distance > 0 then
        self:plan(ray.origin + ray.direction * distance)
    end
end

-- Moves each agent to its place and stretches a line along each leg of the path it has left, and marks the goal.
function Flight:place()
    local world = self.orbit.panes[1].world
    for _, agent in ipairs({self.bird, self.fish}) do
        agent.instance.transform = m.compose(agent.position)
        Labels3D.move(agent.label, agent.position)
        local points = {agent.position}
        if agent.path then
            for corner = agent.corner, #agent.path.points do
                points[#points + 1] = agent.path.points[corner]
            end
        end
        for leg = 1, math.max(#points - 1, #agent.links) do
            local link = agent.links[leg]
            if not link then
                link = world:add({mesh = self.box, materials = {agent.material}, castsShadows = false})
                agent.links[leg] = link
            end
            if leg < #points then
                Flight.stretch(link, points[leg], points[leg + 1])
            else
                link.visible = false
            end
        end
    end
    self.goalMarker.transform = m.compose(self.goal, nil, {0.7, 0.7, 0.7})
    Labels3D.move(self.goalLabel, self.goal)
end

-- Turns and stretches a box along a leg of a path.
function Flight.stretch(link, from, to)
    local span = to - from
    local length = span:length()
    if length < 1.0e-3 then
        link.visible = false
        return
    end
    link.visible = true
    local direction = span / length
    local up = math.abs(direction.y) > 0.9 and m.vec3(1, 0, 0) or m.vec3(0, 1, 0)
    local width = Flight.pathRadius * 2
    link.transform = m.compose((from + to) * 0.5, m.lookRotation(direction, up), {width, width, length})
end

-- The volume draws through the camera over the play area, then a marker over the bird, the fish and the goal, clipped to the play area.
function Flight:render()
    self.orbit:render(self.stage)
    if not self.stage then
        return
    end
    graphics2d.beginScreen({order = 1})
    graphics2d.pushClip(self.stage)
    local eye = self.orbit.panes[1].eye
    Flight.drawMarker(eye, self.goal, Flight.colors.goal)
    Flight.drawMarker(eye, self.fish.position, self.fish.color)
    Flight.drawMarker(eye, self.bird.position, self.bird.color)
    graphics2d.popClip()
end

-- A disc of the color of what it marks inside a white rim, of one size on the screen at any distance, over a point of the world in front of the camera.
function Flight.drawMarker(eye, point, color)
    local x, y, depth = eye:project(point)
    if depth <= 0 then
        return
    end
    graphics2d.drawCircle(x, y, Flight.markerRadius, color, {layer = 10})
    graphics2d.drawRing(x, y, Flight.markerRadius, Flight.markerRim, '#FFFFFFFF', {layer = 11})
end

return Flight
