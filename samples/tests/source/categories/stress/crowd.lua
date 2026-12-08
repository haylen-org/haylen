-- Crowd: up to a thousand walkers cross a town square around a fountain and planters. A navigation mesh baked from the square on the task pool carries a crowd of agents that keep clear of each other and of the obstacles, one pose batch walks every character with one clip of seven bones on the job system, and the parts of each character, a body, a head, two arms and two legs, follow their joints through the palettes of the batch, all of them placed from one float buffer in one call. The panel sets the count of walkers, stops the animation and scatters the crowd, and a tap calls every walker to a point of the square.
local animation3d = require('haylen.animation3d')
local collections = require('haylen.collections')
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Lathe = require('categories.stress.lathe')
local Readout = require('categories.stress.readout')
local Stage3D = require('harness.stage3d')
local Tour = require('categories.stress.tour')
local shapes = require('categories.graphics-3d.shapes')

local Crowd = haylen.class('Crowd3D', Stage3D)

Crowd.yaw = math.rad(-30)
Crowd.pitch = math.rad(40)

Crowd.start = 200
Crowd.step = 100
Crowd.maximum = 1000

-- The square spans this many meters from its middle, and the fountain in its middle and the planters around it are this wide and high.
Crowd.extent = 25
Crowd.fountainRadius = 3
Crowd.planterRing = 13
Crowd.planterHalf = 1.2
Crowd.obstacleHeight = 1

-- A walker reaches its goal within this many meters and then walks to another, and the walkers that a tap calls stay around the point for this many seconds.
Crowd.arrival = 1.2
Crowd.callTime = 6
Crowd.callRadius = 5

-- The bones of a walker with their places at rest, their parents counted from 1, and the joint and the part of the body that each part follows.
Crowd.bones = {
    {name = 'Hips', position = {0, 0.62, 0}},
    {name = 'Body', parent = 1},
    {name = 'Head', parent = 2, position = {0, 0.55, 0}},
    {name = 'ArmL', parent = 2, position = {0.27, 0.45, 0}},
    {name = 'ArmR', parent = 2, position = {-0.27, 0.45, 0}},
    {name = 'LegL', parent = 1, position = {0.12, 0, 0}},
    {name = 'LegR', parent = 1, position = {-0.12, 0, 0}},
}
Crowd.parts = {
    {bone = 2, mesh = 'body', tinted = true},
    {bone = 3, mesh = 'head'},
    {bone = 4, mesh = 'armL'},
    {bone = 5, mesh = 'armR'},
    {bone = 6, mesh = 'legL'},
    {bone = 7, mesh = 'legR'},
}

-- The levels of detail of every part: a character far away keeps its shape with fewer faces.
Crowd.levels = {{segments = 10, rings = 6}, {segments = 6, rings = 4, screenSize = 0.05}, {segments = 4, rings = 3, screenSize = 0.015}}

Crowd.shirts = {
    {r = 1, g = 0.45, b = 0.4, a = 1}, {r = 1, g = 0.78, b = 0.3, a = 1}, {r = 0.45, g = 0.88, b = 0.62, a = 1},
    {r = 0.45, g = 0.68, b = 1, a = 1}, {r = 0.75, g = 0.55, b = 1, a = 1}, {r = 0.95, g = 0.95, b = 0.95, a = 1},
}

Crowd.actions = {
    {name = 'more', type = 'button', bindings = {'key:equal', 'key:keypadAdd', 'button:north'}},
    {name = 'fewer', type = 'button', bindings = {'key:minus', 'key:keypadSubtract', 'button:west'}},
    {name = 'scatter', type = 'button', bindings = {'key:r'}},
    {name = 'animate', type = 'button', bindings = {'key:m'}},
}

Crowd.code = [[
local crowd = navigation3d.newCrowd(square, {maxAgents = 1000, maxAgentRadius = 0.35})
crowd:addAgent({position = spot, radius = 0.3, height = 1.5, maxSpeed = 1.4, separation = true})
crowd:step(dt)  -- 200 walkers on the job system.
batch:update(dt)  -- One pose batch walks every character.
batch:readPalettes(palettes)  -- 7 joints of 12 floats each.
world:setTransforms(parts, buffer)  -- 1,200 parts follow their joints.]]

-- The rings of the parts of a walker from the top down, in the space of the walker standing at rest, with linear colors: a light shirt that the tint of each walker colors, skin, hair, trousers and shoes.
function Crowd.shapes()
    local shirt, belt, skin, hair, trousers, shoes = {1, 1, 1}, {0.16, 0.16, 0.18}, {0.9, 0.55, 0.38}, {0.26, 0.14, 0.07}, {0.12, 0.16, 0.3}, {0.08, 0.08, 0.09}
    local function arm(side)
        return {{profile = {{0, 1.1, skin}, {0.065, 1.09, skin}, {0.065, 0.78, skin}, {0.07, 0.74, skin}, {0, 0.7, skin}}, center = {side * 0.29, 0, 0}}}
    end
    local function leg(side)
        return {{profile = {{0, 0.62, trousers}, {0.085, 0.6, trousers}, {0.08, 0.12, trousers}, {0.09, 0.1, shoes}, {0.09, 0, shoes}, {0, 0, shoes}}, center = {side * 0.11, 0, 0}}}
    end
    return {
        body = {{profile = {{0, 1.13, shirt}, {0.17, 1.12, shirt}, {0.23, 1.02, shirt}, {0.22, 0.8, shirt}, {0.2, 0.66, belt}, {0.19, 0.58, belt}, {0, 0.56, belt}}}},
        head = {{profile = function(rings)
            return Lathe.ball(0.17, rings, function(band) return band <= math.max(1, rings * 0.35) and hair or skin end)
        end, center = {0, 1.33, 0}}},
        armL = arm(1),
        armR = arm(-1),
        legL = leg(1),
        legR = leg(-1),
    }
end

-- A turn around the x axis and around the y axis, as the four numbers of a quaternion.
function Crowd.turnX(angle)
    return math.sin(angle / 2), 0, 0, math.cos(angle / 2)
end

function Crowd.turnY(angle)
    return 0, math.sin(angle / 2), 0, math.cos(angle / 2)
end

-- The walk of one second: the legs swing against each other, each arm against its leg, the hips rise as the legs pass and the body sways.
function Crowd.walkClip()
    local times = {0, 0.25, 0.5, 0.75, 1}
    local swing = {0.5, 0, -0.5, 0, 0.5}
    local function turns(scale, turn)
        local values = {}
        for _, angle in ipairs(swing) do
            local x, y, z, w = turn(angle * scale)
            values[#values + 1], values[#values + 2], values[#values + 3], values[#values + 4] = x, y, z, w
        end
        return values
    end
    local function rotation(bone, scale, turn)
        return animation3d.newTrack({target = bone, property = 'rotation', type = 'quat', times = times, values = turns(scale, turn or Crowd.turnX)})
    end
    return animation3d.newClip({name = 'walk', duration = 1, tracks = {
        rotation('LegL', 1),
        rotation('LegR', -1),
        rotation('ArmL', -0.8),
        rotation('ArmR', 0.8),
        rotation('Body', 0.12, Crowd.turnY),
        animation3d.newTrack({target = 'Hips', property = 'position', type = 'vec3', times = times, values = {0, 0.62, 0, 0, 0.65, 0, 0, 0.62, 0, 0, 0.65, 0, 0, 0.62, 0}}),
    }})
end

-- The skin of the walkers: a joint for each bone whose inverse bind matrix takes a point of the walker at rest into the space of its bone, so each part follows its joint as a mesh weighted fully to one joint does.
function Crowd.skin()
    local bones, rests = {}, {}
    for index, bone in ipairs(Crowd.bones) do
        local position = m.vec3(table.unpack(bone.position or {0, 0, 0}))
        bones[index] = {name = bone.name, parent = bone.parent, position = position}
        rests[index] = bone.parent and rests[bone.parent] + position or position
    end
    local skeleton = animation3d.newSkeleton(bones)
    local joints = {}
    for index, rest in ipairs(rests) do
        joints[index] = {bone = index, inverseBindMatrix = m.compose(-rest)}
    end
    return animation3d.newSkin(skeleton, joints)
end

function Crowd:enter()
    local world = self:renderWorld()
    self:buildSquare(world)
    self.meshes = {}
    for name, shape in pairs(Crowd.shapes()) do
        self.meshes[name] = Lathe.mesh(shape, Crowd.levels, 'stress-walker-' .. name)
    end
    self.cloth = graphics3d.newMaterial({roughness = 0.75})
    -- Where the palette entry of the joint of each part starts within the palette of a walker.
    self.jointOffsets = {}
    for part, description in ipairs(Crowd.parts) do
        self.jointOffsets[part] = (description.bone - 1) * 12
    end
    self.walk = Crowd.walkClip()
    self.batch = animation3d.newPoseBatch(Crowd.skin())
    self.palettes = collections.newFloatBuffer(self.batch.paletteSize * Crowd.maximum)
    self.partBuffer = collections.newFloatBuffer(16 * #Crowd.parts * Crowd.maximum)
    self.positions = collections.newFloatBuffer(3 * Crowd.maximum)
    self.velocities = collections.newFloatBuffer(3 * Crowd.maximum)
    self.goals = collections.newFloatBuffer(3 * Crowd.maximum)
    self.random = m.random(23)
    self.ids, self.parts, self.slots = {}, {}, {}
    self.yaws, self.goalX, self.goalZ = {}, {}, {}
    self.wanted = Crowd.start
    self.animating = true
    self.callAge = Crowd.callTime
    self.orbit:frame(m.box({-Crowd.extent, 0, -Crowd.extent}, {Crowd.extent, 1.5, Crowd.extent}))

    self.readout = Readout(self, {
        {id = 'walkers', label = 'Walkers'},
        {id = 'partsDrawn', label = 'Parts drawn'},
        {id = 'crowdTime', label = 'Crowd step'},
        {id = 'posingTime', label = 'Posing'},
        {id = 'placingTime', label = 'Placing the parts in Lua'},
    })
    self:frame({
        hint = 'Plus and minus or the north and west buttons add and remove walkers, M stops and starts the animation and R scatters the crowd. The walkers steer around each other and around the fountain and the planters on their own.',
        act = 'Call the walkers to a point',
        actions = Crowd.actions,
        controls = {
            self.readout.node,
            ui.divider{},
            ui.row{wrap = true, gap = 12,
                ui.button{id = 'add', text = 'Add ' .. Crowd.step, variant = 'primary', grow = 1, onClick = function() self:setCount(self.wanted + Crowd.step) end},
                ui.button{id = 'remove', text = 'Remove ' .. Crowd.step, grow = 1, onClick = function() self:setCount(self.wanted - Crowd.step) end},
            },
            ui.button{id = 'scatter', text = 'Scatter the crowd', onClick = function() self:scatter() end},
            ui.toggle{id = 'animate', text = 'Walk animation', checked = true, onChange = function(event) self:setAnimating(event.checked) end},
        },
    })
    self:bake()
    if Tour.wanted(self) then
        Tour(self, self:tourSteps())
    end
end

-- The steps of the tour of the automatic run: more walkers, a call, the animation off and on, the most walkers, a scatter and fewer walkers.
function Crowd:tourSteps()
    local function step(change)
        return function()
            change()
            return string.format('%s walkers, animation %s', Readout.count(#self.ids), self.animating and 'on' or 'off')
        end
    end
    return {
        step(function() end),
        step(function() self:setCount(400) end),
        step(function() self:call(m.vec3(8, 0, 8)) end),
        step(function() self:setCount(700) end),
        step(function() self:setAnimating(false) end),
        step(function() self:setAnimating(true) end),
        step(function() self:setCount(Crowd.maximum) end),
        step(function() self:scatter() end),
        step(function() self:setCount(500) end),
        step(function() self:setCount(Crowd.start) end),
    }
end

-- The paved square with the fountain and the planters, drawn as meshes, and the same shapes as the geometry that the navigation mesh bakes from.
function Crowd:buildSquare(world)
    local extent, height = Crowd.extent, Crowd.obstacleHeight
    world:add({mesh = shapes.floor(extent * 2 + 6), materials = {graphics3d.newMaterial({baseColor = {r = 0.72, g = 0.68, b = 0.6, a = 1}, roughness = 0.9})}, castsShadows = false})
    local stone = {0.62, 0.62, 0.66}
    local water = {0.2, 0.45, 0.8}
    local fountain = Lathe.mesh({{profile = {
        {0, 0.7, water}, {Crowd.fountainRadius - 0.3, 0.7, stone}, {Crowd.fountainRadius, height, stone}, {Crowd.fountainRadius, 0, stone},
    }}, {profile = {{0, 2.2, water}, {0.25, 2.2, stone}, {0.25, 0.7, stone}, {0, 0.7, stone}}}}, {{segments = 24}}, 'stress-fountain')
    world:add({mesh = fountain, materials = {graphics3d.newMaterial({roughness = 0.6})}})
    local box = shapes.box(1)
    local bush = Lathe.mesh({{profile = function(rings) return Lathe.ball(0.95, rings, function() return {0.3, 0.62, 0.28} end) end, center = {0, 1.5, 0}}}, {{segments = 12, rings = 6}}, 'stress-bush')
    local planterMaterial = graphics3d.newMaterial({baseColor = {r = 0.62, g = 0.42, b = 0.3, a = 1}, roughness = 0.8})
    local bushMaterial = graphics3d.newMaterial({roughness = 0.9})

    self.geometry = navigation3d.newGeometry()
    local half = extent
    self.geometry:addMesh({m.vec3(-half, 0, -half), m.vec3(-half, 0, half), m.vec3(half, 0, half), m.vec3(half, 0, -half)}, {1, 2, 3, 1, 3, 4})
    self.geometry:addCylinder({0, 0, 0}, {0, height, 0}, Crowd.fountainRadius)
    for index = 0, 7 do
        local angle = index * math.pi / 4 + math.pi / 8
        local x, z = math.cos(angle) * Crowd.planterRing, math.sin(angle) * Crowd.planterRing
        local size = Crowd.planterHalf * 2
        world:add({mesh = box, materials = {planterMaterial}, transform = m.compose({x, height / 2, z}, m.quat(), {size, height, size})})
        world:add({mesh = bush, materials = {bushMaterial}, transform = m.compose({x, 0, z})})
        self.geometry:addBox(m.obb(m.vec3(x, height / 2, z), nil, m.vec3(Crowd.planterHalf, height / 2, Crowd.planterHalf)))
    end
end

-- Bakes the navigation mesh of the square on the task pool, then fills the crowd with the walkers that the panel asks for.
function Crowd:bake()
    scene.spawn(self, function()
        local mesh, failure = navigation3d.buildAsync(self.geometry, {cellSize = 0.25, agentRadius = 0.3, agentHeight = 1.5, agentMaxClimb = 0.3, tileSize = 40}):await()
        if not mesh then
            error(failure, 0)
        end
        self.square = mesh
        self.crowd = navigation3d.newCrowd(mesh, {maxAgents = Crowd.maximum, maxAgentRadius = 0.35})
        self:setCount(self.wanted)
    end)
end

-- A point of the square that a walker can reach.
function Crowd:randomGoal()
    return self.square:findRandomPoint({random = self.random}).position
end

-- Adds or removes walkers until the crowd holds `count`, the last ones first, each with its agent, its character in the pose batch and its six parts.
function Crowd:setCount(count)
    count = m.clamp(count, 0, Crowd.maximum)
    self.wanted = count
    self:showCode()
    local crowd = self.crowd
    if not crowd then
        return
    end
    local world, random, buffer = self:renderWorld(), self.random, self.partBuffer
    for index = #self.ids + 1, count do
        local speed = random:range(1.1, 1.6)
        local id = crowd:addAgent({position = self:randomGoal(), radius = 0.3, height = 1.5, maxSpeed = speed, separation = true})
        self.ids[index] = id
        self.yaws[id] = random:range(-math.pi, math.pi)
        self:sendTo(id, self:randomGoal())
        self.batch:add(self.walk, {time = random:range(0, 1), speed = speed})
        local shirt = Crowd.shirts[random:integer(1, #Crowd.shirts)]
        for part, description in ipairs(Crowd.parts) do
            local place = (index - 1) * #Crowd.parts + part
            self.parts[place] = world:add({mesh = self.meshes[description.mesh], materials = {self.cloth}, tint = description.tinted and shirt or nil})
            buffer[place * 16] = 1
        end
    end
    for index = #self.ids, count + 1, -1 do
        crowd:removeAgent(self.ids[index])
        self.batch:remove(index)
        for part = #Crowd.parts, 1, -1 do
            local place = (index - 1) * #Crowd.parts + part
            world:remove(self.parts[place])
            self.parts[place] = nil
        end
        self.ids[index] = nil
    end
    self.slots = {}
    for slot, id in ipairs(crowd.agents) do
        self.slots[id] = slot
    end
    -- New walkers take their first pose at once, even while the animation waits.
    if not self.animating then
        self.batch:update(0)
        self.batch:readPalettes(self.palettes)
    end
end

function Crowd:sendTo(id, point)
    self.goalX[id], self.goalZ[id] = point.x, point.z
    self.crowd:setTarget(id, point)
end

-- Sends every walker to a point of its own somewhere on the square.
function Crowd:scatter()
    self.callAge = Crowd.callTime
    if not self.crowd then
        return
    end
    for _, id in ipairs(self.ids) do
        self:sendTo(id, self:randomGoal())
    end
end

-- Calls every walker to a point near `point` in one call, and keeps them around it while the call lasts.
function Crowd:call(point)
    local crowd = self.crowd
    if not crowd then
        return
    end
    self.callAge = 0
    for slot, id in ipairs(crowd.agents) do
        local turn, reach = self.random:range(0, math.pi * 2), math.sqrt(self.random:nextFloat()) * Crowd.callRadius
        local x, z = point.x + math.cos(turn) * reach, point.z + math.sin(turn) * reach
        self.goalX[id], self.goalZ[id] = x, z
        local base = (slot - 1) * 3
        self.goals[base + 1], self.goals[base + 2], self.goals[base + 3] = x, 0, z
    end
    crowd:setTargets(self.goals)
end

-- A tap or the action button calls the walkers to the point of the square under it.
function Crowd:act(ray)
    local hit = ray:cast(m.planeFromPoint(m.vec3(0, 1, 0), m.vec3(0, 0, 0)))
    if hit then
        self:call(hit.point)
    end
end

function Crowd:setAnimating(animating)
    self.animating = animating
    self.readout:set('animate', 'checked', animating)
    self:showCode()
end

-- Sends the walkers that reached their goals to new ones, unless a call keeps them where they are.
function Crowd:wander()
    if self.callAge < Crowd.callTime then
        return
    end
    local positions, slots = self.positions, self.slots
    for _, id in ipairs(self.ids) do
        local base = (slots[id] - 1) * 3
        local dx, dz = positions[base + 1] - self.goalX[id], positions[base + 3] - self.goalZ[id]
        if dx * dx + dz * dz < Crowd.arrival * Crowd.arrival then
            self:sendTo(id, self:randomGoal())
        end
    end
end

-- Places every part of every walker: the matrix of its agent, turned toward where it walks, times the palette entry of its joint, which holds the first three rows of the matrix of the joint.
function Crowd:place(dt)
    local positions, velocities, palettes, out = self.positions, self.velocities, self.palettes, self.partBuffer
    local ids, slots, yaws = self.ids, self.slots, self.yaws
    local paletteSize, partCount, joints = self.batch.paletteSize, #Crowd.parts, self.jointOffsets
    local cos, sin, atan, wrap = math.cos, math.sin, math.atan, m.wrapAngle
    local turn = math.min(1, dt * 8)
    for index = 1, #ids do
        local id = ids[index]
        local at = (slots[id] - 1) * 3
        local px, py, pz = positions[at + 1], positions[at + 2], positions[at + 3]
        local vx, vz = velocities[at + 1], velocities[at + 3]
        local yaw = yaws[id]
        if vx * vx + vz * vz > 0.04 then
            yaw = yaw + wrap(atan(vx, vz) - yaw) * turn
            yaws[id] = yaw
        end
        local ca, sa = cos(yaw), sin(yaw)
        local paletteBase = (index - 1) * paletteSize
        for part = 1, partCount do
            local q = paletteBase + joints[part]
            local a0, a1, a2, a3 = palettes[q + 1], palettes[q + 2], palettes[q + 3], palettes[q + 4]
            local b0, b1, b2, b3 = palettes[q + 5], palettes[q + 6], palettes[q + 7], palettes[q + 8]
            local c0, c1, c2, c3 = palettes[q + 9], palettes[q + 10], palettes[q + 11], palettes[q + 12]
            local o = ((index - 1) * partCount + part - 1) * 16
            out[o + 1], out[o + 2], out[o + 3] = ca * a0 + sa * c0, b0, ca * c0 - sa * a0
            out[o + 5], out[o + 6], out[o + 7] = ca * a1 + sa * c1, b1, ca * c1 - sa * a1
            out[o + 9], out[o + 10], out[o + 11] = ca * a2 + sa * c2, b2, ca * c2 - sa * a2
            out[o + 13], out[o + 14], out[o + 15] = ca * a3 + sa * c3 + px, b3 + py, ca * c3 - sa * a3 + pz
        end
    end
    self:renderWorld():setTransforms(self.parts, out)
end

-- The card follows the count of walkers and the animation on screen.
function Crowd:showCode()
    local lines = {
        'local crowd = navigation3d.newCrowd(square, {maxAgents = 1000, maxAgentRadius = 0.35})',
        'crowd:addAgent({position = spot, radius = 0.3, height = 1.5, maxSpeed = 1.4, separation = true})',
        string.format('crowd:step(dt)  -- %s walkers on the job system.', Readout.count(self.wanted)),
    }
    if self.animating then
        lines[4] = 'batch:update(dt)  -- One pose batch walks every character.'
        lines[5] = 'batch:readPalettes(palettes)  -- 7 joints of 12 floats each.'
    else
        lines[4] = '-- The pose batch waits, so every walker keeps the pose it had.'
    end
    lines[#lines + 1] = string.format('world:setTransforms(parts, buffer)  -- %s parts follow their joints.', Readout.count(self.wanted * #Crowd.parts))
    self:setCode(table.concat(lines, '\n'))
end

function Crowd:update(dt)
    Crowd.super.update(self, dt)
    if input.pressed('more') then
        self:setCount(self.wanted + Crowd.step)
    end
    if input.pressed('fewer') then
        self:setCount(self.wanted - Crowd.step)
    end
    if input.pressed('scatter') then
        self:scatter()
    end
    if input.pressed('animate') then
        self:setAnimating(not self.animating)
    end

    local crowd = self.crowd
    if crowd then
        self.callAge = self.callAge + dt
        debugging.beginScope('crowd')
        crowd:step(dt)
        crowd:readPositions(self.positions)
        crowd:readVelocities(self.velocities)
        debugging.endScope()
        self:wander()
        debugging.beginScope('posing')
        if self.animating then
            self.batch:update(dt)
            self.batch:readPalettes(self.palettes)
        end
        debugging.endScope()
        debugging.beginScope('placing')
        self:place(dt)
        debugging.endScope()
    end

    if self.readout:update(dt) then
        local readout = self.readout
        local rendering = readout.stats.rendering
        readout:show('walkers', Readout.count(#self.ids))
        readout:show('partsDrawn', Readout.count(rendering.instances3D or 0))
        readout:show('crowdTime', Readout.milliseconds(Readout.scope('crowd')))
        readout:show('posingTime', Readout.milliseconds(Readout.scope('posing')))
        readout:show('placingTime', Readout.milliseconds(Readout.scope('placing')))
        if crowd then
            self:status(string.format('%s walkers with %s parts drawn, the crowd stepped in %.2f ms, at %.0f frames per second.', Readout.count(#self.ids), Readout.count(rendering.instances3D or 0), Readout.scope('crowd'), readout.stats.frame.fps))
        else
            self:status('Baking the navigation mesh of the square.')
        end
    end
end

return Crowd
