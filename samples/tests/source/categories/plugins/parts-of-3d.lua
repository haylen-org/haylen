-- Three parts that an app adds to 3D as a plugin does: a pass that draws a walker once more, so its shape shows through a wall, an extension of glTF whose reader checks the plants of the layout of a garden, and a script node that blends the rest, the walk and the run of the walker by its speed. The person drags the flag that the walker goes to, picks how the pass draws, turns up the wind that sways each plant by the number of its extension, and takes the reader away, which leaves the garden without plants.
local animation3d = require('haylen.animation3d')
local gltf = require('haylen.gltf')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local NodeMeshes = require('categories.animation-3d.node-meshes')
local Plants = require('categories.nodes-3d.plants')
local Props = require('categories.nodes-3d.props')
local Puppet = require('categories.animation-3d.puppet')
local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local parts = require('categories.animation-3d.parts')

local PartsOf3D = haylen.class('PartsOf3D', Stage3D)

PartsOf3D.yaw = math.rad(-12)
PartsOf3D.pitch = math.rad(16)

-- The box of the bed, the path and the wall, which the camera frames whole.
PartsOf3D.bounds = m.box3d({-2.6, 0, -1.95}, {2.6, 2.1, 0.75})

-- The layout of the garden, a glTF file whose nodes hold no mesh, each with the kind of its plant and how much the wind sways it in an extension that the file requires.
PartsOf3D.gardenFile = 'plugins/garden.gltf'
PartsOf3D.extension = 'SAMPLE_plant'

-- The plants that rise over the wall, whose labels show their sway. The others stand behind it, where a label could not reach them.
PartsOf3D.tallPlants = {sunflower = true, tree = true}

-- How the pass draws the walker, and the color of its shape.
PartsOf3D.shapeItems = {{id = 'overlay', text = 'Behind the wall'}, {id = 'surfaces', text = 'Where it shows'}, {id = 'paused', text = 'Paused'}}
PartsOf3D.shapeColor = '#FF59E6FF'
PartsOf3D.shapeOpacity = 0.5

-- The strip of the path that the flag stands on, the ends that the flag moves between until the person takes over, and how long the walker rests at each one.
PartsOf3D.path = m.box3d({-2.2, 0, -0.55}, {2.2, 0, 0})
PartsOf3D.ends = {2.1, -2.1}
PartsOf3D.restTime = 1.6

-- How far from the flag the walker starts to run and to slow down, how close it stops, in meters, how fast its pace changes, from 0 at rest over 1 in a walk to 2 in a run, and how fast it turns, in radians each second.
PartsOf3D.runDistance = 1.3
PartsOf3D.slowDistance = 0.5
PartsOf3D.stopDistance = 0.03
PartsOf3D.paceChange = 2.6
PartsOf3D.turnSpeed = 9

-- The lean of a plant of a sway of 1 in the full wind, in radians.
PartsOf3D.mostLean = 0.4

-- The size of a block of the wall and the courses it lies in, in meters.
PartsOf3D.block = m.vec3(0.44, 0.34, 0.28)
PartsOf3D.courses = 4
PartsOf3D.wallPlace = m.vec3(0, 0, 0.56)

function PartsOf3D:enter()
    self.results = Results(self.entry.code)
    self.tree = nodes3d.tree(scene.world(self))
    self.time = 0
    self.wind = 0.6
    self.flag = m.vec3(PartsOf3D.ends[1], 0, -0.25)
    self.touring, self.tourEnd, self.restLeft = true, 1, PartsOf3D.restTime
    self.point, self.paused = 'overlay', false
    self.pace, self.heading, self.ran = 0, math.pi / 2, false

    local world = self:renderWorld()
    self.meshes = NodeMeshes(world)
    self:look({bounds = PartsOf3D.bounds})
    self:ground()
    self:makeSet(world)
    self:makeWalker()
    self:addShapePass()
    self:checkRequired()
    self:setReading(true)

    self:addHandle({id = 'flag', text = 'Flag', box = PartsOf3D.path, color = Test.warm, get = function() return self.flag end, set = function(point) self.touring = false self.flag = point end})
    self:label({text = 'Walker', node = self.walker, box = m.box3d({-0.3, 0, -0.3}, {0.3, 1.9, 0.3}), side = 'above'})
    self:legend({{PartsOf3D.shapeColor, 'Drawn by the pass'}})
    self:frame({
        hint = 'The walker goes to the flag and passes behind the wall, where the pass of the app still shows its shape. Its script node returns the weights of the rest, the walk and the run in every frame. The plants stand where a glTF file puts them, and each one sways by the number that its extension holds, which the reader of the app keeps between 0 and 1.',
        code = self:source(),
        controls = {
            ui.formField{label = 'Shape of the walker', ui.stepper{id = 'shape', items = PartsOf3D.shapeItems, selected = self.point, loop = true, onChange = function(event) self:setShape(event.selected) end}},
            ui.formField{label = 'Wind', ui.slider{id = 'wind', min = 0, max = 1, step = 0.05, value = self.wind, showValue = true, decimals = 2, onChange = function(event) self.wind = event.value end}},
            ui.toggle{id = 'reading', text = 'Read the extension of the plants', checked = true, onChange = function(event) self:setReading(event.checked) self:setCode(self:source()) end},
        },
    })
end

-- The bed of the plants, the path, the wall of staggered blocks in front of it and the flag.
function PartsOf3D:makeSet(world)
    local wood, soil, stone = parts.material('wood'), parts.material('ink', {roughness = 0.95}), self:material('stone')
    world:add({mesh = Props.roundedBox(m.vec3(5, 0.28, 0.9), 0.05), materials = {wood}, transform = m.compose({0, 0.14, -1.5})})
    world:add({mesh = Props.roundedBox(m.vec3(4.84, 0.06, 0.74), 0.02), materials = {soil}, transform = m.compose({0, 0.27, -1.5})})
    world:add({mesh = Props.roundedBox(m.vec3(5, 0.03, 0.85), 0.012), materials = {parts.material('cream')}, transform = m.compose({0, 0.005, -0.27})})
    self:makeWall(world, stone)

    self.flagPole = world:add({mesh = parts.cylinder(), materials = {wood}})
    self.flagCloth = world:add({mesh = Props.roundedBox(m.vec3(0.34, 0.22, 0.02), 0.008), materials = {parts.material('coral')}})
end

-- Every second course starts with half a block, so no joint lies over the one below it, and the core behind the joints keeps the light out of them.
function PartsOf3D:makeWall(world, stone)
    local size, place = PartsOf3D.block, PartsOf3D.wallPlace
    local width = size.x * 5
    local gap = 0.012
    for course = 1, PartsOf3D.courses do
        local widths = course % 2 == 1 and {1, 1, 1, 1, 1} or {0.5, 1, 1, 1, 1, 0.5}
        local left = -width / 2
        for _, share in ipairs(widths) do
            local length = size.x * share
            local mesh = Props.roundedBox(m.vec3(length - gap, size.y - gap, size.z), 0.025)
            world:add({mesh = mesh, materials = {stone}, transform = m.compose(place + m.vec3(left + length / 2, (course - 0.5) * size.y, 0))})
            left = left + length
        end
    end
    local height = size.y * PartsOf3D.courses
    world:add({mesh = Props.roundedBox(m.vec3(width - 0.06, height - 0.04, size.z - 0.08), 0.01), materials = {self:material('scenery')}, transform = m.compose(place + m.vec3(0, height / 2, 0))})
    world:add({mesh = Props.roundedBox(m.vec3(width + 0.08, 0.08, size.z + 0.08), 0.025), materials = {stone}, transform = m.compose(place + m.vec3(0, height + 0.04, 0))})
end

-- The materials of the walker carry the tag that the pass picks its surfaces by, and mark the pixels that the walker shows in after everything else drew, so the pass tells them from the pixels that the wall hides. The base clip gives the layers their step, and the script node blends them over it.
function PartsOf3D:makeWalker()
    local skeleton = Puppet.skeleton()
    self.walker = self.tree:add({name = 'Walker', position = m.vec3(PartsOf3D.ends[2], 0, -0.25)})
    self.animator = animation3d.animator(self.walker:addComponent('animator3d'))
    self.animator.skeleton = skeleton
    for name in pairs(Puppet.gaits) do
        self.animator:addClip(Puppet.gaitClip(name))
    end
    self.animator.clip = 'walk'
    self.animator:addLayer('rest', {clip = 'rest', weight = 0})
    self.animator:addLayer('walk', {clip = 'walk', weight = 0, sync = true})
    self.animator:addLayer('run', {clip = 'run', weight = 0, sync = true})
    self.animator:addScriptNode('gait', {inputs = {'rest', 'walk', 'run'}, evaluate = function() return {self:gaitWeights()} end}, {owner = self})

    local materials = {}
    for _, color in ipairs(Puppet.colors) do
        materials[color] = parts.material(color, {tags = {'walker'}, renderOrder = 1, stencil = {pass = 'replace', reference = 1}})
    end
    Puppet.dress(self.walker, self.meshes, materials)
end

-- The weights of the rest, the walk and the run at the pace of the walker.
function PartsOf3D:gaitWeights()
    return math.max(0, 1 - self.pace), 1 - math.abs(self.pace - 1), math.max(0, self.pace - 1)
end

-- Adds the pass at the point of the frame that the person picked. Over the surfaces it keeps out of the pixels that the walker marked, so its shape shows only where something hides the walker, and it marks what it draws, so no limb shows through another.
function PartsOf3D:addShapePass()
    local tone = m.color(PartsOf3D.shapeColor)
    self.shapeMaterial = graphics3d.newMaterial({baseColor = {r = 0, g = 0, b = 0, a = PartsOf3D.shapeOpacity}, roughness = 1, emissiveColor = tone, emissiveStrength = 2.6, alphaMode = 'blend', depthBias = 1, stencil = self.point == 'overlay' and {compare = 'notEqual', pass = 'replace', reference = 1} or nil})
    self.shapePass = graphics3d.addPass('walkerShape', {material = self.shapeMaterial, point = self.point, layers = 1, tags = {'walker'}}, {owner = self})
end

-- A paused pass keeps its place, and a pass at another point of the frame takes the place of the one before it.
function PartsOf3D:setShape(shape)
    self.paused = shape == 'paused'
    if self.paused then
        self.shapePass.blocked = true
    else
        self.point = shape
        self.shapePass:disconnect()
        self:addShapePass()
    end
    self:setCode(self:source())
end

-- Before the app adds the extension, the file that requires it does not read, and the sentence of the failure names the extension.
function PartsOf3D:checkRequired()
    local read, failure = pcall(gltf.read, PartsOf3D.gardenFile)
    local named = not read and tostring(failure):find(PartsOf3D.extension, 1, true) ~= nil
    self.results:set('required', named and 'pass' or 'fail', 'A file that requires the extension fails before the app adds it', read and 'The file was read.' or tostring(failure))
end

-- The reader runs once for each node that carries the extension, and what it returns takes the place of the data in the document.
function PartsOf3D.readPlant(data, object)
    if not Plants.heights[data.kind] then
        error(string.format('The node "%s" of the garden names no plant "%s".', object.name, tostring(data.kind)))
    end
    return {kind = data.kind, sway = m.clamp(data.sway or 0, 0, 1)}
end

function PartsOf3D:setReading(reading)
    self.reading = reading
    if reading then
        self.plantExtension = gltf.addExtension(PartsOf3D.extension, {owner = self, read = PartsOf3D.readPlant})
    else
        self.plantExtension:disconnect()
    end
    self:plant()
end

-- Takes the plants of the garden away and plants what the file holds, or nothing while no reader makes the file readable.
function PartsOf3D:plant()
    if self.garden then
        self.garden:destroy()
        self.meshes:removeGone()
        for _, plant in ipairs(self.plants) do
            if plant.label then
                self:removeLabel(plant.label)
            end
        end
    end
    self.garden = self.tree:add({name = 'Garden'})
    self.plants = {}
    if not self.reading then
        return
    end

    self.looks = self.looks or Plants.looks()
    local most = 0
    for _, node in ipairs(gltf.read(PartsOf3D.gardenFile).nodes) do
        local data = node.extensions[PartsOf3D.extension]
        local root = self.garden:add({name = node.name, position = node.translation})
        local look = self.looks[data.kind]
        self.meshes:addParts(root, look.mesh, look.materials, m.mat4())
        local label = PartsOf3D.tallPlants[data.kind] and self:label({node = root, text = string.format('Sway %.2f', data.sway), box = Plants.box(data.kind), side = 'above', scaleDistance = 7})
        self.plants[#self.plants + 1] = {node = root, sway = data.sway, label = label}
        most = math.max(most, data.sway)
    end
    self.results:set('reader', #self.plants > 0 and most == 1 and 'pass' or 'fail', 'The reader of the app checks the data of each node', string.format('It read %d plants, and the largest sway, 1.6 in the file, is %.2f.', #self.plants, most))
end

-- The flag goes to the other end of the path once the walker rested at it, until the person moves the flag.
function PartsOf3D:followTour(dt)
    if not self.touring or self.pace > 0 then
        return
    end
    self.restLeft = self.restLeft - dt
    if self.restLeft <= 0 then
        self.restLeft = PartsOf3D.restTime
        self.tourEnd = self.tourEnd % #PartsOf3D.ends + 1
        self.flag = m.vec3(PartsOf3D.ends[self.tourEnd], 0, self.flag.z)
    end
end

-- Moves the walker toward the flag at the speed of its gaits: the strides over the time of one pass, each weighed as the script node weighs the clips, so its feet keep their hold.
function PartsOf3D:walk(dt)
    local way = self.flag - self.walker.position
    local distance = way:length()
    local target = 0
    if distance > PartsOf3D.stopDistance then
        local turn = (math.atan(way.x, way.z) - self.heading + math.pi) % (2 * math.pi) - math.pi
        self.heading = self.heading + m.clamp(turn, -PartsOf3D.turnSpeed * dt, PartsOf3D.turnSpeed * dt)
        target = distance > PartsOf3D.runDistance and 2 or m.clamp(distance / PartsOf3D.slowDistance, 0.15, 1)
        target = math.abs(turn) < 1 and target or 0
    end
    -- The last step lands on the target itself, since a pace that passes it by a rounding error weighs a gait below nothing.
    local change, rest = PartsOf3D.paceChange * dt, target - self.pace
    self.pace = math.abs(rest) <= change and target or self.pace + (rest > 0 and change or -change)

    local _, walk, run = self:gaitWeights()
    local gaits = Puppet.gaits
    local pass = m.lerp(gaits.walk.duration, gaits.run.duration, run)
    self.animator.speed = gaits.walk.duration / pass
    local step = math.min((walk * gaits.walk.stride + run * gaits.run.stride) / pass * dt, distance)
    if distance > 0 then
        self.walker.position = self.walker.position + way * (step / distance)
    end
    self.walker.rotation = m.fromAxisAngle(m.vec3(0, 1, 0), self.heading)
end

-- Each plant leans with the wind around its foot by the sway of its extension, in gusts that cross the garden.
function PartsOf3D:sway()
    for _, plant in ipairs(self.plants) do
        local gust = 0.55 + 0.45 * math.sin(self.time * 1.9 - plant.node.position.x * 0.8)
        plant.node.rotation = m.fromAxisAngle(m.vec3(0, 0, 1), -PartsOf3D.mostLean * self.wind * plant.sway * gust)
    end
end

function PartsOf3D:placeFlag()
    self.flagPole.transform = m.compose(self.flag + m.vec3(0, 0.5, 0), nil, {0.035, 1, 0.035})
    self.flagCloth.transform = m.compose(self.flag + m.vec3(0.18, 0.87, 0))
end

-- At the full pace of a run, the script node gives the run the whole weight.
function PartsOf3D:checkGait()
    if self.ran or self.pace < 2 then
        return
    end
    local weight = self.animator:layerWeight('run')
    if weight > 0.999 then
        self.ran = true
        self.results:set('gait', 'pass', 'The script node blends the gaits by the speed of the walker', string.format('At the pace of a run, the layer "run" shows by %.2f.', weight))
    end
end

-- The calls that add the three parts, with the choices of the controls.
function PartsOf3D:source()
    local lines = {
        "local walker = graphics3d.newMaterial({baseColor = coral, tags = {'walker'}, renderOrder = 1, stencil = {pass = 'replace', reference = 1}})",
        self.point == 'overlay' and "shape.stencil = {compare = 'notEqual', pass = 'replace', reference = 1}  -- Only where the walker is hidden." or 'shape.stencil = nil',
        string.format("local pass = graphics3d.addPass('walkerShape', {material = shape, point = '%s', layers = 1, tags = {'walker'}}, {owner = self})", self.point),
        string.format("local plants = gltf.addExtension('%s', {owner = self, read = function(data, node)", PartsOf3D.extension),
        '    return {kind = data.kind, sway = m.clamp(data.sway, 0, 1)}',
        'end})',
        string.format("for _, node in ipairs(gltf.read('%s').nodes) do plant(node, node.extensions.%s) end", PartsOf3D.gardenFile, PartsOf3D.extension),
        "animator:addScriptNode('gait', {inputs = {'rest', 'walk', 'run'}, evaluate = function() return {self:gaitWeights()} end}, {owner = self})",
    }
    if self.paused then
        lines[#lines + 1] = 'pass.blocked = true'
    end
    if not self.reading then
        lines[#lines + 1] = 'plants:disconnect()  -- From now on the file does not read.'
    end
    return table.concat(lines, '\n')
end

function PartsOf3D:update(dt)
    PartsOf3D.super.update(self, dt)
    self.time = self.time + dt
    self:followTour(dt)
    self:walk(dt)
    self:sway()
    self:placeFlag()
    self:checkGait()

    local rest, walk, run = self:gaitWeights()
    self:status(string.format('The script node weighs the rest %.2f, the walk %.2f and the run %.2f. %s', rest, walk, run, self.reading and string.format('The file planted %d plants.', #self.plants) or string.format('Nothing reads "%s", so the garden stays empty.', PartsOf3D.extension)))
end

-- The automatic run waits for the walker to reach its run.
function PartsOf3D:hasPendingSteps()
    return not self.ran
end

-- The attachments place their nodes in the late phase, after the scenes updated, so the meshes follow them just before the frame draws.
function PartsOf3D:render()
    self.meshes:place()
    PartsOf3D.super.render(self)
end

return PartsOf3D
