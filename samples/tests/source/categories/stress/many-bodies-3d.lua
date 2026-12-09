-- Many 3D bodies: thousands of toy blocks, balls and pills poured into a wooden bin as a cloud of layers that drops onto the pile, every one a rigid body of 3D physics. Each frame one call reads the place and turn of every body into a float buffer and one call places every mesh instance from it, so no Lua runs for each body, the renderer sends the GPU only the toys that moved, and the pile draws as instances of three meshes. The panel pours and removes toys a thousand at a time and sets off blasts, and a tap blasts the pile where it lands, so the readout shows the bodies that are awake, the time of the step and the time of the hand-over.
local collections = require('haylen.collections')
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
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

-- Faces whose normals meet within this angle share them, so balls and pills draw smooth while the edges of the blocks stay sharp.
ManyBodies3D.smoothing = math.rad(46)

ManyBodies3D.tints = {
    {r = 1, g = 0.45, b = 0.4, a = 1}, {r = 1, g = 0.78, b = 0.3, a = 1}, {r = 0.45, g = 0.88, b = 0.62, a = 1},
    {r = 0.45, g = 0.68, b = 1, a = 1}, {r = 0.75, g = 0.55, b = 1, a = 1}, {r = 1, g = 0.62, b = 0.45, a = 1},
}

ManyBodies3D.actions = {
    {name = 'more', type = 'button', bindings = {'key:equal', 'key:keypadAdd', 'button:north'}},
    {name = 'fewer', type = 'button', bindings = {'key:minus', 'key:keypadSubtract', 'button:west'}},
    {name = 'blast', type = 'button', bindings = {'key:b'}},
}

ManyBodies3D.code = [[
local world = physics3d.newWorld({interpolate = true, maxBodyPairs = 131072, maxContactConstraints = 65536})
bodies[index] = world:addBody({shape = block, position = spout, rotation = turn, friction = 0.5})
world:readTransforms(bodies, places, 1, true)  -- 7 floats for each body.
view:writeTransforms(meshes, places)  -- 2,000 bodies in one call.
print(world:stats().activeBodies, world:stats().stepMilliseconds)]]

function ManyBodies3D:enter()
    self.world = physics3d.newWorld({owner = self, interpolate = true, maxBodies = ManyBodies3D.maximum + 64, maxBodyPairs = 131072, maxContactConstraints = 65536})
    self:buildBin()
    self.kinds = {}
    for _, shape in ipairs({physics3d.newBox({0.34, 0.34, 0.34}), physics3d.newSphere(0.2), physics3d.newCapsule(0.52, 0.14)}) do
        local mesh = graphics3d.newMesh({positions = shape:triangles(), generateNormals = ManyBodies3D.smoothing})
        self.kinds[#self.kinds + 1] = {shape = shape, mesh = mesh, material = graphics3d.newMaterial({roughness = 0.5})}
    end
    self.flash = self:renderWorld():add({mesh = shapes.sphere(1), materials = {graphics3d.newMaterial({model = 'unlit', alphaMode = 'blend', baseColor = {r = 1, g = 0.85, b = 0.5, a = 1}})}, castsShadows = false, visible = false})

    self.random = m.random(31)
    self.bodies, self.meshes = {}, {}
    self.places = collections.newFloatBuffer(7 * ManyBodies3D.maximum)
    self:pour(ManyBodies3D.start)
    self.orbit:frame(m.box({-ManyBodies3D.half - 1, 0, -ManyBodies3D.half - 1}, {ManyBodies3D.half + 1, ManyBodies3D.wallHeight + 2, ManyBodies3D.half + 1}))

    self.readout = Readout(self, {
        {id = 'bodies', label = 'Bodies'},
        {id = 'awake', label = 'Awake bodies'},
        {id = 'stepTime', label = 'Physics step'},
        {id = 'threads', label = 'Threads of the step'},
        {id = 'handOverTime', label = 'Hand-over in Lua'},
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

-- The steps of the tour of the automatic run: pouring, blasts, the most toys, removing toys and an empty bin.
function ManyBodies3D:tourSteps()
    local function step(change, text)
        return function()
            change()
            return string.format('%s, %s toys', text, Readout.count(#self.bodies))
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

-- The ground and the four walls of the bin, as static bodies and as meshes.
function ManyBodies3D:buildBin()
    local world, view = self.world, self:renderWorld()
    local half, height, wall = ManyBodies3D.half, ManyBodies3D.wallHeight, ManyBodies3D.wall
    world:addBody({type = 'static', shape = physics3d.newBox({60, 1, 60}), position = {0, -0.5, 0}})
    view:add({mesh = shapes.floor(60), materials = {graphics3d.newMaterial({baseColor = {r = 0.55, g = 0.6, b = 0.5, a = 1}, roughness = 0.9})}, castsShadows = false})
    local box = shapes.box(1)
    local wood = graphics3d.newMaterial({baseColor = {r = 0.72, g = 0.52, b = 0.34, a = 1}, roughness = 0.75})
    local length = half * 2 + wall * 2
    for _, side in ipairs({{half + wall / 2, 0, wall, length}, {-half - wall / 2, 0, wall, length}, {0, half + wall / 2, length, wall}, {0, -half - wall / 2, length, wall}}) do
        local x, z, width, depth = side[1], side[2], side[3], side[4]
        world:addBody({type = 'static', shape = physics3d.newBox({width, height, depth}), position = {x, height / 2, z}})
        view:add({mesh = box, materials = {wood}, transform = m.compose({x, height / 2, z}, m.quat(), {width, height, depth})})
    end
end

-- Lays out up to `count` toys in layers over the pile, each of a random kind, turn, spin and tint, which drop onto it together.
function ManyBodies3D:pour(count)
    local random, view = self.random, self:renderWorld()
    local rows, spacing = ManyBodies3D.rows, ManyBodies3D.spacing
    local bottom = self:pileTop() + ManyBodies3D.dropHeight
    local first = #self.bodies + 1
    for index = first, math.min(ManyBodies3D.maximum, #self.bodies + count) do
        local place = index - first
        local layer, cell = place // (rows * rows), place % (rows * rows)
        local x = (cell % rows - (rows - 1) / 2) * spacing + random:range(-0.04, 0.04)
        local z = (cell // rows - (rows - 1) / 2) * spacing + random:range(-0.04, 0.04)
        local kind = self.kinds[random:integer(1, #self.kinds)]
        local rotation = m.fromAxisAngle(random:onSphere(1), random:range(0, math.pi * 2))
        self.bodies[index] = self.world:addBody({shape = kind.shape, position = {x, bottom + layer * spacing, z}, rotation = rotation, angularVelocity = random:inSphere(2), friction = 0.5})
        self.meshes[index] = view:add({mesh = kind.mesh, materials = {kind.material}, tint = ManyBodies3D.tints[random:integer(1, #ManyBodies3D.tints)]})
    end
    self:showCode()
end

-- The height of the highest toy as of the last hand-over, or the floor of the bin.
function ManyBodies3D:pileTop()
    local top, places = 0, self.places
    for index = 1, self.shown or 0 do
        top = math.max(top, places[(index - 1) * 7 + 2])
    end
    return top
end

-- Removes the toys added last.
function ManyBodies3D:remove(count)
    local view = self:renderWorld()
    for index = #self.bodies, math.max(1, #self.bodies - count + 1), -1 do
        self.bodies[index]:destroy()
        view:remove(self.meshes[index])
        self.bodies[index], self.meshes[index] = nil, nil
    end
    self.shown = math.min(self.shown or 0, #self.bodies)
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
    if #self.bodies == 0 then
        self:blastAt(m.vec3(0, 0.5, 0))
        return
    end
    self:blastAt(self.bodies[self.random:integer(1, #self.bodies)].position)
end

-- A tap or the action button sets off a blast where the ray first meets a toy, a wall or the ground.
function ManyBodies3D:act(ray)
    local hit = self.world:raycast(m.ray3d(ray.origin, ray.direction))
    if hit then
        self:blastAt(hit.point)
    end
end

-- Reads every body into the float buffer in one call and places every mesh instance from it in one call, which takes the toys at rest as no change.
function ManyBodies3D:handOver()
    self.shown = #self.bodies
    if self.shown == 0 then
        return
    end
    self.world:readTransforms(self.bodies, self.places, 1, true)
    self:renderWorld():writeTransforms(self.meshes, self.places)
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
        'local world = physics3d.newWorld({interpolate = true, maxBodyPairs = 131072, maxContactConstraints = 65536})',
        'bodies[index] = world:addBody({shape = block, position = spout, rotation = turn, friction = 0.5})',
        'world:readTransforms(bodies, places, 1, true)  -- 7 floats for each body.',
        string.format('view:writeTransforms(meshes, places)  -- %s bodies in one call.', Readout.count(#self.bodies)),
        'print(world:stats().activeBodies, world:stats().stepMilliseconds)',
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

    debugging.beginScope('handOver')
    self:handOver()
    debugging.endScope()
    self:showFlash(dt)

    if self.readout:update(dt) then
        local stats = self.world:stats()
        local step = Readout.scope('physicsStep')
        local readout = self.readout
        readout:show('bodies', Readout.count(#self.bodies))
        readout:show('awake', Readout.count(stats.activeBodies))
        readout:show('stepTime', Readout.milliseconds(step))
        readout:show('threads', tostring(stats.stepThreads))
        readout:show('handOverTime', Readout.milliseconds(Readout.scope('handOver')))
        local threads = stats.stepThreads == 1 and '1 thread' or string.format('%d threads', stats.stepThreads)
        self:status(string.format('%s toys, %s of them awake, stepped in %.2f ms on %s, at %.0f frames per second.', Readout.count(#self.bodies), Readout.count(stats.activeBodies), step, threads, readout.stats.frame.fps))
    end
end

return ManyBodies3D
