-- The vehicles of 3D physics over the same bumps, driven by the same input: on the left a car whose engine drives its wheels through an automatic gearbox and whose suspension rides the bumps, and on the right a tank that its tracks drive over them.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')
local ui = require('haylen.ui')

local PhysicsView3D = require('categories.physics-3d.physics-view')

local Vehicles = haylen.class('Vehicles3D', PhysicsView3D)

Vehicles.code = [[
local car = world:addWheeledVehicle({shape = physics3d.newBox({1.8, 0.6, 4}),
    centerOfMass = {0, -0.3, 0}, wheels = wheels, gearbox = {mode = 'automatic'},
    differentials = {{leftWheel = 3, rightWheel = 4}}})
car.forward = input.vector('drive')
car.brake = input.down('brake') and 1 or 0]]

Vehicles.actions = {
    {name = 'drive', type = 'vector', up = {'key:w', 'key:up', 'button:dpadUp'}, down = {'key:s', 'key:down', 'button:dpadDown'}, left = {'key:a', 'key:left', 'button:dpadLeft'}, right = {'key:d', 'key:right', 'button:dpadRight'}, bindings = {'stick:left', 'virtualStick:drive'}},
    {name = 'brake', type = 'button', bindings = {'key:space', 'key:k', 'button:south', 'virtual:brake'}},
    {name = 'reset', type = 'button', bindings = {'key:r', 'button:west'}},
}

-- The chassis of both vehicles faces negative z, so a quarter turn around y points it along positive x, to the right of the side view.
Vehicles.facing = m.fromAxisAngle({0, 1, 0}, -math.pi / 2)
Vehicles.start = {-7, 1.2, 0}

-- Where the vehicles that drive by themselves turn back, before the wall at each end of the course.
Vehicles.turn = 7

-- The time after which every run checks that both vehicles stand upright on their course.
Vehicles.checkTime = 1.5

-- The courses are wide, so the halves stand farther apart than in the other tests.
Vehicles.halfOffset = 13

function Vehicles:enter()
    self:frame{
        code = Vehicles.code,
        hint = 'Drive with A and D, the arrows or the left stick and brake with Space, K or the south button. R or the west button starts over. Without input both drive to the far wall and back. Drag or use the right stick to turn the view, and the wheel, a pinch, Z and X or the triggers to move it.',
        controls = {
            ui.checkbox{id = 'autopilot', text = 'Drive without input', checked = true, onChange = function(event) self.autopilot = event.checked end},
            ui.button{id = 'reset', text = 'Start over', onClick = function() self:build() end},
        },
        actions = Vehicles.actions,
        overlay = {
            ui.touchStick{action = 'drive', radius = 110, mode = 'floating', touchOnly = true, anchor = 'bottomLeft', anchorTo = 'parent', margin = {0, 0, 24, 24}, width = 360, height = 300},
            ui.touchButton{action = 'brake', text = 'Brake', size = 150, touchOnly = true, anchor = 'bottomRight', anchorTo = 'parent', margin = {0, 24, 24, 0}},
        },
    }
    self.autopilot = true
    self:build()
    self:look({pitch = math.rad(24)})
end

function Vehicles:exit()
    Vehicles.super.exit(self)
    input.clearVirtual()
end

-- The course of a half: a long floor between two walls with two bumps and a ramp up to a deck that reaches the far wall.
function Vehicles.course(world)
    local statics = {
        world:addBody({type = 'static', shape = physics3d.newBox({24, 0.2, 12}), position = {0, -0.1, 0}, friction = 1}),
        world:addBody({type = 'static', shape = physics3d.newBox({0.4, 4, 12}), position = {-11, 2, 0}}),
        world:addBody({type = 'static', shape = physics3d.newBox({0.4, 4, 12}), position = {11, 2, 0}}),
    }
    for _, x in ipairs({-4, -2}) do
        statics[#statics + 1] = world:addBody({type = 'static', shape = physics3d.newCylinder(12, 0.25), position = {x, 0, 0}, rotation = m.fromAxisAngle({1, 0, 0}, math.pi / 2)})
    end
    statics[#statics + 1] = world:addBody({type = 'static', shape = physics3d.newBox({4, 0.2, 12}), position = {3, 0.5, 0}, rotation = m.fromAxisAngle({0, 0, 1}, math.rad(15))})
    statics[#statics + 1] = world:addBody({type = 'static', shape = physics3d.newBox({5.9, 1, 12}), position = {7.85, 0.5, 0}})
    return statics
end

function Vehicles:build()
    self.halves = self.halves or {}
    self:clear()
    for index = 1, 2 do
        local previous = self.halves[index]
        if previous then
            previous.world:destroy()
        end
        local world = physics3d.newWorld({owner = self})
        local half = {world = world, statics = Vehicles.course(world), heading = 1, offset = (index - 1.5) * 2 * self.halfOffset}
        local wheelWidth
        if index == 1 then
            local wheels = {}
            for _, corner in ipairs({{-0.9, -1.4, 0.5}, {0.9, -1.4, 0.5}, {-0.9, 1.4, 0}, {0.9, 1.4, 0}}) do
                wheels[#wheels + 1] = {position = {corner[1], -0.3, corner[2]}, radius = 0.4, width = 0.3, maxSteerAngle = corner[3]}
            end
            wheelWidth = 0.3
            half.vehicle = world:addWheeledVehicle({
                shape = physics3d.newBox({1.8, 0.6, 4}),
                position = Vehicles.start,
                rotation = Vehicles.facing,
                centerOfMass = {0, -0.3, 0},
                wheels = wheels,
                differentials = {{leftWheel = 3, rightWheel = 4}},
                antiRollBars = {{leftWheel = 1, rightWheel = 2}, {leftWheel = 3, rightWheel = 4}},
                gearbox = {mode = 'automatic'},
            })
        else
            local wheels = {}
            for _, x in ipairs({-1.4, 1.4}) do
                for _, z in ipairs({-2, -1, 0, 1, 2}) do
                    wheels[#wheels + 1] = {position = {x, -0.5, z}, radius = 0.4, width = 0.4}
                end
            end
            wheelWidth = 0.4
            half.vehicle = world:addTrackedVehicle({
                shape = physics3d.newBox({2.8, 1, 5}),
                position = {Vehicles.start[1], 1.4, 0},
                rotation = Vehicles.facing,
                wheels = wheels,
                leftTrack = {wheels = {1, 2, 3, 4, 5}, drivenWheel = 5},
                rightTrack = {wheels = {6, 7, 8, 9, 10}, drivenWheel = 10},
            })
        end
        self:showVehicle(half, wheelWidth)
        self.halves[index] = half
    end
    self.clock = 0
    self.checked = false
end

-- Shows the course, the chassis and each wheel of a half, the wheels where the vehicle puts their models, with their axles along `x`.
function Vehicles:showVehicle(half, wheelWidth)
    local vehicle = half.vehicle
    self:showAll(half.statics, {offset = half.offset})
    self:show(vehicle.body, {offset = half.offset, color = 'hot'})
    local mesh = graphics3d.newMesh({positions = PhysicsView3D.along(physics3d.newCylinder(wheelWidth, 0.4):triangles(), 'x'), generateNormals = PhysicsView3D.smoothing})
    for index = 1, vehicle.wheelCount do
        self:showPart(function()
            local wheel = vehicle:wheel(index)
            return wheel.position, wheel.rotation
        end, {mesh = mesh, offset = half.offset, color = 'wheel'})
    end
end

function Vehicles:update(dt)
    Vehicles.super.update(self, dt)
    if input.pressed('reset') then
        self:build()
    end
    local car, tank = self.halves[1].vehicle, self.halves[2].vehicle
    self:status(string.format('The car runs at %.0f RPM in gear %d. The tank runs at %.0f RPM in gear %d.', car.rpm, car.gear, tank.rpm, tank.gear))
    if self.clock >= Vehicles.checkTime and not self.checked then
        self.checked = true
        for index, name in ipairs({'car', 'tank'}) do
            local body = self.halves[index].vehicle.body
            local up = body.rotation:rotate(m.vec3(0, 1, 0)).y
            local onCourse = math.abs(body.x) < 11 and body.y > 0 and body.y < 4 and up > 0.7
            self:check(name, onCourse, string.format('The %s stays on its course', name), string.format('It stands at %.1f m along and %.1f m up, and its up points %.2f up.', body.x, body.y, up))
        end
    end
end

-- The throttle of a vehicle: the input, or without input a drive toward the far wall that turns back once it passes the place where it turns, and the same toward the near wall.
function Vehicles:throttle(half)
    local driveX = input.vector('drive')
    if driveX ~= 0 or not self.autopilot then
        return driveX, input.down('brake') and 1 or 0
    end
    local x = half.vehicle.body.x
    if (half.heading > 0 and x > Vehicles.turn) or (half.heading < 0 and x < -Vehicles.turn) then
        half.heading = -half.heading
    end
    return half.heading, 0
end

function Vehicles:fixedUpdate(step)
    self.clock = self.clock + step
    for _, half in ipairs(self.halves) do
        local forward, brake = self:throttle(half)
        half.vehicle.forward = forward
        half.vehicle.brake = brake
        half.world:step(step)
    end
end

function Vehicles:draw()
    self:compare('WheeledVehicle3D', 'TrackedVehicle3D', 5)
end

return Vehicles
