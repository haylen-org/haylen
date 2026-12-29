-- A crowd of agents on a plaza with a ring of pillars and planters: a gold group and a blue group that swap sides through each other and around the pillars, keeping clear of each other and of the walls, or head together for the spot that the person taps in a formation around it. The person sets how many walk, how carefully they avoid each other and whether they push apart. The positions of every agent reach Lua in one call and place every body in one more. The code card shows the calls with the values on screen.
local collections = require('haylen.collections')
local haylen = require('haylen')
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')
local profiler = require('haylen.debug')
local ui = require('haylen.ui')

local NavDrawing = require('categories.navigation.nav-drawing')
local Stage3D = require('harness.stage3d')
local shapes = require('categories.graphics-3d.shapes')

local Crowds = haylen.class('Crowds', Stage3D)

Crowds.yaw = math.rad(-20)
Crowds.pitch = math.rad(50)

Crowds.avoidances = {{id = 'none', text = 'None'}, {id = 'low', text = 'Low'}, {id = 'medium', text = 'Medium'}, {id = 'high', text = 'High'}}

-- The plaza, the ring of pillars and the planters, in meters.
Crowds.floor = {center = {0, -0.25, 0}, half = {18, 0.25, 12}}
Crowds.ringRadius = 5
Crowds.pillarCount = 6
Crowds.planters = {{center = {0, 0.4, -10.2}, half = {3, 0.4, 0.8}}, {center = {0, 0.4, 10.2}, half = {3, 0.4, 0.8}}}

-- The most agents the crowd holds, their radius and speed, and the room between two places of a formation.
Crowds.maxAgents = 240
Crowds.radius = 0.4
Crowds.speed = 3.5
Crowds.spacing = 1.2

-- The name of the palette of the stage that paints each group.
Crowds.groups = {'accent', 'body'}

function Crowds:enter()
    self.count = 120
    self.avoidance = 'high'
    self.separation = false
    self.timings = {}
    self.order = 'Swap sides'
    self.positions = collections.newFloatBuffer(Crowds.maxAgents * 3)
    self.velocities = collections.newFloatBuffer(Crowds.maxAgents * 3)
    self.targets = collections.newFloatBuffer(Crowds.maxAgents * 3)
    self.matrices = collections.newFloatBuffer(Crowds.maxAgents * 16)
    for index = 0, Crowds.maxAgents - 1 do
        local base = index * 16
        self.matrices:set(base + 1, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1)
    end
    self:showLevel()
    self:fill()
    self:look({bounds = m.box3d({-18, 0, -12}, {18, 2.5, 12})})
    self:ground({size = m.vec2(36, 24)})
    self:label({text = 'Pillar', at = m.vec3(Crowds.ringRadius, 2.5, 0), size = 0.8})
    self:label({text = 'Planter', at = m.vec3(0, 0.8, -10.2), size = 1})
    self:legend({{'accent', 'Gold group'}, {'body', 'Blue group'}})
    self:frame({
        hint = 'Each group heads for the other side, so the two groups cross in the middle and every agent picks a velocity that misses its neighbors and the pillars. With no avoidance they push through each other, and pushing apart keeps them farther from each other.',
        act = 'Send every agent to the spot',
        code = self:source(),
        controls = {
            ui.formField{label = 'Agents', ui.slider{id = 'count', min = 20, max = Crowds.maxAgents, step = 20, value = self.count, showValue = true, decimals = 0, onChange = function(event) self:setCount(event.value) end}},
            ui.formField{label = 'Avoidance', ui.stepper{id = 'avoidance', items = Crowds.avoidances, selected = self.avoidance, loop = true, onChange = function(event) self:setAvoidance(event.selected) end}},
            ui.toggle{id = 'separation', text = 'Push apart', checked = self.separation, onChange = function(event) self:setSeparation(event.checked) end},
            ui.button{id = 'swap', text = 'Swap sides', onClick = function() self:swapSides() end},
        },
    })
end

-- Draws the pillars and the planters on the plinth of the stage, whose top is the plaza, bakes the plaza, and makes a body for every agent the crowd may hold.
function Crowds:showLevel()
    local world = self:renderWorld()
    local geometry = navigation3d.newSourceGeometry()
    local box = shapes.box(1)
    local stone = self:material('stone')
    geometry:addBox(m.obb3d(Crowds.floor.center, nil, Crowds.floor.half))
    local pillar = NavDrawing.cylinder(0.8, 2.5)
    for index = 1, Crowds.pillarCount do
        local angle = math.pi * 2 * index / Crowds.pillarCount
        local base = m.vec3(math.cos(angle) * Crowds.ringRadius, 0, math.sin(angle) * Crowds.ringRadius)
        geometry:addCylinder(base, base + m.vec3(0, 2.5, 0), 0.8)
        world:add({mesh = pillar, materials = {stone}, transform = m.compose(base)})
    end
    for _, planter in ipairs(Crowds.planters) do
        NavDrawing.block(world, box, self:material('good'), planter.center, planter.half, geometry)
    end
    self.mesh = navigation3d.buildNavMesh(geometry, {agentRadius = Crowds.radius, tileSize = 16})

    local body = NavDrawing.cylinder(Crowds.radius, 1.6)
    local materials = {self:material(Crowds.groups[1]), self:material(Crowds.groups[2])}
    self.bodies = {}
    for index = 1, Crowds.maxAgents do
        self.bodies[index] = world:add({mesh = body, materials = {materials[(index - 1) % 2 + 1]}, visible = false})
    end
end

-- The place of the agent of the rank in the block of a side of the plaza, the left side 1 and the right side 2, whose rows grow from the middle of the plaza outward.
function Crowds.sidePlace(rank, side)
    local columns = 8
    local row = rank // columns
    local offset = row % 2 == 0 and row // 2 or -(row // 2 + 1)
    local x = (side == 1 and -12.5 or 12.5) + (rank % columns - (columns - 1) / 2) * Crowds.spacing
    return x, offset * Crowds.spacing
end

-- Fills the crowd with the agents on screen at the start of their sides, each group heading for the other side.
function Crowds:fill()
    for index = 0, self.count - 1 do
        local group = index % 2 + 1
        local rank = index // 2
        local x, z = Crowds.sidePlace(rank, group)
        self.positions:set(index * 3 + 1, x, 0, z)
        local tx, tz = Crowds.sidePlace(rank, 3 - group)
        self.targets:set(index * 3 + 1, tx, 0, tz)
    end
    self.side = 2
    self:makeCrowd()
end

-- Makes the crowd again with the options on screen, each agent where it stood and heading where it headed.
function Crowds:makeCrowd()
    self.crowd = navigation3d.newCrowd(self.mesh, {maxAgents = Crowds.maxAgents, maxAgentRadius = Crowds.radius})
    for index = 0, self.count - 1 do
        local x, y, z = self.positions:get(index * 3 + 1, 3)
        self.crowd:addAgent({position = m.vec3(x, y, z), radius = Crowds.radius, maxSpeed = Crowds.speed, avoidance = self.avoidance, separation = self.separation})
    end
    self.crowd:setTargets(self.targets)
    self.active = self:renderWorld():newInstanceList()
    for index, body in ipairs(self.bodies) do
        body.visible = index <= self.count
        if index <= self.count then
            self.active:add(body)
        end
    end
end

-- Keeps where every agent stands before the crowd is made again.
function Crowds:keepPositions()
    self.crowd:readPositions(self.positions)
end

function Crowds:setCount(count)
    self:keepPositions()
    local previous = self.count
    self.count = count
    for index = previous, count - 1 do
        local group = index % 2 + 1
        local rank = index // 2
        local x, z = Crowds.sidePlace(rank, group)
        self.positions:set(index * 3 + 1, x, 0, z)
        local tx, tz = Crowds.sidePlace(rank, 3 - group)
        self.targets:set(index * 3 + 1, tx, 0, tz)
    end
    self:makeCrowd()
end

function Crowds:setAvoidance(avoidance)
    self:keepPositions()
    self.avoidance = avoidance
    self:makeCrowd()
end

function Crowds:setSeparation(separation)
    self:keepPositions()
    self.separation = separation
    self:makeCrowd()
end

-- Sends each group to the side it does not head for yet, every agent to its own place of the block.
function Crowds:swapSides()
    self.side = 3 - self.side
    for index = 0, self.count - 1 do
        local group = index % 2 + 1
        local side = self.side == 2 and 3 - group or group
        local x, z = Crowds.sidePlace(index // 2, side)
        self.targets:set(index * 3 + 1, x, 0, z)
    end
    self.crowd:setTargets(self.targets)
    self.order = 'Swap sides'
end

-- A tap or the action button sends every agent to its own place of a square formation around the spot, so the agents that arrive leave room for the others.
function Crowds:act(ray)
    local hit = ray:cast(m.plane3dFromPoint(m.up(), m.vec3(0, 0, 0)))
    if not hit then
        return
    end
    local side = math.ceil(math.sqrt(self.count))
    for index = 0, self.count - 1 do
        local x = hit.point.x + (index % side - (side - 1) / 2) * Crowds.spacing
        local z = hit.point.z + (index // side - (side - 1) / 2) * Crowds.spacing
        self.targets:set(index * 3 + 1, x, 0, z)
    end
    self.crowd:setTargets(self.targets)
    self.order = string.format('Gather at %.1f, %.1f', hit.point.x, hit.point.z)
end

-- Reads the positions of every agent in one call, writes them into the matrices of the bodies and places every body in one more.
function Crowds:placeBodies()
    self.crowd:readPositions(self.positions)
    self.crowd:readVelocities(self.velocities)
    self.walking = 0
    for index = 0, self.count - 1 do
        local x, y, z = self.positions:get(index * 3 + 1, 3)
        self.matrices:set(index * 16 + 13, x, y, z)
        local vx, _, vz = self.velocities:get(index * 3 + 1, 3)
        if vx * vx + vz * vz > 0.04 then
            self.walking = self.walking + 1
        end
    end
    self:renderWorld():setTransforms(self.active, self.matrices)
end

-- The calls with the count and the options of the agents on screen.
function Crowds:source()
    local lines = {
        string.format('local crowd = navigation3d.newCrowd(mesh, {maxAgents = %d, maxAgentRadius = 0.4})', Crowds.maxAgents),
        string.format("crowd:addAgent({position = place, radius = 0.4, avoidance = '%s', separation = %s})", self.avoidance, tostring(self.separation)),
        string.format('crowd:setTargets(targets) -- %d agents, %s', self.count, self.order),
        'crowd:step(dt)',
        'crowd:readPositions(positions)',
        'world:setTransforms(bodies, matrices)',
    }
    return table.concat(lines, '\n')
end

function Crowds:showCode()
    local source = self:source()
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function Crowds:update(dt)
    Crowds.super.update(self, dt)
    profiler.profile('crowdStep', self.crowd.step, self.crowd, dt)
    self:placeBodies()
    self:showCode()
    self:status(string.format('Agents %d, moving %d, step %.2f ms.', self.crowd.count, self.walking, NavDrawing.timing(self.timings, 'crowdStep')))
end

return Crowds
