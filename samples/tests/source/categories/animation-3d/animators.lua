-- Animators: toy robots made of 3D nodes, each with an animator component that plays clips made in Lua on the nodes of its subtree, its head, arms, body and antenna, found by their names. The tracks of a light move nothing by themselves, and the test reads them to glow the bulb of each robot, and the beep events of the clips flash it. The person picks a robot with a tap and sets its clip, speed, loop and pause, and clones it into robots that go on from its time on their own.
local animation3d = require('haylen.animation3d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local NodeMeshes = require('categories.animation-3d.node-meshes')
local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local parts = require('categories.animation-3d.parts')
local shapes = require('categories.graphics-3d.shapes')

local Animators = haylen.class('Animators3D', Stage3D)

Animators.yaw = math.rad(-18)
Animators.pitch = math.rad(20)

Animators.clipItems = {{id = 'wave', text = 'Wave'}, {id = 'nod', text = 'Nod'}, {id = 'spin', text = 'Spin'}, {id = 'none', text = 'No clip'}}
Animators.loops = {{id = 'loop', text = 'Loop'}, {id = 'pingPong', text = 'Ping-pong'}, {id = 'once', text = 'Once'}}

-- The most robots the stage holds, the room between two of them, and how long a bulb flashes after a beep.
Animators.maxRobots = 5
Animators.spacing = 1.5
Animators.flashTime = 0.25

-- The tints of a bulb while it flashes and while it rests.
Animators.flashTint = {r = 1, g = 1, b = 1, a = 1}
Animators.restTint = {r = 0.55, g = 0.55, b = 0.55, a = 1}

-- The nodes of a robot by their paths below its root, each with its place in its parent.
Animators.layout = {
    {path = 'Body', place = {0, 0.5, 0}},
    {path = 'Body/Head', place = {0, 0.45, 0}},
    {path = 'Body/Head/Antenna', place = {0, 0.16, 0}},
    {path = 'Body/Head/Antenna/Bulb', place = {0, 0.27, 0}},
    {path = 'Body/ArmL', place = {0.31, 0.14, 0}},
    {path = 'Body/ArmR', place = {-0.31, 0.14, 0}},
}

function Animators:enter()
    self.tree = nodes3d.tree(scene.world(self))
    self.robots = {}
    self.beeps = 0
    self.results = Results(self.entry.code)
    self:makeLooks()
    self.clips = {Animators.waveClip(), Animators.nodClip(), Animators.spinClip()}

    local world = self:renderWorld()
    self.meshes = NodeMeshes(world)
    -- The plinth holds the longest row of clones, so it never grows under the camera.
    local reach = Animators.maxRobots * Animators.spacing / 2 + 0.6
    self:ground({size = m.vec2(reach * 2, 2.4), center = m.vec2(0, 0)})
    self.marker = world:add({mesh = parts.cylinder(), materials = {graphics3d.newMaterial({model = 'unlit', baseColor = parts.colors.sun})}, castsShadows = false})

    local robot = self.tree:add({name = 'Robot', tags = {'robot'}})
    for _, part in ipairs(Animators.layout) do
        local parentPath, name = part.path:match('^(.-)/?([^/]+)$')
        local parent = parentPath == '' and robot or robot:find(parentPath)
        parent:add({name = name, position = m.vec3(part.place[1], part.place[2], part.place[3])})
    end
    local animator = animation3d.animator(robot:addComponent('animator3d', {clip = 'wave'}))
    for _, clip in ipairs(self.clips) do
        animator:addClip(clip)
    end
    self:adopt(robot)
    self.selected = self.robots[1]
    self:arrange()

    self:frame({
        hint = 'Each robot is a tree of nodes with an animator that plays one clip on its head, arms, body and antenna. The clips also hold the glow of the bulb, which the test reads, and beep events that flash it. Tap a robot to drive it with the controls, and clone it into robots that go on from its time.',
        act = 'Pick the robot there',
        code = self:source(),
        controls = {
            ui.formField{label = 'Clip of the picked robot', ui.stepper{id = 'clip', items = Animators.clipItems, selected = 'wave', loop = true, onChange = function(event) self:setClip(event.selected) end}},
            ui.formField{label = 'Speed', ui.slider{id = 'speed', min = -2, max = 2, step = 0.25, value = 1, showValue = true, onChange = function(event) self.selected.animator.speed = event.value end}},
            ui.formField{label = 'Loop', ui.stepper{id = 'loop', items = Animators.loops, selected = 'loop', loop = true, onChange = function(event) self.selected.animator.loop = event.selected end}},
            ui.toggle{id = 'paused', text = 'Paused', checked = false, onChange = function(event) self.selected.animator.paused = event.checked end},
            ui.button{id = 'clone', text = 'Clone the picked robot', onClick = function() self:cloneSelected() end},
        },
    })
end

-- The meshes and materials that every robot shares, each part placed in the space of its node.
function Animators:makeLooks()
    local box, sphere, rod = shapes.box(1), shapes.sphere(1), parts.cylinder()
    local mint, cream, ink, coral, wood = parts.material('mint'), parts.material('cream'), parts.material('ink'), parts.material('coral'), parts.material('wood')
    self.bulbMaterial = graphics3d.newMaterial({baseColor = parts.colors.sun, emissiveColor = parts.colors.sun, emissiveStrength = 2})
    self.looks = {
        [''] = {{mesh = rod, material = wood, place = m.compose({0, 0.08, 0}, nil, {0.7, 0.16, 0.7})}},
        Body = {{mesh = box, material = mint, place = m.compose({0, 0, 0}, nil, {0.5, 0.55, 0.4})}, {mesh = box, material = cream, place = m.compose({0, -0.02, 0.2}, nil, {0.3, 0.26, 0.02})}},
        ['Body/Head'] = {{mesh = box, material = cream, place = m.compose({0, 0, 0}, nil, {0.42, 0.32, 0.36})}, {mesh = sphere, material = ink, place = m.compose({0.09, 0.03, 0.18}, nil, {0.05, 0.05, 0.03})}, {mesh = sphere, material = ink, place = m.compose({-0.09, 0.03, 0.18}, nil, {0.05, 0.05, 0.03})}},
        ['Body/Head/Antenna'] = {{mesh = rod, material = ink, place = m.compose({0, 0.13, 0}, nil, {0.03, 0.26, 0.03})}},
        ['Body/Head/Antenna/Bulb'] = {{mesh = sphere, material = self.bulbMaterial, place = m.compose({0, 0, 0}, nil, {0.07, 0.07, 0.07}), bulb = true}},
        ['Body/ArmL'] = {{mesh = rod, material = mint, place = m.compose({0, -0.18, 0}, nil, {0.13, 0.36, 0.13})}, {mesh = sphere, material = coral, place = m.compose({0, -0.4, 0}, nil, {0.09, 0.09, 0.09})}},
        ['Body/ArmR'] = {{mesh = rod, material = mint, place = m.compose({0, -0.18, 0}, nil, {0.13, 0.36, 0.13})}, {mesh = sphere, material = coral, place = m.compose({0, -0.4, 0}, nil, {0.09, 0.09, 0.09})}},
    }
end

-- A clip of rotation tracks, each a target with an axis and its angles at the times, with the glow of the bulb and beep events.
function Animators.clipOf(name, duration, turns, glow, beeps)
    local tracks = {}
    for _, turn in ipairs(turns) do
        local times, values = {}, {}
        for index, angle in ipairs(turn.angles) do
            local rotation = m.fromAxisAngle(m.vec3(turn.axis[1], turn.axis[2], turn.axis[3]), angle)
            times[index] = (index - 1) / (#turn.angles - 1) * duration
            values[#values + 1], values[#values + 2], values[#values + 3], values[#values + 4] = rotation.x, rotation.y, rotation.z, rotation.w
        end
        tracks[#tracks + 1] = animation3d.newTrack({target = turn.target, property = 'rotation', type = 'quat', times = times, values = values})
    end
    local glowTimes = {}
    for index = 1, #glow do
        glowTimes[index] = (index - 1) / (#glow - 1) * duration
    end
    tracks[#tracks + 1] = animation3d.newTrack({target = 'Bulb', property = 'light.intensity', times = glowTimes, values = glow})
    local events = {}
    for _, time in ipairs(beeps) do
        events[#events + 1] = {time = time, name = 'beep'}
    end
    return animation3d.newClip({name = name, tracks = tracks, events = events})
end

function Animators.waveClip()
    return Animators.clipOf('wave', 1.6, {
        {target = 'ArmR', axis = {0, 0, 1}, angles = {-0.2, -2.6, -2.2, -2.7, -2.2, -0.2}},
        {target = 'ArmL', axis = {0, 0, 1}, angles = {0.15, 0.25, 0.15, 0.25, 0.15, 0.15}},
        {target = 'Head', axis = {0, 0, 1}, angles = {0, -0.2, -0.25, -0.2, -0.25, 0}},
        {target = 'Antenna', axis = {0, 0, 1}, angles = {0, 0.3, -0.3, 0.3, -0.3, 0}},
    }, {1, 6, 2, 6, 2, 1}, {0.45, 1.05})
end

function Animators.nodClip()
    return Animators.clipOf('nod', 1.2, {
        {target = 'Head', axis = {1, 0, 0}, angles = {0, 0.35, -0.1, 0.35, -0.1, 0}},
        {target = 'ArmL', axis = {1, 0, 0}, angles = {0, -0.4, 0, -0.4, 0, 0}},
        {target = 'ArmR', axis = {1, 0, 0}, angles = {0, -0.4, 0, -0.4, 0, 0}},
        {target = 'Antenna', axis = {1, 0, 0}, angles = {0, -0.4, 0.3, -0.4, 0.3, 0}},
    }, {1, 4, 1, 4, 1, 1}, {0.25, 0.73})
end

function Animators.spinClip()
    local full = {}
    for step = 0, 8 do
        full[#full + 1] = step / 8 * math.pi * 2
    end
    return Animators.clipOf('spin', 2, {
        {target = 'Body', axis = {0, 1, 0}, angles = full},
        {target = 'ArmL', axis = {0, 0, 1}, angles = {0.2, 1.2, 1.4, 1.4, 1.4, 1.4, 1.4, 1.2, 0.2}},
        {target = 'ArmR', axis = {0, 0, 1}, angles = {-0.2, -1.2, -1.4, -1.4, -1.4, -1.4, -1.4, -1.2, -0.2}},
    }, {1, 3, 8, 3, 1}, {1})
end

-- Gives a robot of the tree its meshes, its bulb light and its listeners, and keeps it in the list.
function Animators:adopt(root)
    local world = self:renderWorld()
    local robot = {root = root, animator = animation3d.animator(root:component('animator3d')), flash = 0}
    for path, looks in pairs(self.looks) do
        local node = path == '' and root or root:find(path)
        for _, look in ipairs(looks) do
            local instance = self.meshes:add(node, look.mesh, look.material, look.place)
            if look.bulb then
                robot.bulb = instance
            end
        end
    end
    robot.bulbNode = root:find('Body/Head/Antenna/Bulb')
    robot.light = world:addLight({type = 'point', color = parts.colors.sun, intensity = 1, range = 2.5})
    robot.animator:on('event', function() self:beep(robot) end, {owner = self})
    robot.animator:on('complete', function() self:log('A robot played its clip once to its end.') end, {owner = self})
    self.robots[#self.robots + 1] = robot
    return robot
end

function Animators:beep(robot)
    robot.flash = Animators.flashTime
    self.beeps = self.beeps + 1
end

-- Stands the robots in a row around the middle, and frames the row.
function Animators:arrange()
    for index, robot in ipairs(self.robots) do
        robot.root.position = m.vec3((index - (#self.robots + 1) / 2) * Animators.spacing, 0, 0)
    end
    local reach = #self.robots * Animators.spacing / 2
    self:look({bounds = m.box3d({-reach, 0, -0.5}, {reach, 1.6, 0.5})})
end

-- A clone copies the robot with its animator, which shares its clips, goes on from its time and keeps playing on its own.
function Animators:cloneSelected()
    if #self.robots >= Animators.maxRobots then
        return
    end
    local copy = self:adopt(self.selected.root:clone({parent = false}))
    self:arrange()
    self:select(copy)
end

function Animators:setClip(name)
    if name == 'none' then
        self.selected.animator.clip = nil
    else
        self.selected.animator.clip = name
    end
    self:setCode(self:source())
end

-- Picking a robot shows its settings on the controls.
function Animators:select(robot)
    self.selected = robot
    local animator = robot.animator
    self:set('clip', {selected = animator.clip or 'none'})
    self:set('speed', {value = animator.speed})
    self:set('loop', {selected = animator.loop})
    self:set('paused', {checked = animator.paused})
end

-- The tap picks the nearest robot whose box the ray hits.
function Animators:act(ray)
    local nearest, best = nil, math.huge
    for _, robot in ipairs(self.robots) do
        local hit = ray:cast(m.box3dFromCenter(robot.root.worldPosition + m.vec3(0, 0.75, 0), m.vec3(0.9, 1.5, 0.9)))
        if hit and hit.distance < best then
            nearest, best = robot, hit.distance
        end
    end
    if nearest then
        self:select(nearest)
    end
end

-- The calls that set up the picked robot, with its values.
function Animators:source()
    local animator = self.selected and self.selected.animator
    local clip = animator and animator.clip
    local lines = {
        string.format("local animator = animation3d.animator(robot:addComponent('animator3d', {clip = %s}))", clip and ("'" .. clip .. "'") or 'nil'),
        'animator:addClip(wave)  -- And nod and spin, each a clip of rotation tracks by node name.',
        string.format("animator.speed, animator.loop, animator.paused = %.2f, '%s', %s", animator and animator.speed or 1, animator and animator.loop or 'loop', tostring(animator and animator.paused or false)),
        "animator:on('event', function(event) flash(robot) end, {owner = self})",
        "bulb.intensity = animator:value('Bulb', 'light.intensity')",
        'local copy = robot:clone({parent = false})',
    }
    return table.concat(lines, '\n')
end

-- The meshes follow the world matrices of their nodes, which the animators moved in the update phase, and each bulb glows by the track the test reads.
function Animators:update(dt)
    Animators.super.update(self, dt)
    for _, robot in ipairs(self.robots) do
        robot.flash = math.max(robot.flash - dt, 0)
        local glow = robot.animator:value('Bulb', 'light.intensity') or 0
        robot.light.position = robot.bulbNode.worldPosition
        robot.light.intensity = glow + (robot.flash > 0 and 8 or 0)
        robot.bulb.tint = robot.flash > 0 and Animators.flashTint or Animators.restTint
    end
    self.meshes:place()
    local picked = self.selected.root.worldPosition
    self.marker.transform = m.compose({picked.x, 0.01, picked.z}, nil, {1.1, 0.01, 1.1})
    self:setCode(self:source())
    self:checkMotion()

    local animator = self.selected.animator
    self:status(string.format('Robots %d, nodes %d, components %d. The picked robot plays %s at %.2f s, speed %.2f, %s. Beeps %d.', #self.robots, self.tree.size, self.tree.componentCount, animator.clip or 'no clip', animator.time, animator.speed, animator.loop, self.beeps))
end

-- The animator turns the head of the first robot away from its rest within the first frames, which the update phase of the trees runs before the scene.
function Animators:checkMotion()
    if self.checked then
        return
    end
    local head = self.robots[1].root:find('Body/Head')
    if head.rotation:angle() > 0.01 then
        self.checked = true
        self.results:set('motion', 'pass', 'The animator moves the nodes of its clip by their names', string.format('The head of the robot turned %.1f degrees at %.2f s of the clip wave.', math.deg(head.rotation:angle()), self.robots[1].animator.time))
    end
end

return Animators
