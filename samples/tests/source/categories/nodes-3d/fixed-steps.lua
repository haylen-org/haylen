-- Motion between steps: two cars of 3D nodes that the same fixed steps move, side by side, in slow time, so several frames pass between two steps. The red car draws where the last step left it and moves in jumps. The green car carries `interpolate`, as its wheels do, so every frame draws it between the last two steps and it glides at the same speed. A yellow post beside each car stands where the last step left it: the red car never leaves its post, and the green one follows its post by one step at most. At the end of its lane a step puts a car back at the start, and `resetInterpolation` keeps the frames from drawing it on the way back.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local NodeMeshes = require('categories.animation-3d.node-meshes')
local Models = require('harness.models')
local Results = require('harness.results')
local Stage3D = require('harness.stage3d')

local FixedSteps = haylen.class('FixedSteps3D', Stage3D)

FixedSteps.yaw = math.rad(-8)
FixedSteps.pitch = math.rad(42)

-- The speed of the cars in meters per second of real time, which stays the same at every rate of the steps, and the fixed steps that come in each second of real time at the start.
FixedSteps.speed = 3
FixedSteps.rate = 8

-- The middle of a car runs along the axis `x` from the first of these places to the second, in meters, and then starts over.
FixedSteps.start = -4.4
FixedSteps.finish = 4.4

-- A lane under the cars and the half of a car along it, in meters.
FixedSteps.lane = {length = 13.6, width = 2.5, height = 0.03}
FixedSteps.reach = 2.2

-- The model of the car looks along negative `z`, and the lanes run along `x`.
FixedSteps.facing = m.fromAxisAngle(m.up(), -math.pi / 2)
FixedSteps.wheel = {radius = 0.33, places = {{-0.8, -1.35}, {0.8, -1.35}, {-0.8, 1.35}, {0.8, 1.35}}}
FixedSteps.rideHeight = 0.43

-- The two cars, each on a lane of its own, far enough apart that neither hides the other, with the post in front of its car and the place of its label over or under both lanes.
FixedSteps.cars = {
    {key = 'plain', color = 'bad', z = -2.5, interpolate = false, side = 'above', labelAt = -4.4},
    {key = 'smooth', color = 'good', z = 2.5, interpolate = true, side = 'below', labelAt = 4.2},
}
FixedSteps.postReach = 1.45

FixedSteps.bounds = m.box3d({-6.8, 0, -4.4}, {6.8, 1.4, 4.2})

function FixedSteps:enter()
    self.tree = nodes3d.tree(scene.world(self))
    self.results = Results(self.entry.code)
    self.rate = FixedSteps.rate
    self.resetting = true
    self.steps = 0
    self.watched = {frames = 0, glided = 0, strayed = 0}

    self.meshes = NodeMeshes(self:renderWorld())
    self:look({bounds = FixedSteps.bounds})
    self:ground()
    self:buildLanes()
    self.cars = {}
    for _, spec in ipairs(FixedSteps.cars) do
        self.cars[spec.key] = self:buildCar(spec)
    end
    self:legend({{'bad', 'Drawn at the last step'}, {'good', 'Drawn between the steps'}, {'accent', 'Place of the last step'}})
    self.results:set('between', 'waiting', 'The frames between two steps move the node with interpolate alone', 'The cars drive.')

    self:frame({
        hint = 'The same steps move both cars at the same speed. The red one jumps from step to step, and the green one glides between them. Raise the steps per second until the red car looks smooth too. Turn the reset off to see the green car race back over its lane when a step puts it at the start.',
        code = self:source(),
        controls = {
            ui.formField{label = 'Fixed steps per second', ui.slider{id = 'rate', min = 4, max = 60, step = 1, value = self.rate, showValue = true, onChange = function(event) self:setRate(event.value) end}},
            ui.toggle{id = 'interpolate', text = 'The green car interpolates', checked = true, onChange = function(event) self:setInterpolate(event.checked) end},
            ui.toggle{id = 'reset', text = 'Reset at the start of the lane', checked = true, onChange = function(event) self:setResetting(event.checked) end},
        },
    })
    self:setRate(self.rate)
end

function FixedSteps:exit()
    FixedSteps.super.exit(self)
    haylen.setTimeScale(1)
end

-- Two dark lanes with a light line at each end, where the noses of the cars start and stop.
function FixedSteps:buildLanes()
    local world = self:renderWorld()
    local lane = FixedSteps.lane
    local road = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(lane.length, lane.height * 2, lane.width), radius = 0.02, segments = 2}))
    local line = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(0.12, 0.02, lane.width - 0.2), radius = 0.008, segments = 2}))
    for _, spec in ipairs(FixedSteps.cars) do
        world:add({mesh = road, materials = {self:material('scenery')}, transform = m.compose({0, 0, spec.z})})
        for _, x in ipairs({FixedSteps.start - FixedSteps.reach, FixedSteps.finish + FixedSteps.reach}) do
            world:add({mesh = line, materials = {self:material('stone')}, transform = m.compose({x, lane.height + 0.005, spec.z}), castsShadows = false})
        end
    end
end

-- A car as a node with a node for each wheel, a post beside it and a label at the edge of its lane that stays in place, so its numbers can be read.
function FixedSteps:buildCar(spec)
    local body, wheel = Models.get('physics-3d/vehicles', 'Car'), Models.get('physics-3d/vehicles', 'CarWheel')
    local rubber = self:material('rubber')
    local paints = {paint = self:material(spec.color), glass = self:material('glass'), light = self:material('accent', {emissive = 2}), tail = self:material('bad', {emissive = 2}), trim = rubber}
    local rims = {tire = rubber, rim = self:material('metal'), hub = self:material('scenery')}

    local node = self.tree:add({name = spec.key, position = m.vec3(FixedSteps.start, FixedSteps.rideHeight + FixedSteps.lane.height, spec.z), rotation = FixedSteps.facing, interpolate = spec.interpolate})
    self.meshes:addParts(node, body.mesh, Models.materials(body, paints), m.mat4())
    local wheels = {}
    for index, place in ipairs(FixedSteps.wheel.places) do
        wheels[index] = node:add({name = 'wheel' .. index, position = m.vec3(place[1], FixedSteps.wheel.radius - FixedSteps.rideHeight, place[2]), interpolate = spec.interpolate})
        self.meshes:addParts(wheels[index], wheel.mesh, Models.materials(wheel, rims), m.mat4())
    end

    local postMesh = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(0.1, 0.7, 0.1), radius = 0.03, segments = 3}))
    local post = self:renderWorld():add({mesh = postMesh, materials = {self:material('accent')}})
    local label = self:label({text = '', at = m.vec3(0, 0.05, spec.labelAt), side = spec.side})
    return {node = node, wheels = wheels, post = post, postPlace = spec.z + FixedSteps.postReach, label = label}
end

-- Slows the time of the app until the steps, whose length stays the same, come as often as the slider says.
function FixedSteps:setRate(value)
    self.rate = value
    haylen.setTimeScale(value * haylen.fixedStep())
    self:setCode(self:source())
end

function FixedSteps:setInterpolate(value)
    local car = self.cars.smooth
    car.node.interpolate = value
    for _, wheel in ipairs(car.wheels) do
        wheel.interpolate = value
    end
    self:setCode(self:source())
end

function FixedSteps:setResetting(value)
    self.resetting = value
    self:setCode(self:source())
end

-- Each step moves both cars by the same length. The time runs slower than real time, so the speed grows by as much.
function FixedSteps:fixedUpdate(step)
    local length = FixedSteps.speed / haylen.timeScale() * step
    local turn = m.fromAxisAngle(m.right(), -length / FixedSteps.wheel.radius)
    for _, car in pairs(self.cars) do
        local node = car.node
        node.x = node.x + length
        for _, wheel in ipairs(car.wheels) do
            wheel.rotation = turn * wheel.rotation
        end
        if node.x > FixedSteps.finish then
            node.x = FixedSteps.start
            if self.resetting then
                node:resetInterpolation()
            end
        end
    end
    self.steps = self.steps + 1
end

-- The world place of a node is the place that the frame draws, while its local place is the one of the last step, and the two cars have no parent.
function FixedSteps:watch()
    local watched = self.watched
    if watched.settled or not self.cars.smooth.node.interpolate then
        return
    end
    local plain, smooth = self.cars.plain.node, self.cars.smooth.node
    watched.frames = watched.frames + 1
    watched.glided = watched.glided + (math.abs(smooth.worldPosition.x - smooth.x) > 0.01 and 1 or 0)
    watched.strayed = watched.strayed + (math.abs(plain.worldPosition.x - plain.x) > 0.001 and 1 or 0)
    if self.steps < 12 then
        return
    end
    watched.settled = true
    local ok = watched.glided > watched.frames / 2 and watched.strayed == 0
    self.results:set('between', ok and 'pass' or 'fail', 'The frames between two steps move the node with interpolate alone', string.format('Of %d frames, %d drew the green car away from its last step and %d the red one.', watched.frames, watched.glided, watched.strayed))
end

function FixedSteps:update(dt)
    FixedSteps.super.update(self, dt)
    self:watch()
    self.meshes:place()
    for _, car in pairs(self.cars) do
        car.post.transform = m.compose({car.node.x, 0.35, car.postPlace})
        Stage3D.setLabel(car.label, string.format('[b]interpolate = %s[/b]\nStep %5.2f m\nDrawn %5.2f m', tostring(car.node.interpolate), car.node.x, car.node.worldPosition.x))
    end
    self:status(string.format('A step comes %d times in each second and moves a car by %.2f m, and this frame lies %d%% of the way to the next step.', self.rate, FixedSteps.speed / self.rate, math.floor(haylen.interpolation() * 100 + 0.5)))
end

function FixedSteps:source()
    local smooth = self.cars.smooth.node.interpolate
    local lines = {
        string.format("local car = tree:add({name = 'smooth', interpolate = %s})", tostring(smooth)),
        string.format('haylen.setTimeScale(%d * haylen.fixedStep())  -- %d steps in each second.', self.rate, self.rate),
        '-- In fixedUpdate:',
        'car.x = car.x + speed * step',
        'if car.x > finish then',
        self.resetting and '    car.x = start  car:resetInterpolation()' or '    car.x = start',
        'end',
    }
    return table.concat(lines, '\n')
end

return FixedSteps
