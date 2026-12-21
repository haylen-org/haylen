-- Many 3D bodies: thousands of toy blocks, balls and pills poured into a wooden bin as a cloud of layers that drops onto the pile, every one a node of 3D nodes with a body component and a mesh component. The engine places the nodes of the awake bodies and the instances of the nodes that moved, so no Lua runs for each toy, a toy at rest costs nothing, and the pile draws as instances of three meshes. The panel pours and removes toys a thousand at a time and sets off blasts, and a tap blasts the pile where it lands, so the readout shows the bodies that are awake, the nodes that moved and the time of the step.
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local physics3d = require('haylen.physics3d')
local ui = require('haylen.ui')

local Readout = require('categories.stress.readout')
local Stage3D = require('harness.stage3d')
local Tour = require('categories.stress.tour')
local shapes = require('categories.graphics-3d.shapes')

local ManyBodies3D = haylen.class('ManyBodies3D', Stage3D)

ManyBodies3D.yaw = math.rad(-30)
ManyBodies3D.pitch = math.rad(35)

ManyBodies3D.start = 2000
ManyBodies3D.step = 1000
ManyBodies3D.maximum = 8000

-- The bin is this wide inside from its middle and this high, with walls this thick. A pour lays the toys out in layers of this many rows and columns this far apart, the lowest this high over the top of the pile.
ManyBodies3D.half = 5
ManyBodies3D.wallHeight = 4
ManyBodies3D.wall = 0.3
ManyBodies3D.rows = 16
ManyBodies3D.spacing = 0.6
ManyBodies3D.dropHeight = 1.5

-- A blast reaches this far and pushes this hard at its middle, in newton seconds, and its flash lasts this long.
ManyBodies3D.blastRadius = 2.5
ManyBodies3D.blastImpulse = 260
ManyBodies3D.flashTime = 0.4

-- The toys take the colors of the palette of the stage, and the floor of the world reaches as far as the plinth it lies on.
ManyBodies3D.tints = Stage3D.paletteColors({'bad', 'accent', 'good', 'body', 'soft', 'wood'})
ManyBodies3D.floorSize = 60

ManyBodies3D.actions = {
    {name = 'more', type = 'button', bindings = {'key:equal', 'key:keypadAdd', 'button:north'}},
    {name = 'fewer', type = 'button', bindings = {'key:minus', 'key:keypadSubtract', 'button:west'}},
    {name = 'blast', type = 'button', bindings = {'key:b'}},
}

function ManyBodies3D:enter()
    local reach = ManyBodies3D.half + ManyBodies3D.wall
    self:look({bounds = m.box3d({-reach, 0, -reach}, {reach, ManyBodies3D.wallHeight, reach})})
    -- The world of the pane holds the render world of the stage, so the tree of the toys shows its meshes there and builds its bodies in the physics world of the same world.
    local place = self:nodesWorld()
    self.world = physics3d.world(place, {interpolate = true, maxBodies = ManyBodies3D.maximum + 64, maxBodyPairs = 131072, maxContactConstraints = 65536})
    self:buildBin()
    self.tree = nodes3d.tree(place)
    self:makeKinds()
    self.flash = self:renderWorld():add({mesh = shapes.sphere(1), materials = {graphics3d.newMaterial({model = 'unlit', alphaMode = 'blend', baseColor = m.color(Stage3D.palette.accent.color)})}, castsShadows = false, visible = false})

    self.random = m.random(31)
    self.toys = {}
    self:pour(ManyBodies3D.start)

    self.readout = Readout(self, {
        {id = 'bodies', label = 'Bodies'},
        {id = 'awake', label = 'Awake bodies'},
        {id = 'moved', label = 'Nodes that moved'},
        {id = 'stepTime', label = 'Physics step'},
        {id = 'threads', label = 'Threads of the step'},
    })
    self:frame({
        hint = 'Plus and minus or the north and west buttons pour and remove toys, and B sets off a blast in the pile. Toys that rest fall asleep and cost the step almost nothing until a blast wakes them.',
        act = 'Set off a blast',
        actions = ManyBodies3D.actions,
        controls = {
            self.readout.node,
            ui.divider{},
            ui.row{wrap = true, gap = 12,
                ui.button{id = 'add', text = 'Pour ' .. Readout.count(ManyBodies3D.step), variant = 'primary', grow = 1, onClick = function() self:pour(ManyBodies3D.step) end},
                ui.button{id = 'remove', text = 'Remove ' .. Readout.count(ManyBodies3D.step), grow = 1, onClick = function() self:remove(ManyBodies3D.step) end},
            },
            ui.button{id = 'blast', text = 'Blast the pile', onClick = function() self:blastPile() end},
        },
    })
    self:showCode()
    if Tour.wanted(self) then
        Tour(self, self:tourSteps())
    end
end

-- The toys end with the test, with their bodies and instances, before the world and the view they are in.
function ManyBodies3D:exit()
    self.tree:clear()
    ManyBodies3D.super.exit(self)
end

-- The steps of the tour of the automatic run: pouring, blasts, the most toys, removing toys and an empty bin.
function ManyBodies3D:tourSteps()
    local function step(change, text)
        return function()
            change()
            return string.format('%s, %s toys', text, Readout.count(#self.toys))
        end
    end
    return {
        step(function() end, 'pouring'),
        step(function() self:pour(ManyBodies3D.step) end, 'pouring more'),
        step(function() self:blastPile() end, 'a blast'),
        step(function() self:pour(ManyBodies3D.maximum) end, 'pouring the most'),
        step(function() end, 'settling'),
        step(function() self:blastAt(m.vec3(0, 0.5, 0)) end, 'a blast at the floor'),
        step(function() self:remove(3 * ManyBodies3D.step) end, 'removing'),
        step(function() self:remove(ManyBodies3D.maximum) end, 'an empty bin'),
        step(function() self:pour(ManyBodies3D.step) end, 'pouring again'),
    }
end

-- The three kinds of toy, a block, a ball and a pill, each a body component and a mesh of the same size.
function ManyBodies3D:makeKinds()
    local primitives = graphics3d.primitives
    local block, ball, pill = 0.34, 0.2, {radius = 0.14, height = 0.52}
    self.plastic = graphics3d.newMaterial({roughness = 0.5})
    self.kinds = {
        {
            body = {shape = 'box', size = m.vec3(block, block, block), friction = 0.5},
            mesh = graphics3d.newMesh(primitives.box({size = m.vec3(block, block, block)})),
        },
        {
            body = {shape = 'sphere', size = m.vec3(ball * 2, ball * 2, ball * 2), friction = 0.5},
            mesh = graphics3d.newMesh(primitives.sphere({radius = ball})),
        },
        {
            body = {shape = 'capsule', size = m.vec3(pill.radius * 2, pill.height, pill.radius * 2), friction = 0.5},
            mesh = graphics3d.newMesh(primitives.capsule(pill)),
        },
    }
end

-- The floor on the plinth and the four walls of the bin, as static bodies and as meshes.
function ManyBodies3D:buildBin()
    local world, view = self.world, self:renderWorld()
    local half, height, wall = ManyBodies3D.half, ManyBodies3D.wallHeight, ManyBodies3D.wall
    local floor = ManyBodies3D.floorSize
    world:addBody({type = 'static', shape = physics3d.newBox({floor, 1, floor}), position = {0, -0.5, 0}})
    self:ground({size = m.vec2(floor, floor)})
    local box = shapes.box(1)
    local wood = self:material('wood')
    local length = half * 2 + wall * 2
    for _, side in ipairs({{half + wall / 2, 0, wall, length}, {-half - wall / 2, 0, wall, length}, {0, half + wall / 2, length, wall}, {0, -half - wall / 2, length, wall}}) do
        local x, z, width, depth = side[1], side[2], side[3], side[4]
        world:addBody({type = 'static', shape = physics3d.newBox({width, height, depth}), position = {x, height / 2, z}})
        view:add({mesh = box, materials = {wood}, transform = m.compose({x, height / 2, z}, m.quat(), {width, height, depth})})
    end
end

-- Lays out up to `count` toys in layers over the pile, each a node of a random kind, turn and tint with a body and a mesh, which drop onto it together.
function ManyBodies3D:pour(count)
    local random, toys, tints = self.random, self.toys, ManyBodies3D.tints
    local rows, spacing = ManyBodies3D.rows, ManyBodies3D.spacing
    local bottom = self:pileTop() + ManyBodies3D.dropHeight
    local first = #toys + 1
    for index = first, math.min(ManyBodies3D.maximum, #toys + count) do
        local place = index - first
        local layer, cell = place // (rows * rows), place % (rows * rows)
        local x = (cell % rows - (rows - 1) / 2) * spacing + random:range(-0.04, 0.04)
        local z = (cell // rows - (rows - 1) / 2) * spacing + random:range(-0.04, 0.04)
        local kind = self.kinds[random:integer(1, #self.kinds)]
        local rotation = m.fromAxisAngle(random:onSphere(1), random:range(0, math.pi * 2))
        local toy = self.tree:add({position = m.vec3(x, bottom + layer * spacing, z), rotation = rotation})
        toy:addComponent('body3d', kind.body)
        local mesh = toy:addComponent('mesh3d', {tint = tints[random:integer(1, #tints)]})
        graphics3d.setMesh(mesh, kind.mesh, {self.plastic})
        toys[index] = toy
    end
    self:showCode()
end

-- The height of the highest toy, or the floor of the bin.
function ManyBodies3D:pileTop()
    local top = 0
    for _, toy in ipairs(self.toys) do
        top = math.max(top, toy.y)
    end
    return top
end

-- Removes the toys added last, whose bodies and instances go with their nodes.
function ManyBodies3D:remove(count)
    local toys = self.toys
    for _ = 1, math.min(count, #toys) do
        table.remove(toys):destroy()
    end
    self:showCode()
end

-- Pushes the toys around the point away from it, and shows a flash there.
function ManyBodies3D:blastAt(point)
    self.world:explode({center = point, radius = ManyBodies3D.blastRadius, impulse = ManyBodies3D.blastImpulse, falloff = 'linear'})
    self.flashPoint = point
    self.flashAge = 0
end

-- A blast at a random toy of the pile, for the keyboard, gamepads and remotes.
function ManyBodies3D:blastPile()
    local toys = self.toys
    if #toys == 0 then
        self:blastAt(m.vec3(0, 0.5, 0))
        return
    end
    self:blastAt(toys[self.random:integer(1, #toys)].position)
end

-- A tap or the action button sets off a blast where the ray first meets a toy, a wall or the ground.
function ManyBodies3D:act(ray)
    local hit = self.world:raycast(m.ray3d(ray.origin, ray.direction))
    if hit then
        self:blastAt(hit.point)
    end
end

-- The flash of a blast grows and fades.
function ManyBodies3D:showFlash(dt)
    if not self.flashAge then
        return
    end
    self.flashAge = self.flashAge + dt
    local progress = self.flashAge / ManyBodies3D.flashTime
    if progress >= 1 then
        self.flashAge = nil
        self.flash.visible = false
        return
    end
    local radius = ManyBodies3D.blastRadius * (0.2 + 0.8 * progress)
    self.flash.visible = true
    self.flash.transform = m.compose(self.flashPoint, m.quat(), {radius, radius, radius})
    self.flash.tint = {r = 1, g = 1, b = 1, a = 0.6 * (1 - progress)}
end

-- The card follows the count of toys on screen.
function ManyBodies3D:showCode()
    local lines = {
        'local world = physics3d.world(scene.world(self), {interpolate = true, maxBodyPairs = 131072})',
        'local view = graphics3d.renderWorld(scene.world(self))',
        'local tree = nodes3d.tree(scene.world(self))',
        'local toy = tree:add({position = spout, rotation = turn})',
        "toy:addComponent('body3d', {shape = 'capsule', size = m.vec3(0.28, 0.52, 0.28), friction = 0.5})",
        string.format("graphics3d.setMesh(toy:addComponent('mesh3d', {tint = red}), pill, {plastic})  -- %s toys.", Readout.count(#self.toys)),
    }
    self:setCode(table.concat(lines, '\n'))
end

function ManyBodies3D:fixedUpdate(step)
    debugging.beginScope('physicsStep')
    self.world:step(step)
    debugging.endScope()
end

function ManyBodies3D:update(dt)
    ManyBodies3D.super.update(self, dt)
    if input.pressed('more') then
        self:pour(ManyBodies3D.step)
    end
    if input.pressed('fewer') then
        self:remove(ManyBodies3D.step)
    end
    if input.pressed('blast') then
        self:blastPile()
    end
    self:showFlash(dt)

    if self.readout:update(dt) then
        local stats = self.world:stats()
        local step = Readout.scope('physicsStep')
        local readout = self.readout
        readout:show('bodies', Readout.count(#self.toys))
        readout:show('awake', Readout.count(stats.activeBodies))
        readout:show('moved', Readout.count(self.tree.updatedCount))
        readout:show('stepTime', Readout.milliseconds(step))
        readout:show('threads', tostring(stats.stepThreads))
        local threads = stats.stepThreads == 1 and '1 thread' or string.format('%d threads', stats.stepThreads)
        self:status(string.format('%s toys, %s of them awake, stepped in %.2f ms on %s, at %.0f frames per second.', Readout.count(#self.toys), Readout.count(stats.activeBodies), step, threads, readout.stats.frame.fps))
    end
end

return ManyBodies3D
