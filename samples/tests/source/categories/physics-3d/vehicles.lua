-- The vehicles of 3D physics on the same field, driven by the same input: in the first pane a car whose engine drives its wheels through an automatic gearbox and whose suspension rides the bumps, and in the second a tank that its tracks drive and steer. The person drives both with the keyboard, a gamepad, the touch controls or a remote, over two bumps and up a ramp onto a deck, brakes, picks the torque of the engines, turns the grip of the ground from ice to rubber, grabs a vehicle by its body and throws balls at it. The code card shows the calls with the values on screen.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')
local ui = require('haylen.ui')

local PhysicsView3D = require('categories.physics-3d.physics-view')

local Vehicles = haylen.class('Vehicles3D', PhysicsView3D)

Vehicles.panes = 2

Vehicles.actions = {
    {name = 'drive', type = 'vector', up = {'key:w', 'key:up', 'button:dpadUp'}, down = {'key:s', 'key:down', 'button:dpadDown'}, left = {'key:a', 'key:left', 'button:dpadLeft'}, right = {'key:d', 'key:right', 'button:dpadRight'}, bindings = {'stick:left', 'virtualStick:drive'}},
    {name = 'brake', type = 'button', bindings = {'key:space', 'key:k', 'button:south', 'virtual:brake'}},
    {name = 'reset', type = 'button', bindings = {'key:r', 'button:west'}},
}

Vehicles.engines = {{id = '250', text = '250 N m'}, {id = '500', text = '500 N m'}, {id = '1000', text = '1000 N m'}}

-- The chassis of both vehicles faces negative z, so a quarter turn around y points it along positive x, toward the ramp.
Vehicles.facing = m.fromAxisAngle({0, 1, 0}, -math.pi / 2)
Vehicles.starts = {m.vec3(-7, 1.2, 0), m.vec3(-7, 1.4, 0)}

-- Where the vehicles that drive by themselves turn back, before the wall at each end of the field.
Vehicles.turn = 7

-- The half size of the field inside its walls, in meters.
Vehicles.field = 12

-- The time after which every run checks that both vehicles stand upright on their field.
Vehicles.checkTime = 1.5

function Vehicles:enter()
    self.autopilot = true
    self.torque = 500
    self.grip = 1
    self.wheelMeshes = {}
    self.halves = {}
    for index = 1, 2 do
        local world = physics3d.newWorld({owner = self})
        local floor, statics = Vehicles.course(world)
        local half = {world = world, floor = floor, statics = statics, heading = 1, pane = index}
        self:addVehicle(half, Vehicles.starts[index], Vehicles.facing)
        self:reach(world, {pane = index})
        self.halves[index] = half
    end
    self:showHalves()
    self.clock = 0
    self.checked = false
    self:look({yaw = math.rad(-25), pitch = math.rad(40), bounds = m.box({-12, 0, -8}, {12, 2, 8})})

    self:frame({
        code = self:codeText(),
        hint = 'Drive with WASD, the arrows, the left stick, the touch stick or the remote, and brake with Space, K, the south button or the touch button. R or the west button starts over. Without input both drive to the deck and back. Press a vehicle and drag it to grab and lift it.',
        move = false,
        act = 'Throw a ball',
        actions = Vehicles.actions,
        controls = {
            ui.toggle{id = 'autopilot', text = 'Drive without input', checked = self.autopilot, onChange = function(event) self.autopilot = event.checked end},
            ui.formField{label = 'Torque of the engines', ui.stepper{id = 'engine', items = Vehicles.engines, selected = '500', wrap = true, onChange = function(event) self:setTorque(tonumber(event.value)) end}},
            ui.formField{label = 'Grip of the ground', ui.slider{id = 'grip', value = self.grip, min = 0.05, max = 1, step = 0.05, showValue = true, decimals = 2, onChange = function(event) self:setGrip(event.value) end}},
            ui.button{id = 'reset', text = 'Start over', onClick = function() self:restart() end},
        },
        overlay = {
            ui.touchStick{id = 'driveStick', action = 'drive', radius = 110, mode = 'floating', touchOnly = true, anchor = 'bottomLeft', anchorTo = 'parent', margin = {0, 0, 24, 24}, width = 360, height = 300},
            ui.touchButton{id = 'brakeButton', action = 'brake', text = 'Brake', size = 150, touchOnly = true, anchor = 'bottomRight', anchorTo = 'parent', margin = {0, 24, 24, 0}},
        },
    })
end

function Vehicles:exit()
    Vehicles.super.exit(self)
    input.clearVirtual()
end

-- The field of a world: a floor between four walls with two bumps and a ramp up to a deck by the far wall. Returns the floor and the other bodies that never move.
function Vehicles.course(world)
    local size = Vehicles.field
    local floor = world:addBody({type = 'static', shape = physics3d.newBox({size * 2, 0.2, size * 2}), position = {0, -0.1, 0}, friction = 1})
    local statics = {
        world:addBody({type = 'static', shape = physics3d.newBox({0.4, 1.5, size * 2}), position = {-size, 0.75, 0}}),
        world:addBody({type = 'static', shape = physics3d.newBox({0.4, 1.5, size * 2}), position = {size, 0.75, 0}}),
        world:addBody({type = 'static', shape = physics3d.newBox({size * 2, 1.5, 0.4}), position = {0, 0.75, -size}}),
        world:addBody({type = 'static', shape = physics3d.newBox({size * 2, 1.5, 0.4}), position = {0, 0.75, size}}),
    }
    for _, x in ipairs({-4, -2}) do
        statics[#statics + 1] = world:addBody({type = 'static', shape = physics3d.newCylinder(12, 0.25), position = {x, 0, 0}, rotation = m.fromAxisAngle({1, 0, 0}, math.pi / 2)})
    end
    statics[#statics + 1] = world:addBody({type = 'static', shape = physics3d.newBox({4, 0.2, 12}), position = {3, 0.5, 0}, rotation = m.fromAxisAngle({0, 0, 1}, math.rad(15))})
    statics[#statics + 1] = world:addBody({type = 'static', shape = physics3d.newBox({5.9, 1, 12}), position = {7.85, 0.5, 0}})
    for _, body in ipairs(statics) do
        body.friction = 1
    end
    return floor, statics
end

-- Adds the vehicle of a half where it stands, the car in the first world and the tank in the second, with the torque of the engines on screen.
function Vehicles:addVehicle(half, position, rotation)
    local wheels = {}
    if half.pane == 1 then
        for _, corner in ipairs({{-0.9, -1.4, 0.5}, {0.9, -1.4, 0.5}, {-0.9, 1.4, 0}, {0.9, 1.4, 0}}) do
            wheels[#wheels + 1] = {position = {corner[1], -0.3, corner[2]}, radius = 0.4, width = 0.3, maxSteerAngle = corner[3]}
        end
        half.wheelWidth = 0.3
        half.vehicle = half.world:addWheeledVehicle({
            shape = physics3d.newBox({1.8, 0.6, 4}),
            position = position,
            rotation = rotation,
            centerOfMass = {0, -0.3, 0},
            wheels = wheels,
            engine = {maxTorque = self.torque},
            differentials = {{leftWheel = 3, rightWheel = 4}},
            antiRollBars = {{leftWheel = 1, rightWheel = 2}, {leftWheel = 3, rightWheel = 4}},
            gearbox = {mode = 'automatic'},
        })
        return
    end
    for _, x in ipairs({-1.4, 1.4}) do
        for _, z in ipairs({-2, -1, 0, 1, 2}) do
            wheels[#wheels + 1] = {position = {x, -0.5, z}, radius = 0.4, width = 0.4}
        end
    end
    half.wheelWidth = 0.4
    half.vehicle = half.world:addTrackedVehicle({
        shape = physics3d.newBox({2.8, 1, 5}),
        position = position,
        rotation = rotation,
        wheels = wheels,
        engine = {maxTorque = self.torque},
        leftTrack = {wheels = {1, 2, 3, 4, 5}, drivenWheel = 5},
        rightTrack = {wheels = {6, 7, 8, 9, 10}, drivenWheel = 10},
    })
end

-- Shows the field, the chassis and the wheels of both worlds. Each wheel follows the vehicle that its world holds now, so a vehicle made anew only shows its chassis again.
function Vehicles:showHalves()
    for _, half in ipairs(self.halves) do
        self:show(half.floor, {pane = half.pane, color = 'ground'})
        self:showAll(half.statics, {pane = half.pane})
        self:show(half.vehicle.body, {pane = half.pane, color = 'accent'})
        local mesh = self:wheelMesh(half.wheelWidth)
        for index = 1, half.vehicle.wheelCount do
            self:showPart(function()
                local wheel = half.vehicle:wheel(index)
                return wheel.position, wheel.rotation
            end, {mesh = mesh, pane = half.pane, color = 'rubber'})
        end
    end
end

-- Makes the vehicle of a half again at the place, with the engine on screen, and shows the chassis of the vehicle it makes.
function Vehicles:replaceVehicle(half, position, rotation)
    self:forget(half.vehicle.body)
    half.vehicle:destroy()
    self:addVehicle(half, position, rotation)
    self:show(half.vehicle.body, {pane = half.pane, color = 'accent'})
end

-- The mesh of a wheel of the width, with its axle along `x`, made once for each width.
function Vehicles:wheelMesh(width)
    local mesh = self.wheelMeshes[width]
    if not mesh then
        local tire = graphics3d.primitives.cylinder({topRadius = 0.4, bottomRadius = 0.4, height = width})
        mesh = graphics3d.newMesh(graphics3d.meshTools.merge({tire}, {m.compose({0, 0, 0}, m.fromAxisAngle(m.forward(), math.pi / 2))}))
        self.wheelMeshes[width] = mesh
    end
    return mesh
end

-- Puts both vehicles back at the start of the field.
function Vehicles:restart()
    for index, half in ipairs(self.halves) do
        half.heading = 1
        self:replaceVehicle(half, Vehicles.starts[index], Vehicles.facing)
    end
    self.clock = 0
    self.checked = false
end

-- The engine of a vehicle is fixed once it is made, so both vehicles are made again with the new torque where they stand, moving as they moved.
function Vehicles:setTorque(value)
    self.torque = value
    for _, half in ipairs(self.halves) do
        local body = half.vehicle.body
        local position, rotation = body.position, body.rotation
        local linear, angular = body.linearVelocity, body.angularVelocity
        self:replaceVehicle(half, position, rotation)
        half.vehicle.body.linearVelocity = linear
        half.vehicle.body.angularVelocity = angular
    end
end

-- The tires grip as the friction of the ground lets them, from ice to rubber.
function Vehicles:setGrip(value)
    self.grip = value
    for _, half in ipairs(self.halves) do
        half.floor.friction = value
        for _, body in ipairs(half.statics) do
            body.friction = value
        end
    end
end

function Vehicles:update(dt)
    Vehicles.super.update(self, dt)
    if input.pressed('reset') then
        self:restart()
    end
    self:setCode(self:codeText())
    local car, tank = self.halves[1].vehicle, self.halves[2].vehicle
    self:status(string.format('Car %.0f RPM, gear %d, %.0f km/h. Tank %.0f RPM, gear %d, %.0f km/h.', car.rpm, car.gear, car.body.linearVelocity:length() * 3.6, tank.rpm, tank.gear, tank.body.linearVelocity:length() * 3.6))
    if self.clock >= Vehicles.checkTime and not self.checked then
        self.checked = true
        for index, name in ipairs({'car', 'tank'}) do
            local body = self.halves[index].vehicle.body
            local up = body.rotation:rotate(m.vec3(0, 1, 0)).y
            local onField = math.abs(body.x) < Vehicles.field and math.abs(body.z) < Vehicles.field and body.y > 0 and body.y < 4 and up > 0.7
            self:check(name, onField, string.format('The %s stays on its field', name), string.format('It stands at %.1f m along and %.1f m up, and its up points %.2f up.', body.x, body.y, up))
        end
    end
end

-- The throttle, the steering and the brake: the input, or without input a drive toward the deck that turns back once it passes the place where it turns, and the same toward the near wall.
function Vehicles:driving(half)
    local x, y = input.vector('drive')
    if x ~= 0 or y ~= 0 or not self.autopilot then
        return -y, x, input.down('brake') and 1 or 0
    end
    local along = half.vehicle.body.x
    if (half.heading > 0 and along > Vehicles.turn) or (half.heading < 0 and along < -Vehicles.turn) then
        half.heading = -half.heading
    end
    return half.heading, 0, 0
end

-- The car steers its front wheels, and the tank runs its tracks against each other to turn, spinning on the spot without throttle.
function Vehicles:fixedUpdate(step)
    self.clock = self.clock + step
    for _, half in ipairs(self.halves) do
        local throttle, steer, brake = self:driving(half)
        local vehicle = half.vehicle
        vehicle.brake = brake
        if half.pane == 1 then
            vehicle.forward = throttle
            vehicle.right = steer
        else
            vehicle.forward = math.abs(throttle) >= math.abs(steer) and throttle or math.abs(steer)
            vehicle.leftRatio = steer < 0 and -1 or 1
            vehicle.rightRatio = steer > 0 and -1 or 1
        end
        half.world:step(step)
    end
end

-- The card shows the car with the torque on screen, how the input drives both vehicles and the grip of the ground.
function Vehicles:codeText()
    return table.concat({
        'local car = world:addWheeledVehicle({shape = physics3d.newBox({1.8, 0.6, 4}), wheels = wheels,',
        string.format('    engine = {maxTorque = %d}, differentials = {{leftWheel = 3, rightWheel = 4}}})', self.torque),
        "local x, y = input.vector('drive')",
        "car.forward, car.right, car.brake = -y, x, input.down('brake') and 1 or 0",
        'tank.leftRatio, tank.rightRatio = x < 0 and -1 or 1, x > 0 and -1 or 1',
        string.format('ground.friction = %.2f', self.grip),
    }, '\n')
end

function Vehicles:draw()
    self:compare('WheeledVehicle3D', 'TrackedVehicle3D')
end

return Vehicles
