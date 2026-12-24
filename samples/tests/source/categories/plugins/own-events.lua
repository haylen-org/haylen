-- Events of a component of an app: a lever, a type of the app, tells that it was pulled, and a door and a lamp, two other types, hear it by its name, so none of them knows the others. The three gates of a wall stand in 3D, and the plan beside them holds the same gates as nodes of 2D with the very same types. A tap on a gate pulls its lever in both, every door that hears it slides up and every lamp lights, while the script of the test listens to the levers of the wall too and counts what they tell, until the toggle ends its listeners.
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local NodeMeshes = require('categories.animation-3d.node-meshes')
local Props = require('categories.nodes-3d.props')
local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local parts = require('categories.animation-3d.parts')

local OwnEvents = haylen.class('OwnEvents', Stage3D)

OwnEvents.yaw = math.rad(-20)
OwnEvents.pitch = math.rad(14)

-- The middles of the gates along the wall, the inside of a gate, how far its door slides and how thick the wall is, in meters.
OwnEvents.places = {-1.7, 0, 1.7}
OwnEvents.opening = m.vec2(0.9, 1.4)
OwnEvents.lift = 1.15
OwnEvents.depth = 0.3
OwnEvents.wall = m.box3d({-2.7, 0, -0.15}, {2.7, 2.2, 0.15})
OwnEvents.bounds = m.box3d({-2.7, 0, -0.3}, {2.7, 2.6, 0.7})

-- How fast a lever and a door move, as the share of their way in a second.
OwnEvents.speed = 2.5

-- The plan: its size and its margin in the units of the screen, and the units of one meter.
OwnEvents.plan = m.vec2(300, 150)
OwnEvents.planMargin = 16
OwnEvents.planScale = 50

OwnEvents.colors = {wall = '#FF8C8274', door = '#FFB9773F', lever = '#FF8FB0FF', dark = '#FF4A4F63', lit = '#FFFFD166'}

OwnEvents.claim = 'A door hears the lever of its node in 2D and in 3D'

OwnEvents.code = [[
nodes.addComponentType({name = 'lever', emits = {'pulled'}, properties = {down = false}, update = function(self)
    if self.down ~= self.told then
        self.told = self.down
        self.component:emit('pulled')
    end
end}, {owner = self})
nodes.addComponentType({name = 'door', properties = {open = false}, events = {lever = {pulled = function(self) self.open = not self.open end}}}, {owner = self})
plan:add({components = {lever = {}, door = {}}})  wall:add({components = {lever = {}, door = {}}})  -- 2D and 3D alike.
gate:component('lever'):on('pulled', count, {owner = self})]]

function OwnEvents:enter()
    self.trees = {plan = nodes2d.tree(scene.world(self)), wall = nodes3d.tree(self:nodesWorld())}
    self.meshes = NodeMeshes(self:renderWorld())
    self.pulls, self.counted, self.time, self.toured, self.told = 0, 0, 0, false, false
    self.results = Results(self.entry.code)
    self:addTypes()
    self:buildWall()
    self:buildGates()
    self:listen(true)

    self:look({bounds = OwnEvents.bounds, yaw = OwnEvents.yaw, pitch = OwnEvents.pitch})
    self:ground()
    for index, x in ipairs(OwnEvents.places) do
        self:label({text = 'Gate ' .. index, at = m.vec3(x, OwnEvents.wall.max.y, 0), around = m.box3d({x - OwnEvents.opening.x / 2, 0, OwnEvents.wall.min.z}, {x + OwnEvents.opening.x / 2, OwnEvents.bounds.max.y, OwnEvents.wall.max.z}), side = 'above'})
    end
    self:frame({
        hint = 'Tap a gate, and its lever swings, its door slides up and its lamp lights, on the wall in 3D and on the plan in 2D at once. The door and the lamp only name the event "pulled" of the type "lever". The script of the test hears the levers of the wall the same way and counts their pulls until you end its listeners.',
        code = OwnEvents.code,
        act = 'Pull the lever of a gate',
        controls = {
            ui.button{id = 'all', text = 'Pull every lever', onClick = function() self:pullAll() end},
            ui.toggle{id = 'listen', text = 'The script counts the pulls', checked = true, onChange = function(event) self:listen(event.checked) end},
        },
    })
end

-- The lever names the event that it tells, and the door and the lamp name the event of the lever that their node holds. The same hooks run on nodes of 2D and of 3D, whose parts are children of the gate.
function OwnEvents:addTypes()
    nodes.addComponentType({
        name = 'lever',
        emits = {'pulled'},
        properties = {down = false, swing = 0},
        start = function(lever) lever.told = lever.down end,
        update = function(lever, seconds)
            lever.swing = OwnEvents.approach(lever.swing, lever.down, seconds)
            if lever.down ~= lever.told then
                lever.told = lever.down
                lever.component:emit('pulled')
            end
        end,
    }, {owner = self})
    nodes.addComponentType({
        name = 'door',
        properties = {open = false, lift = OwnEvents.lift},
        start = function(door)
            door.share = 0
            door.leaf = door.node:find('Leaf')
            door.home = door.leaf.position.y
        end,
        update = function(door, seconds)
            door.share = OwnEvents.approach(door.share, door.open, seconds)
            local place = door.leaf.position
            place.y = door.home + door.lift * door.share
            door.leaf.position = place
        end,
        events = {lever = {pulled = function(door) door.open = not door.open end}},
    }, {owner = self})
    nodes.addComponentType({
        name = 'lamp',
        properties = {lit = false},
        events = {lever = {pulled = function(lamp) lamp.lit = not lamp.lit end}},
    }, {owner = self})
end

function OwnEvents.approach(share, on, seconds)
    local step = OwnEvents.speed * seconds
    return on and math.min(1, share + step) or math.max(0, share - step)
end

-- Listens to the levers of the wall from outside of their nodes, or ends the listeners, which the doors and the lamps never notice.
function OwnEvents:listen(on)
    for _, gate in ipairs(self.gates) do
        if on then
            gate.listener = gate.wall:component('lever'):on('pulled', function() self.counted = self.counted + 1 end, {owner = self})
        else
            gate.listener:disconnect()
        end
    end
end

-- The wall in 3D, a pillar on each side of every gate with a beam over them.
function OwnEvents:buildWall()
    local wall, half = OwnEvents.wall, OwnEvents.opening.x / 2
    local stone = parts.material('stone')
    local from = wall.min.x
    for index = 1, #OwnEvents.places + 1 do
        local to = OwnEvents.places[index] and OwnEvents.places[index] - half or wall.max.x
        local size = m.vec3(to - from, wall.max.y, OwnEvents.depth)
        self:renderWorld():add({mesh = Props.roundedBox(size, 0.03), materials = {stone}, transform = m.compose({(from + to) / 2, size.y / 2, 0})})
        from = to + OwnEvents.opening.x
    end
    local beam = m.vec3(wall.max.x - wall.min.x, wall.max.y - OwnEvents.opening.y, OwnEvents.depth)
    self:renderWorld():add({mesh = Props.roundedBox(beam, 0.03), materials = {stone}, transform = m.compose({0, wall.max.y - beam.y / 2, 0})})
end

-- Builds the gates of both trees, each a node with the three types and a child for its door.
function OwnEvents:buildGates()
    self.gates = {}
    local opening = OwnEvents.opening
    local leaf, wood = Props.roundedBox(m.vec3(opening.x + 0.06, opening.y + 0.02, 0.08), 0.02), parts.material('coral')
    local arm, metal = Props.roundedBox(m.vec3(0.06, 0.34, 0.06), 0.02), self:material('body')
    local bulb, unlit = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 0.09})), parts.material(OwnEvents.colors.dark)
    for index, x in ipairs(OwnEvents.places) do
        local wall = self.trees.wall:add({name = 'Gate ' .. index, position = m.vec3(x, 0, 0)})
        local plan = self.trees.plan:add({name = 'Gate ' .. index, x = x, y = 0})
        local gate = {wall = wall, plan = plan}
        self.meshes:add(wall:add({name = 'Leaf', position = m.vec3(0, opening.y / 2, -0.08)}), leaf, wood, m.mat4())
        plan:add({name = 'Leaf', x = 0, y = opening.y / 2})
        gate.arm = wall:add({name = 'Arm', position = m.vec3(opening.x / 2 + 0.16, 0.9, OwnEvents.depth / 2 + 0.04)})
        self.meshes:add(gate.arm, arm, metal, m.compose({0, 0.15, 0}))
        local over = m.compose({x, opening.y + 0.32, OwnEvents.depth / 2 + 0.05})
        gate.dark = self:renderWorld():add({mesh = bulb, materials = {unlit}, transform = over})
        gate.glow = self:renderWorld():add({mesh = bulb, materials = {self:material('accent', {emissive = 6})}, transform = over, visible = false})
        for _, node in ipairs({wall, plan}) do
            node:addComponent('lever', {})
            node:addComponent('door', {})
            node:addComponent('lamp', {})
        end
        self.gates[index] = gate
    end
end

-- Moves the lever of a gate on the wall and on the plan, each through a property of its own component, which then tells of it.
function OwnEvents:pull(index)
    local gate = self.gates[index]
    self.pulls = self.pulls + 1
    for _, node in ipairs({gate.wall, gate.plan}) do
        local lever = node:component('lever')
        lever:set('down', not lever:get('down'))
    end
end

function OwnEvents:pullAll()
    for index = 1, #self.gates do
        self:pull(index)
    end
end

-- A tap on the wall pulls the lever of the gate nearest to it.
function OwnEvents:act(ray)
    local hit = ray:cast(OwnEvents.wall)
    if not hit then
        return
    end
    local nearest = 1
    for index, x in ipairs(OwnEvents.places) do
        if math.abs(hit.point.x - x) < math.abs(hit.point.x - OwnEvents.places[nearest]) then
            nearest = index
        end
    end
    self:pull(nearest)
end

-- The height of the door of a gate over its sill, which the hooks of both trees reach alike.
function OwnEvents.raised(gate)
    return gate:find('Leaf').position.y - OwnEvents.opening.y / 2
end

-- Whether the door of a gate heard its lever: each pull turns both over, so they agree however often the person pulled.
function OwnEvents.heard(gate)
    return gate:component('door'):get('open') == gate:component('lever'):get('down')
end

-- Pulls the lever of the middle gate once, so the test shows what it is about by itself, and tells whether both doors heard it.
function OwnEvents:followTour(dt)
    self.time = self.time + dt
    if not self.toured and self.time > 0.5 then
        self.toured = true
        self:pull(2)
    elseif not self.told and self.time > 1.5 then
        local gate = self.gates[2]
        local wall, plan = OwnEvents.raised(gate.wall), OwnEvents.raised(gate.plan)
        local heard = OwnEvents.heard(gate.wall) and OwnEvents.heard(gate.plan)
        self.told = true
        self.results:set('heard', heard and 'pass' or 'fail', OwnEvents.claim, string.format('After the lever moved, the door of the wall stands %.2f meters up and that of the plan %.2f.', wall, plan))
    end
end

function OwnEvents:hasPendingSteps()
    return not self.told
end

function OwnEvents:update(dt)
    OwnEvents.super.update(self, dt)
    self:followTour(dt)
    local open = 0
    for _, gate in ipairs(self.gates) do
        local swing = gate.wall:component('lever'):get('swing')
        gate.arm.rotation = m.fromAxisAngle(m.vec3(1, 0, 0), swing * 2.2)
        gate.glow.visible = gate.wall:component('lamp'):get('lit')
        gate.dark.visible = not gate.glow.visible
        open = open + (gate.wall:component('door'):get('open') and 1 or 0)
    end
    self:status(string.format('Pulls %d, open doors %d of %d, pulls that the script counted %d', self.pulls, open, #self.gates, self.counted))
end

-- The components move their nodes in the update of the trees, so the meshes follow them just before the frame draws.
function OwnEvents:render()
    self.meshes:place()
    OwnEvents.super.render(self)
end

-- Draws the plan of the wall from the nodes of 2D: the doors where the hooks moved them, the levers and the lamps.
function OwnEvents:draw()
    local size, scale, view = OwnEvents.plan, OwnEvents.planScale, self.stage
    local left, top = view.x + OwnEvents.planMargin, view.y + view.height - size.y - OwnEvents.planMargin
    local floor, middle = top + size.y - 14, left + size.x / 2
    local colors, opening = OwnEvents.colors, OwnEvents.opening
    graphics2d.drawShape({left, top, size.x, size.y}, {radius = 12, color = '#E6232938', borderWidth = 2, borderColor = Test.line, layer = 40})
    Test.caption('The plan, nodes of 2D', left + 12, top + 8, {size = 16, layer = 44})
    graphics2d.drawRect({left + 12, floor - 2 * scale, size.x - 24, 2 * scale}, colors.wall, {layer = 41})
    for index, gate in ipairs(self.gates) do
        local x = middle + OwnEvents.places[index] * scale
        local width, height = opening.x * scale, opening.y * scale
        graphics2d.drawRect({x - width / 2, floor - height, width, height}, Test.stageColor, {layer = 42})
        local open = math.min(OwnEvents.raised(gate.plan) * scale, height)
        graphics2d.drawRect({x - width / 2 + 2, floor - height, width - 4, height - open}, colors.door, {layer = 43})
        local turn = gate.plan:component('lever'):get('swing') * 2.2
        local handX, handY = x + width / 2 + 9, floor - 44
        graphics2d.drawLine(handX, handY, handX, handY - math.cos(turn) * 16, 5, colors.lever, {layer = 44})
        graphics2d.drawCircle(x, floor - height - 12, 6, gate.plan:component('lamp'):get('lit') and colors.lit or colors.dark, {layer = 44})
    end
end

return OwnEvents
