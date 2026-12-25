-- A village whose nodes walk by themselves: villagers with an `agent2d` component patrol between two flags through the gaps of a wall, one villager wants to an island that no way reaches and gives up at the bank, and one goes where the person taps. A crate that the person drags and a gate that the person closes carve the mesh with an `obstacle2d` component, and the villagers take the other gap. The scene steps no crowd and moves no node, it only draws the villagers where their nodes stand, each one looking the way its agent walks.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')
local navigation2d = require('haylen.navigation2d')
local nodes2d = require('haylen.nodes2d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local AlgorithmTest = require('categories.algorithms.algorithm-test')
local Art = require('categories.algorithms.art')

local Village = haylen.class('Village', AlgorithmTest)

-- The meadow, the river that no villager crosses, and the parts of the wall around its two gaps, each with its center and half of its size.
Village.meadow = {center = {0, 0}, half = {760, 400}}
Village.river = {center = {495, 0}, half = {65, 400}}
Village.walls = {{center = {0, -325}, half = {20, 75}}, {center = {0, 0}, half = {20, 130}}, {center = {0, 325}, half = {20, 75}}}

-- The side of a slab of the wall.
Village.wallTile = 40

-- The gate fills the lower gap, and the crate is wide enough to close either one.
Village.gate = {center = {0, 190}, half = {14, 60}}
Village.crate = {start = {-330, -40}, half = {46, 40}, size = 124}
Village.crateReach = {left = -700, top = -350, right = 390, bottom = 350}

Village.flags = {m.vec2(-620, 0), m.vec2(330, 0)}
Village.island = m.vec2(660, 0)
Village.radius = 18

-- The villagers: the ones of a patrol walk to a flag and back, each with its own place beside the flags, the one with `wish` wants to the island and rests at its `home` between two tries, and the last one goes where the person taps.
Village.people = {
    {team = 'blue', at = {-620, -50}, patrol = 2, aside = -50, speed = 130},
    {team = 'gold', at = {330, 50}, patrol = 1, aside = 50, speed = 110},
    {team = 'green', at = {-560, 0}, patrol = 2, aside = 0, speed = 150},
    {team = 'violet', at = {250, -300}, wish = true, speed = 120},
    {team = 'teal', at = {-560, 300}, speed = 170},
}

-- A villager turns its picture only while it walks sideways faster than this, and tells what it found for this many seconds.
Village.turnSpeed = 12
Village.noteTime = 2.5

function Village:enter()
    self.art = Art()
    self.closed, self.showMesh = false, true
    self:build()
    self:populate()
    self:frame{
        hint = 'Drag the crate into a gap of the wall, or close the gate, and the villagers take the other way. Close both gaps and they turn back at the wall. Tap the meadow to send the villager in teal there. The one in violet wants to the island, but no way leads over the river.',
        code = self:source(),
        controls = {
            ui.toggle{id = 'gate', text = 'Close the gate', checked = self.closed, onChange = function(event) self:setClosed(event.checked) end},
            ui.toggle{id = 'mesh', text = 'Show the mesh', checked = self.showMesh, onChange = function(event) self.showMesh = event.checked end},
        },
        focus = 'gate',
    }
end

-- Builds the mesh of the meadow without the river and the wall, gives it to the world of the scene, and adds the nodes of the crate and the gate.
function Village:build()
    local geometry = navigation2d.newSourceGeometry()
    geometry:addBox(Village.meadow.center, Village.meadow.half)
    geometry:addBox(Village.river.center, Village.river.half, {area = 'none'})
    for _, wall in ipairs(Village.walls) do
        geometry:addBox(wall.center, wall.half, {area = 'none'})
    end
    local world = scene.world(self)
    self.mesh = navigation2d.buildNavMesh(geometry, {tileSize = 256})
    self.crowd = navigation2d.setMesh(world, self.mesh, {maxAgents = #Village.people, maxAgentRadius = Village.radius})

    self.tree = nodes2d.tree(world)
    self.crate = self.tree:add({name = 'crate', x = Village.crate.start[1], y = Village.crate.start[2]})
    self.crate:addComponent('obstacle2d', {shape = 'box', halfExtents = Village.crate.half})
    self.gate = self.tree:add({name = 'gate', x = Village.gate.center[1], y = Village.gate.center[2], enabled = self.closed})
    self.gate:addComponent('obstacle2d', {shape = 'box', halfExtents = Village.gate.half})
    self.waiting = true
end

-- Adds a node with an agent for each villager, and sends the ones that know where to go on their way.
function Village:populate()
    self.villagers = {}
    for index, person in ipairs(Village.people) do
        local node = self.tree:add({name = person.team, x = person.at[1], y = person.at[2]})
        local agent = navigation2d.agent(node:addComponent('agent2d', {radius = Village.radius, maxSpeed = person.speed}))
        local villager = {person = person, node = node, agent = agent, flag = person.patrol, left = false, noteLeft = 0}
        agent:on('arrive', function(event) self:arrived(villager, event) end, {owner = self})
        self.villagers[index] = villager
        self:sendOn(villager)
    end
    self.guest = self.villagers[#self.villagers]
    self.byDepth = {table.unpack(self.villagers)}
end

-- Sends a villager of the patrol to its flag, and the one with a wish to the island.
function Village:sendOn(villager)
    local person = villager.person
    if person.patrol then
        villager.agent:walkTo(Village.flags[villager.flag] + m.vec2(0, person.aside))
    elseif person.wish then
        villager.tries = true
        villager.agent:walkTo(Village.island)
    end
end

-- A walk ends at its target, or with `partial` at the closest place when no way leads there. Then the patrol turns back, and the villager with the wish rests at home before it tries again.
function Village:arrived(villager, event)
    local person = villager.person
    if event.partial then
        villager.note, villager.noteLeft = villager.tries and 'No way over the river' or 'No way through', Village.noteTime
    end
    if person.patrol then
        villager.flag = 3 - villager.flag
        self:sendOn(villager)
    elseif person.wish and not villager.tries then
        villager.rests = Village.noteTime
    end
end

function Village:setClosed(closed)
    self.closed = closed
    self.gate.enabled = closed
end

-- A press on the crate drags it, and a press anywhere else sends the villager in teal there.
function Village:follow()
    local pointer = self.pointer
    local x, y = pointer.worldX, pointer.worldY
    if pointer.pressed then
        local reach = Village.crate.size / 2
        if math.abs(x - self.crate.x) <= reach and math.abs(y - self.crate.y) <= reach then
            self.grip = {x = self.crate.x - x, y = self.crate.y - y}
        else
            self.grip = nil
            self.guestWay = self.guest.agent:walkTo(m.vec2(x, y))
            self.guestGoal = self.guestWay and {x = x, y = y} or nil
        end
    elseif not pointer.down then
        self.grip = nil
    end
    if self.grip then
        local reach = Village.crateReach
        self.crate.x = m.clamp(x + self.grip.x, reach.left, reach.right)
        self.crate.y = m.clamp(y + self.grip.y, reach.top, reach.bottom)
        self.dragged = true
    end
end

-- Counts what the villagers tell and their rests, and turns each picture the way its agent walks.
function Village:watch(dt)
    for _, villager in ipairs(self.villagers) do
        local velocity = villager.agent.velocity
        if math.abs(velocity.x) > Village.turnSpeed then
            villager.left = velocity.x < 0
        end
        villager.noteLeft = math.max(villager.noteLeft - dt, 0)
        if villager.tries and villager.noteLeft == 0 and not villager.agent.target then
            villager.tries = false
            villager.agent:walkTo(m.vec2(villager.person.at[1], villager.person.at[2]))
        end
        if villager.rests then
            villager.rests = villager.rests - dt
            if villager.rests <= 0 then
                villager.rests = nil
                self:sendOn(villager)
            end
        end
    end
    if self.guestGoal and not self.guest.agent.target then
        self.guestGoal = nil
    end
end

-- Reads the triangles once for each change of the mesh, after the tiles that wait took their place.
function Village:readMesh()
    if self.mesh.upToDate and self.waiting then
        local corners = self.mesh:triangles()
        self.triangles = {}
        for first = 1, #corners, 6 do
            self.triangles[#self.triangles + 1] = {table.unpack(corners, first, first + 5)}
        end
    end
    self.waiting = not self.mesh.upToDate
end

-- The calls with the crate and the gate on screen.
function Village:source()
    local crate = self.crate
    local lines = {
        'navigation2d.setMesh(scene.world(self), mesh)  -- The world steps the crowd of its agents.',
        "local agent = navigation2d.agent(villager:addComponent('agent2d', {radius = 18, maxSpeed = 130}))",
        "agent:on('arrive', function(event) turnBack(event.partial) end, {owner = self})",
        'agent:walkTo(m.vec2(330, 0))',
        "crate:addComponent('obstacle2d', {shape = 'box', halfExtents = m.vec2(46, 40)})",
        string.format('crate.x, crate.y = %.0f, %.0f  -- The mesh follows the node.', crate.x, crate.y),
        string.format('gate.enabled = %s', tostring(self.closed)),
        'local facesLeft = agent.velocity.x < 0',
    }
    return table.concat(lines, '\n')
end

function Village:update(dt)
    Village.super.update(self, dt)
    self:follow()
    self:watch(dt)
    self:readMesh()
    self:setCode(self:source())

    local walking = 0
    for _, villager in ipairs(self.villagers) do
        walking = walking + (villager.agent.target and 1 or 0)
    end
    local guest = self.guestWay == false and 'No ground lies near that place for the villager in teal' or self.guestGoal and 'The villager in teal is on its way' or 'The villager in teal waits for a tap'
    self:status(string.format('%d of %d villagers walk on a mesh of %d triangles. Obstacles that carve it: %d. %s.', walking, self.crowd.count, self.mesh.polygonCount, self.mesh.obstacleCount, guest))
end

function Village.rect(box)
    return {box.center[1] - box.half[1], box.center[2] - box.half[2], box.half[1] * 2, box.half[2] * 2}
end

-- Paints a box with a terrain tile over and over, at the size closest to the given one that fills the box evenly.
function Village:fill(name, box, layer, size)
    local left, top, width, height = table.unpack(Village.rect(box))
    local columns, rows = math.max(math.floor(width / size + 0.5), 1), math.max(math.floor(height / size + 0.5), 1)
    for row = 0, rows - 1 do
        for column = 0, columns - 1 do
            self.art:tile(name, left + column * width / columns, top + row * height / rows, width / columns + 0.5, height / rows + 0.5, layer)
        end
    end
end

function Village:drawGround()
    self:fill('grass', Village.meadow, -5, Art.tileSize)
    self:fill('water', Village.river, -4, Art.tileSize)
    graphics2d.drawShape(Village.rect(Village.river), {color = '#00000000', borderWidth = 6, borderColor = '#FF2A7F92', layer = -4})
    if self.showMesh and self.triangles then
        for _, triangle in ipairs(self.triangles) do
            graphics2d.drawStroke(triangle, {width = 2, color = '#70FFFFFF', closed = true, layer = -3})
        end
    end
    for _, wall in ipairs(Village.walls) do
        self:fill('stone', wall, 0, Village.wallTile)
        graphics2d.drawShape(Village.rect(wall), {radius = 6, color = '#00000000', borderWidth = 4, borderColor = Art.outline, layer = 1})
    end
    graphics2d.drawShape(Village.rect(Village.gate), {radius = 5, color = self.closed and '#FFB07A44' or '#30B07A44', borderWidth = 4, borderColor = self.closed and Art.outline or '#601E1B33', layer = 1})
end

-- The villagers and the crate draw from the back to the front, so the one that stands lower on the screen covers the one behind it.
function Village:draw(area)
    self:drawGround()
    for _, flag in ipairs(Village.flags) do
        self.art:goal(flag.x, flag.y, 56, 2)
    end
    self.art:goal(Village.island.x, Village.island.y, 56, 2)
    if self.guestGoal then
        graphics2d.drawRing(self.guestGoal.x, self.guestGoal.y, 16, 4, Art.teams.teal.red, {layer = 2})
    end

    table.sort(self.byDepth, function(a, b) return a.node.y < b.node.y end)
    local crate = self.crate
    local front = crate.y + Village.crate.half[2]
    self.art:prop('crate', crate.x, front + 14, Village.crate.size, self:layerAt(front))
    for _, villager in ipairs(self.byDepth) do
        local node = villager.node
        local layer = self:layerAt(node.y)
        Art.shadow(node.x, node.y, 38, layer)
        self.art:character(node.x, node.y + 4, 86, villager.person.team, layer, villager.left)
        if villager.noteLeft > 0 then
            self.art:label(villager.note, node.x, node.y - 104, 22, nil, 2000)
        end
    end
    if not self.dragged then
        self.art:label('Drag the crate', crate.x, crate.y - 78, 22, nil, 2000)
    end
end

-- The layer of what stands at a height of the meadow.
function Village:layerAt(y)
    return 10 + math.floor(y - Village.meadow.center[2] + Village.meadow.half[2])
end

return Village
