-- Two cars whose rear wheels drive take the same corner with the throttle held down, as a key holds it: without traction control the power spins the rear wheels and swings the car around, with it the car keeps its line. Each car leaves a trail of its path. The person drives both cars at once with one input, or lets them take the corner again and again by themselves, and changes the speed of the corner, which wheels drive and how much the traction control holds back. The code card shows the options of the car with the values on screen.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')
local ui = require('haylen.ui')

local Models = require('harness.models')
local PhysicsView3D = require('categories.physics-3d.physics-view')

local TractionControl = haylen.class('TractionControl3D', PhysicsView3D)

TractionControl.panes = 2

TractionControl.actions = {
    {name = 'drive', type = 'vector', up = {'key:w', 'key:up', 'button:dpadUp'}, down = {'key:s', 'key:down', 'button:dpadDown'}, left = {'key:a', 'key:left', 'button:dpadLeft'}, right = {'key:d', 'key:right', 'button:dpadRight'}, bindings = {{binding = 'stick:left', angularDeadZone = 0.26}, {binding = 'virtualStick:drive', angularDeadZone = 0.26}}},
    {name = 'reset', type = 'button', bindings = {'key:r', 'button:west'}},
}

-- The car of 1.5 tonnes: the places of its wheels, the radius of a wheel and the wheels of the axles that each choice drives.
TractionControl.wheels = {{-0.8, -0.1, -1.35}, {0.8, -0.1, -1.35}, {-0.8, -0.1, 1.35}, {0.8, -0.1, 1.35}}
TractionControl.radius = 0.33
TractionControl.layouts = {{id = 'rear', text = 'Rear wheels'}, {id = 'front', text = 'Front wheels'}, {id = 'all', text = 'All wheels'}}
TractionControl.axles = {rear = {{3, 4}}, front = {{1, 2}}, all = {{1, 2}, {3, 4}}}

-- The ground is a square of this half size in meters, and the cars start near its corner and head along negative z.
TractionControl.half = 22
TractionControl.start = m.vec3(-10, 0.7, 18)

-- How long in seconds a run waits on its springs, drives on out of the corner, and how long it takes at most.
TractionControl.settle = 0.5
TractionControl.leave = 1.5
TractionControl.longest = 9

-- The slide in radians between where a car points and where it goes that a car on its line stays under, and that a car which swings around passes.
TractionControl.held = 0.3
TractionControl.swung = 1

-- The trail of each car: how many marks it keeps, the size of one in meters and the seconds between two.
TractionControl.trail = {count = 60, size = {0.35, 0.02, 0.35}, every = 0.1}

function TractionControl:enter()
    self.share = 1
    self.speed = 8
    self.layout = 'rear'
    self.autopilot = true
    self.shape = physics3d.newBox({1.6, 0.6, 4.2})
    self.halves = {{pane = 1, color = 'bad', share = 0}, {pane = 2, color = 'good', share = self.share}}
    for _, half in ipairs(self.halves) do
        self:addTrail(half)
    end
    self:restart()
    self:look({yaw = math.rad(-20), pitch = math.rad(48), bounds = m.box3d({-14, 0, -8}, {16, 1.5, 20})})

    self:frame({
        code = self:codeText(),
        hint = 'Both cars get the same input: drive them with WASD, the arrows, the left stick, the touch stick or the remote. R or the west button starts over. Without input they hold the throttle down through the corner.',
        move = false,
        act = false,
        actions = TractionControl.actions,
        controls = {
            ui.toggle{id = 'autopilot', text = 'Drive without input', checked = self.autopilot, onChange = function(event) self.autopilot = event.checked end},
            ui.formField{label = 'Traction control', ui.slider{id = 'share', value = self.share, min = 0, max = 1, step = 0.05, showValue = true, decimals = 2, onChange = function(event) self:set('share', event.value) end}},
            ui.formField{label = 'Wheels that drive', ui.stepper{id = 'layout', items = TractionControl.layouts, selected = self.layout, loop = true, onChange = function(event) self:set('layout', event.selected) end}},
            ui.formField{label = 'Speed of the corner in m/s', ui.slider{id = 'speed', value = self.speed, min = 5, max = 10, step = 0.5, showValue = true, decimals = 1, onChange = function(event) self:set('speed', event.value) end}},
            ui.button{id = 'reset', text = 'Start over', onClick = function() self:restart() end},
        },
        overlay = {
            ui.touchStick{id = 'driveStick', action = 'drive', radius = 110, mode = 'floating', touchOnly = true, anchor = 'bottomLeft', anchorTo = 'parent', margin = {0, 0, 24, 24}, width = 360, height = 300},
        },
    })
end

function TractionControl:exit()
    TractionControl.super.exit(self)
    input.clearVirtual()
end

-- Adds the marks of the trail of a pane, which wait under the ground until the car leaves them.
function TractionControl:addTrail(half)
    half.marks = {}
    local mesh = graphics3d.newMesh(graphics3d.primitives.box({size = TractionControl.trail.size}))
    for index = 1, TractionControl.trail.count do
        half.marks[index] = self:renderWorld(half.pane):add({mesh = mesh, materials = {self:material(half.color)}, castsShadows = false})
    end
end

function TractionControl:set(name, value)
    self[name] = value
    self.halves[2].share = self.share
    self:restart()
    self:setCode(self:codeText())
end

-- Builds the world of each pane again, with its ground and a car at the start, and clears the trails.
function TractionControl:restart()
    self:clear()
    self.clock = 0
    self.phase = 'settle'
    local size = TractionControl.half * 2
    for _, half in ipairs(self.halves) do
        if half.world then
            half.world:destroy()
        end
        half.world = physics3d.world(self:nodesWorld(half.pane), {interpolate = true})
        self:show(half.world:addBody({type = 'static', shape = physics3d.newBox({size, 1, size}), position = {0, -0.5, 0}}), {pane = half.pane, color = 'ground'})
        self:reach(half.world, {pane = half.pane})
        half.car = half.world:addWheeledVehicle(self:carOptions(half.share))
        self:showCar(half)
        half.cornering, half.turned, half.slide, half.left, half.marked = false, 0, 0, nil, 0
        for _, mark in ipairs(half.marks) do
            TractionControl.place(mark, m.vec3(0, -2, 0))
        end
    end
end

function TractionControl.place(mark, position)
    mark.transform = m.compose(position, m.quat(0, 0, 0, 1), {1, 1, 1})
end

function TractionControl:carOptions(share)
    local wheels, differentials = {}, {}
    for index, place in ipairs(TractionControl.wheels) do
        wheels[index] = {position = place, radius = TractionControl.radius, width = 0.22, suspensionMinLength = 0.1, suspensionMaxLength = 0.3, maxSteerAngle = place[3] < 0 and 0.6 or 0}
    end
    local axles = TractionControl.axles[self.layout]
    for index, axle in ipairs(axles) do
        differentials[index] = {leftWheel = axle[1], rightWheel = axle[2], engineTorqueRatio = 1 / #axles}
    end
    return {
        shape = self.shape, position = TractionControl.start, centerOfMass = {0, -0.15, 0}, wheels = wheels, differentials = differentials,
        antiRollBars = {{leftWheel = 1, rightWheel = 2}, {leftWheel = 3, rightWheel = 4}}, tractionControl = share,
    }
end

-- Draws the model of the car in the color of its pane, with its four wheels.
function TractionControl:showCar(half)
    local rubber, metal = self:material('rubber'), self:material('metal')
    local car = half.car
    local model = Models.get('physics-3d/vehicles', 'Car')
    local paint = {paint = self:material(half.color), glass = self:material('glass'), light = self:material('accent', {emissive = 2}), tail = self:material('bad', {emissive = 2}), trim = rubber}
    self:showPart(function()
        return car.body.position, car.body.rotation
    end, {pane = half.pane, mesh = model.mesh, materials = Models.materials(model, paint)})
    local tire = Models.get('physics-3d/vehicles', 'CarWheel')
    for index = 1, car.wheelCount do
        self:showPart(function()
            local wheel = car:wheel(index)
            return wheel.position, wheel.rotation
        end, {pane = half.pane, mesh = tire.mesh, materials = Models.materials(tire, {tire = rubber, rim = metal, hub = self:material('scenery')})})
    end
end

-- What both cars do: the input of the person, or the whole throttle with the whole lock to the right in the corner, which each car leaves once it turned a quarter.
function TractionControl:driving(half)
    local x, y = input.vector('drive')
    if x ~= 0 or y ~= 0 then
        self.touched = true
    end
    if self.touched and (x ~= 0 or y ~= 0 or not self.autopilot) then
        return -y, x
    end
    if not self.autopilot or self.phase == 'settle' then
        return 0, 0
    end
    if not half.cornering and half.car.body.linearVelocity:length() >= self.speed then
        half.cornering = true
    end
    return 1, half.cornering and half.turned > -math.pi / 2 and 1 or 0
end

function TractionControl:fixedUpdate(step)
    self.clock = self.clock + step
    if self.phase == 'settle' and self.clock >= TractionControl.settle then
        self.phase = 'drive'
    end
    for _, half in ipairs(self.halves) do
        half.car.forward, half.car.right = self:driving(half)
        half.world:step(step)
        self:measure(half, step)
    end
    local done = self.halves[1].left and self.halves[2].left and math.min(self.halves[1].left, self.halves[2].left) >= TractionControl.leave
    if self.autopilot and (done or self.clock >= TractionControl.longest) then
        self:settleChecks()
        self:restart()
    end
end

-- Follows how far a car turned, its largest slide, how long ago it left the corner and the trail behind it.
function TractionControl:measure(half, step)
    local body = half.car.body
    local velocity = body.linearVelocity
    local ahead = velocity:dot(body.rotation:rotate(m.vec3(0, 0, -1)))
    local across = velocity:dot(body.rotation:rotate(m.vec3(1, 0, 0)))
    if velocity:length() > 1 then
        half.slide = math.max(half.slide, math.abs(math.atan(across, ahead)))
    end
    if half.cornering then
        half.turned = half.turned + body.angularVelocity.y * step
        if half.turned <= -math.pi / 2 then
            half.left = (half.left or 0) + step
        end
    end
    local trail = TractionControl.trail
    local mark = math.floor(self.clock / trail.every)
    if mark > half.marked then
        half.marked = mark
        TractionControl.place(half.marks[mark % trail.count + 1], m.vec3(body.x, 0.01, body.z))
    end
end

-- A run by the test itself with the values it starts with checks that only the car without traction control swings around.
function TractionControl:settleChecks()
    if self.touched or self.checked or self.share ~= 1 or self.layout ~= 'rear' then
        return
    end
    self.checked = true
    local free, held = self.halves[1].slide, self.halves[2].slide
    self:check('free', free > TractionControl.swung, 'The car without traction control swings around', string.format('It slid %.2f rad.', free))
    self:check('held', held < TractionControl.held, 'The car with traction control keeps its line', string.format('It slid %.2f rad.', held))
end

-- The automatic run waits until both cars left their first corner.
function TractionControl:hasPendingSteps()
    return self.autopilot and not self.touched and not self.checked
end

-- The card shows the options of the car that decide who drives and how much the traction control holds back, and the input.
function TractionControl:codeText()
    local axles = TractionControl.axles[self.layout]
    local lines = {}
    for index, axle in ipairs(axles) do
        lines[index] = string.format('{leftWheel = %d, rightWheel = %d, engineTorqueRatio = %s}', axle[1], axle[2], #axles == 1 and '1' or '0.5')
    end
    return table.concat({
        'local car = world:addWheeledVehicle({',
        '    shape = chassis, wheels = wheels, antiRollBars = bars,',
        string.format('    differentials = {%s},', table.concat(lines, ', ')),
        string.format('    tractionControl = %.2f,', self.share),
        '})',
        'car.forward, car.right = 1, 1',
    }, '\n')
end

function TractionControl:update(dt)
    TractionControl.super.update(self, dt)
    if input.pressed('reset') then
        self:restart()
    end
    self:status(string.format('Largest slide without %.0f degrees, with %.0f degrees.', math.deg(self.halves[1].slide), math.deg(self.halves[2].slide)))
end

function TractionControl:draw()
    self:compare('No traction control', 'Traction control')
end

return TractionControl
