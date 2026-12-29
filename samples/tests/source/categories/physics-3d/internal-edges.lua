-- Crates that slide over a flat floor made of a mesh of many triangles: in the first pane they catch on the edges between the triangles and hop, in the second `enhancedInternalEdgeRemoval` leaves out the contacts with those edges, so they slide smoothly. The person launches a crate in both worlds toward the point of the floor they tap, grabs a crate and drags it across the floor, and changes the size of the triangles, the speed of the launch and the friction of the crates. The code card shows the calls with the values on screen.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')
local ui = require('haylen.ui')

local PhysicsView3D = require('categories.physics-3d.physics-view')

local InternalEdges = haylen.class('InternalEdges3D', PhysicsView3D)

InternalEdges.panes = 2

-- The floor spans this many meters along x and z, in square cells of the size the person picks, two triangles each.
InternalEdges.length = 9
InternalEdges.width = 4
InternalEdges.cells = {{id = '0.1', text = '10 cm'}, {id = '0.25', text = '25 cm'}, {id = '0.5', text = '50 cm'}}

-- The size of a crate, where the launches start and how often the crates launch by themselves.
InternalEdges.crateSize = 0.4
InternalEdges.start = m.vec3(-4, 0.2, 0)
InternalEdges.interval = 2

-- The edges of the triangles draw as strips of this width, in meters, just over the floor.
InternalEdges.edgeWidth = 0.014
InternalEdges.edgeLift = 0.003

function InternalEdges:enter()
    self.cell = 0.25
    self.speed = 3.5
    self.friction = 0.05
    self.launching = true
    self.direction = m.vec3(1, 0, 0)
    self.crate = physics3d.newBox({InternalEdges.crateSize, InternalEdges.crateSize, InternalEdges.crateSize})
    self.halves = {}
    for index, removal in ipairs({false, true}) do
        local world = physics3d.world(self:nodesWorld(index), {enhancedInternalEdgeRemoval = removal})
        self.halves[index] = {world = world, crates = {}, highest = 0, pane = index}
        self:reach(world, {pane = index})
    end
    self:buildFloor()
    self.clock = InternalEdges.interval
    self:look({yaw = math.rad(-30), bounds = m.box3d({-4.5, 0, -2}, {4.5, 0.6, 2})})
    self:legend({{'scenery', 'Edges of the triangles'}, {'accent', 'Crate'}})

    self:frame({
        code = self:codeText(),
        hint = 'The status shows the highest hop of a crate in each world since the last launch, which stays near zero with enhanced internal edge removal. Press a crate and drag it across the floor to feel the edges.',
        act = 'Launch a crate toward the point in both worlds',
        controls = {
            ui.toggle{id = 'launching', text = 'Launch every two seconds', checked = self.launching, onChange = function(event) self.launching = event.checked end},
            ui.formField{label = 'Size of the triangles', ui.stepper{id = 'cell', items = InternalEdges.cells, selected = '0.25', wrap = true, onChange = function(event) self:setCell(tonumber(event.selected)) end}},
            ui.formField{label = 'Speed of the launch in m/s', ui.slider{id = 'speed', value = self.speed, min = 1, max = 8, step = 0.5, showValue = true, decimals = 1, onChange = function(event) self.speed = event.value end}},
            ui.formField{label = 'Friction of the crates', ui.slider{id = 'friction', value = self.friction, min = 0, max = 0.5, step = 0.05, showValue = true, decimals = 2, onChange = function(event) self:setFriction(event.value) end}},
        },
    })
end

-- The positions and the triangles of a flat grid of square cells of the size, centered on the origin.
function InternalEdges.grid(cell)
    local columns = math.floor(InternalEdges.length / cell + 0.5)
    local rows = math.floor(InternalEdges.width / cell + 0.5)
    local positions, indices = {}, {}
    for row = 0, rows do
        for column = 0, columns do
            positions[#positions + 1] = {column * cell - columns * cell / 2, 0, row * cell - rows * cell / 2}
        end
    end
    for row = 0, rows - 1 do
        for column = 0, columns - 1 do
            local first = row * (columns + 1) + column + 1
            local below = first + columns + 1
            for _, index in ipairs({first, below, first + 1, first + 1, below, below + 1}) do
                indices[#indices + 1] = index
            end
        end
    end
    return positions, indices
end

-- The mesh of every edge of the triangles of the grid, each a thin strip just over the floor that faces up, so the person sees the edges that the crates catch on.
function InternalEdges.edgeMesh(positions, indices)
    local data = graphics3d.primitives.wireframe(graphics3d.newMeshData({positions = InternalEdges.points(positions), indices = indices}))
    local strips = {positions = {}, normals = {}, indices = {}}
    for index = 1, #data, 2 do
        InternalEdges.addStrip(strips, data[index], data[index + 1])
    end
    return graphics3d.newMesh({positions = strips.positions, normals = strips.normals, indices = strips.indices})
end

function InternalEdges.points(positions)
    local points = {}
    for index, position in ipairs(positions) do
        points[index] = m.vec3(position[1], position[2], position[3])
    end
    return points
end

-- Adds a strip from one end to the other, with both windings, so it shows from above whatever way the edge runs.
function InternalEdges.addStrip(strips, from, to)
    local along = to - from
    local side = m.vec3(-along.z, 0, along.x):normalized() * (InternalEdges.edgeWidth / 2)
    local lift = m.vec3(0, InternalEdges.edgeLift, 0)
    local first = #strips.positions + 1
    for _, corner in ipairs({from - side, from + side, to + side, to - side}) do
        strips.positions[#strips.positions + 1] = corner + lift
        strips.normals[#strips.normals + 1] = m.vec3(0, 1, 0)
    end
    for _, offset in ipairs({0, 1, 2, 0, 2, 3, 0, 2, 1, 0, 3, 2}) do
        strips.indices[#strips.indices + 1] = first + offset
    end
end

-- Makes the floor of both worlds again from cells of the size on screen, with the edges of its triangles drawn over it.
function InternalEdges:buildFloor()
    local positions, indices = InternalEdges.grid(self.cell)
    self.floor = physics3d.newMesh(positions, indices)
    self.triangles = #indices // 3
    local edges = InternalEdges.edgeMesh(positions, indices)
    for _, half in ipairs(self.halves) do
        if half.ground then
            self:forget(half.ground)
            half.ground:remove()
            self:renderWorld(half.pane):remove(half.edges)
        end
        half.ground = half.world:addBody({type = 'static', shape = self.floor, friction = 0.2})
        self:show(half.ground, {shape = self.floor, pane = half.pane, color = 'ground'})
        half.edges = self:renderWorld(half.pane):add({mesh = edges, materials = {self:material('scenery')}, castsShadows = false})
    end
end

function InternalEdges:setCell(value)
    self.cell = value
    self:buildFloor()
end

function InternalEdges:setFriction(value)
    self.friction = value
    for _, half in ipairs(self.halves) do
        for _, crate in ipairs(half.crates) do
            crate.friction = value
        end
    end
end

-- A tap or the action button aims the next launches at the point of the floor under the ray and launches at once, while a point at the start keeps the aim it had.
function InternalEdges:act(ray)
    local hit = ray:cast(m.plane3dFromPoint(m.vec3(0, 1, 0), m.vec3(0, 0, 0)))
    if not hit then
        return
    end
    local path = m.vec3(hit.point.x - InternalEdges.start.x, 0, hit.point.z - InternalEdges.start.z)
    if path:length() > InternalEdges.crateSize then
        self.direction = path:normalized()
    end
    self:launch()
    self.clock = 0
end

-- Takes the crates out of both worlds and slides a new one in each from the start along the aim, at the speed on screen.
function InternalEdges:launch()
    local direction = self.direction
    for _, half in ipairs(self.halves) do
        for _, crate in ipairs(half.crates) do
            self:forget(crate)
            crate:remove()
        end
        local crate = half.world:addBody({shape = self.crate, position = InternalEdges.start, rotation = m.lookRotation(direction, m.vec3(0, 1, 0)), linearVelocity = direction * self.speed, friction = self.friction})
        half.crates = {crate}
        half.highest = 0
        self:show(crate, {shape = self.crate, pane = half.pane, color = 'accent'})
    end
end

function InternalEdges:fixedUpdate(step)
    self.clock = self.clock + step
    if self.clock >= InternalEdges.interval then
        self.clock = 0
        if self.launching then
            self:launch()
        end
    end
    for _, half in ipairs(self.halves) do
        half.world:step(step)
        for _, crate in ipairs(half.crates) do
            half.highest = math.max(half.highest, crate.y - InternalEdges.crateSize / 2)
        end
    end
end

-- The card shows the floor with its triangles, the world that removes the edges inside it and the crate with the speed and the friction on screen.
function InternalEdges:codeText()
    local velocity = self.direction * self.speed
    return table.concat({
        string.format('local floor = physics3d.newMesh(positions, indices)  -- %d triangles of %.0f cm.', self.triangles, self.cell * 100),
        'local world = physics3d.world(scene.world(self), {enhancedInternalEdgeRemoval = true})',
        "world:addBody({type = 'static', shape = floor, friction = 0.2})",
        string.format('world:addBody({shape = physics3d.newBox({0.4, 0.4, 0.4}), friction = %.2f,', self.friction),
        string.format('    linearVelocity = m.vec3(%.2f, 0, %.2f)})', velocity.x, velocity.z),
    }, '\n')
end

function InternalEdges:update(dt)
    InternalEdges.super.update(self, dt)
    self:setCode(self:codeText())
    self:status(string.format('Highest hop without removal %.1f cm, with removal %.1f cm.', self.halves[1].highest * 100, self.halves[2].highest * 100))
end

function InternalEdges:draw()
    self:compare('Edges inside the mesh', 'Enhanced internal edge removal')
end

return InternalEdges
