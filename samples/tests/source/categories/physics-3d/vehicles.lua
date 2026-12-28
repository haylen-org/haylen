-- The vehicles of 3D physics at their real size in meters, each a model built in Blender over the shapes of its physics, on one course with a pond: a car with rear-wheel drive, a motorcycle with its rider that leans into its turns and a tank on its tracks, each a tree of 3D nodes whose `vehicle3d` component builds the vehicle from its wheel nodes, and a motorboat that a `Boat3D` drives on the water of the pond. The person picks the vehicle to drive, which the camera follows, and drives it with the keyboard, a gamepad, the touch controls or a remote, over two bumps and up a ramp onto a deck or across the pond, brakes, turns the grip of the ground from ice to rubber, grabs a vehicle by its body and throws balls at it, while the others wait with their brakes on. The code card shows the calls of the vehicle that the person drives.
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local physics3d = require('haylen.physics3d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Models = require('harness.models')
local PhysicsView3D = require('categories.physics-3d.physics-view')

local Vehicles = haylen.class('Vehicles3D', PhysicsView3D)

Vehicles.actions = {
    {name = 'drive', type = 'vector', up = {'key:w', 'key:up', 'button:dpadUp'}, down = {'key:s', 'key:down', 'button:dpadDown'}, left = {'key:a', 'key:left', 'button:dpadLeft'}, right = {'key:d', 'key:right', 'button:dpadRight'}, bindings = {'stick:left', 'virtualStick:drive'}},
    {name = 'brake', type = 'button', bindings = {'key:space', 'key:k', 'button:south', 'virtual:brake'}},
    {name = 'reset', type = 'button', bindings = {'key:r', 'button:west'}},
}

Vehicles.choices = {{id = 'car', text = 'Car'}, {id = 'motorcycle', text = 'Motorcycle'}, {id = 'tank', text = 'Tank'}, {id = 'boat', text = 'Boat'}}

-- Every vehicle faces negative z, so a quarter turn around y points it along positive x, toward the ramp.
Vehicles.facing = m.fromAxisAngle({0, 1, 0}, -math.pi / 2)

-- The road wheels of the tank, five on each side, each in its track, with the rearmost wheel of each track driven.
function Vehicles.trackWheels()
    local wheels = {}
    for _, side in ipairs({{x = -1.45, track = 'left'}, {x = 1.45, track = 'right'}}) do
        for _, z in ipairs({-2.4, -1.2, 0, 1.2, 2.4}) do
            wheels[#wheels + 1] = {x = side.x, z = z, track = side.track, driven = z == 2.4}
        end
    end
    return wheels
end

-- The rear tires of the car hold a little more across the wheel than the front ones, as the wider rear tires of a road car do, so the car slides wide at the limit instead of swinging its driven rear out.
Vehicles.rearTire = {{0, 0}, {0.05, 1.4}, {0.35, 1.2}}

-- The vehicles of nodes: the model of the chassis and of its wheels in `content/physics-3d/vehicles.glb`, where the chassis starts, the properties of its `vehicle3d` component and its wheels, each at `x`, `z` under the chassis with whether it steers, is driven or runs in a track and the lateral friction of its tire. A car of 1.3 tonnes with its mass low and its rear wheels driven on tires that grip more, a motorcycle of 300 kilograms with its rider, whose mass lies at the bottom of its chassis, so its lean holds it upright while it stands, and a tank of 12 tonnes, whose tracks slide sideways as easily as steel does, so its engine turns it on the spot.
Vehicles.kinds = {
    car = {
        model = 'Car', wheelModel = 'CarWheel', start = {-10, 0.8, -8.5},
        vehicle = {size = m.vec3(1.6, 0.6, 4.2), mass = 1300, centerOfMass = m.vec3(0, -0.15, 0), maxTorque = 300},
        wheel = {height = -0.1, radius = 0.33, width = 0.22, suspensionMinLength = 0.1, suspensionMaxLength = 0.3},
        wheels = {{x = -0.8, z = -1.35, steer = 0.5}, {x = 0.8, z = -1.35, steer = 0.5}, {x = -0.8, z = 1.35, driven = true, lateralFriction = Vehicles.rearTire}, {x = 0.8, z = 1.35, driven = true, lateralFriction = Vehicles.rearTire}},
    },
    motorcycle = {
        model = 'Motorcycle', wheelModel = 'MotorcycleWheel', start = {-10, 0.8, -6},
        vehicle = {size = m.vec3(0.4, 0.6, 1.6), mass = 300, centerOfMass = m.vec3(0, -0.3, 0), maxTorque = 80, lean = true},
        wheel = {height = 0, radius = 0.32, width = 0.13, suspensionMinLength = 0.2, suspensionMaxLength = 0.45},
        wheels = {{x = 0, z = -0.75, steer = 0.4}, {x = 0, z = 0.75, driven = true}},
    },
    tank = {
        model = 'Tank', wheelModel = 'TankWheel', start = {-9, 1.2, -3.2},
        vehicle = {size = m.vec3(3.4, 1, 6.4), mass = 12000, centerOfMass = m.vec3(0, -0.3, 0), maxTorque = 1500, drive = 'tracks'},
        wheel = {height = -0.3, radius = 0.4, width = 0.42, suspensionMinLength = 0.2, suspensionMaxLength = 0.4, trackLateralFriction = 1},
        wheels = Vehicles.trackWheels(),
    },
}

-- How the tank turns: under the throttle its inner track runs this share slower, which draws a wide arc, and without throttle its tracks run against each other, with as much gas as holds the turning rate in radians per second.
Vehicles.tankTurn = {throttle = 0.2, slower = 0.45, rate = 1.1, gain = 2}

-- The motorboat of 900 kilograms over a box of its hull, which floats with its keel about 0.2 meters under the water, and the propeller under its stern.
Vehicles.boat = {start = {-6, -0.1, 7}, size = {1.5, 0.6, 3.9}, center = {0, -0.05, 0}, mass = 900, thrustPoint = {0, -0.3, 1.9}, maxThrust = 3000}

-- The course: land from z -12 to 2 with its top at the level 0 and a pond beside it from z 2 to 12, whose water lies 0.3 meters under the land.
Vehicles.half = 14

-- The half size of the box that the camera frames around the vehicle that the person drives and follows it with, the vehicle with the ground it drives over next.
Vehicles.around = m.vec3(6, 1.5, 6)

-- The deck at the top of the ramp: its middle along the course and its length.
Vehicles.deck = {x = 7.85, length = 5.9}

-- How a vehicle drives by itself: at a calm speed in meters per second, slowing as a driver does with a deceleration in meters per second squared at full grip, which the grip of the ground scales, so it stops with its ends this many meters short of the end of the deck or of the pond and the walls, and turns back once it stands still.
Vehicles.cruise = 4
Vehicles.slowing = 2
Vehicles.room = 1
Vehicles.still = 0.1

-- How far in meters a vehicle that drives by itself may stray across the course from where it starts.
Vehicles.lane = 1

-- How the boat, which the waves push aside, keeps its line when it drives by itself: it points its bow back toward the line by the angle in radians for each meter it strays, up to the largest angle, and turns its rudder by the error of its heading in radians and by its turning rate in radians per second, so its heading settles instead of swinging.
Vehicles.keepLine = {angle = 0.3, maxAngle = 0.35, heading = 3, turning = 1}

-- The time after which every run checks that each vehicle stands upright on the course and the boat floats upright on the pond.
Vehicles.checkTime = 1.5

function Vehicles:enter()
    self.autopilot = true
    self.grip = 1
    self.picked = 'car'
    self:build()
    self:look({yaw = math.rad(-25), pitch = math.rad(40), bounds = self:pickedBounds()})

    self:frame({
        code = self:codeText(),
        hint = 'Pick a vehicle and drive it with WASD, the arrows, the left stick, the touch stick or the remote, and brake with Space, K, the south button or the touch button. R or the west button starts over. Without input it drives to the far end and back. Press a vehicle and drag it to grab and lift it.',
        move = false,
        act = 'Throw a ball',
        actions = Vehicles.actions,
        controls = {
            ui.formField{label = 'Vehicle to drive', ui.stepper{id = 'vehicle', items = Vehicles.choices, selected = self.picked, wrap = true, onChange = function(event) self:pick(event.value) end}},
            ui.toggle{id = 'autopilot', text = 'Drive without input', checked = self.autopilot, onChange = function(event) self.autopilot = event.checked end},
            ui.formField{label = 'Grip of the ground', ui.slider{id = 'grip', value = self.grip, min = 0.05, max = 1, step = 0.05, showValue = true, decimals = 2, onChange = function(event) self:setGrip(event.value) end}},
            ui.button{id = 'reset', text = 'Start over', onClick = function() self:build() end},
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

-- Builds the course, the vehicles and the pond again where they start.
function Vehicles:build()
    if self.world then
        self.world:destroy()
        self.tree:clear()
    end
    self:clear()
    self.world = physics3d.world(scene.world(self), {interpolate = true})
    self.tree = nodes3d.tree(scene.world(self))
    self.statics = self:course()
    self.nodeParts = {}
    self.rides = {}
    for _, name in ipairs({'car', 'motorcycle', 'tank'}) do
        self.rides[name] = self:addRide(name)
    end
    self:addBoat()
    self:setGrip(self.grip)
    self:reach(self.world)
    self.heading = 1
    self.turns = 0
    self.strayed = 0
    self.tripChecked = false
    self.clock = 0
    self.checked = false
end

-- The course of the world: the land and the bed of the pond between four walls, two speed bumps 10 centimeters high across the land and a ramp up to a deck.
function Vehicles:course()
    local half = Vehicles.half
    local statics = {
        self:addStatic(physics3d.newBox({half * 2, 1.6, 14}), {0, -0.8, -5}, 'ground'),
        self:addStatic(physics3d.newBox({half * 2, 0.2, 10}), {0, -1.7, 7}, 'stone'),
        self:addStatic(physics3d.newBox({0.4, 2.8, 24.8}), {-half - 0.2, -0.2, 0}, 'scenery'),
        self:addStatic(physics3d.newBox({0.4, 2.8, 24.8}), {half + 0.2, -0.2, 0}, 'scenery'),
        self:addStatic(physics3d.newBox({half * 2 + 0.8, 2.8, 0.4}), {0, -0.2, -12.2}, 'scenery'),
        self:addStatic(physics3d.newBox({half * 2 + 0.8, 2.8, 0.4}), {0, -0.2, 12.2}, 'scenery'),
        self:addStatic(physics3d.newBox({4, 0.2, 10}), {3, 0.5, -6}, 'wood', m.fromAxisAngle({0, 0, 1}, math.rad(15))),
        self:addStatic(physics3d.newBox({Vehicles.deck.length, 1, 10}), {Vehicles.deck.x, 0.5, -6}, 'wood'),
    }
    for _, x in ipairs({-4, -2}) do
        statics[#statics + 1] = self:addStatic(physics3d.newCylinder(14, 0.15), {x, -0.05, -5}, 'stone', m.fromAxisAngle({1, 0, 0}, math.pi / 2))
    end
    return statics
end

-- Adds a static body of the course in a color of the palette.
function Vehicles:addStatic(shape, position, color, rotation)
    local body = self.world:addBody({type = 'static', shape = shape, position = position, rotation = rotation})
    self:show(body, {color = color})
    return body
end

-- Adds a vehicle of nodes: a node for the chassis with the `vehicle3d` component, a node at each wheel with the `vehicleWheel3d` component and a node under each wheel for its model, which the component turns as the wheel spins and steers. The models draw where their nodes are.
function Vehicles:addRide(name)
    local kind = Vehicles.kinds[name]
    local root = self.tree:add({name = name, position = m.vec3(kind.start[1], kind.start[2], kind.start[3]), rotation = Vehicles.facing})
    local chassis = root:addComponent('vehicle3d', kind.vehicle)
    local looks = self:looks()
    self:showNode(root, kind.model, looks[kind.model])
    for index, place in ipairs(kind.wheels) do
        local wheel = root:add({name = 'wheel' .. index, position = m.vec3(place.x, kind.wheel.height, place.z)})
        wheel:addComponent('vehicleWheel3d', {
            radius = kind.wheel.radius, width = kind.wheel.width,
            suspensionMinLength = kind.wheel.suspensionMinLength, suspensionMaxLength = kind.wheel.suspensionMaxLength,
            maxSteerAngle = place.steer or 0, driven = place.driven or false, track = place.track or 'none', lateralFriction = place.lateralFriction, trackLateralFriction = kind.wheel.trackLateralFriction,
        })
        self:showNode(wheel:add({name = 'model'}), kind.wheelModel, looks.Wheel)
    end
    return {node = root, drive = physics3d.vehicle(chassis)}
end

-- The motorboat, a hull that floats on the water of the pond, which a `Boat3D` drives.
function Vehicles:addBoat()
    local spec = Vehicles.boat
    local size = spec.size
    local volume = size[1] * size[2] * size[3]
    local hull = physics3d.newCompound({{shape = physics3d.newBox(size, {density = spec.mass / volume}), position = spec.center}})
    self.pond = self.world:addForceField({kind = 'buoyancy', position = {0, -0.95, 7}, size = {Vehicles.half * 2, 1.3, 10}, linearDrag = 0.5, angularDrag = 0.05, waves = {{direction = {1, 0.2}, wavelength = 6, amplitude = 0.04, steepness = 0.2}}})
    local body = self.world:addBody({shape = hull, position = spec.start, rotation = Vehicles.facing})
    self.boat = self.world:addBoat({body = body, water = self.pond, thrustPoint = spec.thrustPoint, maxThrust = spec.maxThrust})
    local model = Models.get('physics-3d/vehicles', 'Motorboat')
    self:show(body, {shape = hull, mesh = model.mesh, materials = Models.materials(model, self:looks().Motorboat)})
    self:showWater(self.pond, {x = -Vehicles.half, z = -5, width = Vehicles.half * 2, depth = 10, columns = 96, rows = 40})
end

-- The materials of the parts of each model of `content/physics-3d/vehicles.glb` in the palette of the stage, by the name of the model, made once. The wheels of every vehicle share theirs.
function Vehicles:looks()
    if self.partMaterials then
        return self.partMaterials
    end
    local glow = self:material('accent', {emissive = 2})
    local rubber, metal, glass = self:material('rubber'), self:material('metal'), self:material('glass')
    self.partMaterials = {
        Car = {paint = self:material('bad'), glass = glass, light = glow, tail = self:material('bad', {emissive = 2}), trim = rubber},
        Motorcycle = {engine = self:material('scenery'), paint = self:material('good'), seat = rubber, metal = metal, light = glow, rider = self:material('body'), helmet = self:material('stone'), glass = glass, boot = rubber},
        Tank = {paint = self:material('resting'), track = rubber, metal = metal},
        Motorboat = {hull = self:material('stone'), deck = self:material('wood'), glass = glass, seat = self:material('body'), motor = rubber},
        Wheel = {tire = rubber, rim = metal, hub = self:material('scenery')},
    }
    return self.partMaterials
end

-- Draws the model named `model` where the node is, with the materials of its parts.
function Vehicles:showNode(node, model, parts)
    local found = Models.get('physics-3d/vehicles', model)
    local entry = self:showPart(function()
        return node.worldPosition, node.worldRotation
    end, {mesh = found.mesh, materials = Models.materials(found, parts)})
    self.nodeParts[#self.nodeParts + 1] = entry
end

-- Picks the vehicle that the person drives, and the others put their brakes on.
function Vehicles:pick(name)
    self.picked = name
    self.clock = 0
    self.heading = 1
    self.turns = 0
    self.strayed = 0
    self.tripChecked = false
    self:setCode(self:codeText())
    self:look({bounds = self:pickedBounds()})
end

-- The point on the ground under the vehicle that the person drives, from the node of a vehicle, which its chassis moves once it built, or from the body of the boat.
function Vehicles:pickedMiddle()
    local ride = self.rides[self.picked]
    local position = ride and ride.node.worldPosition or self.boat.body.position
    return m.vec3(position.x, 0, position.z)
end

-- The box around the vehicle that the person drives, which the camera frames and follows.
function Vehicles:pickedBounds()
    local middle = self:pickedMiddle()
    return m.box3d(middle - Vehicles.around, middle + Vehicles.around)
end

-- The tires and the tracks grip as the friction of the ground lets them, from ice to rubber.
function Vehicles:setGrip(value)
    self.grip = value
    for _, body in ipairs(self.statics) do
        body.friction = value
    end
    self:setCode(self:codeText())
end

-- The chassis of the vehicle of a name, or nil before its component built it.
function Vehicles:chassis(name)
    if name == 'boat' then
        return self.boat.body
    end
    return self.rides[name].drive.body
end

function Vehicles:update(dt)
    Vehicles.super.update(self, dt)
    self.orbit:moveSubject(self:pickedMiddle())
    if input.pressed('reset') then
        self:build()
    end
    self:status(self:describeRide())
    self:checkRoundTrip()
    if self.clock >= Vehicles.checkTime and not self.checked and not self.touched then
        self.checked = true
        for _, choice in ipairs(Vehicles.choices) do
            local body = self:chassis(choice.id)
            local up = body and body.rotation:rotate(m.vec3(0, 1, 0)).y or 0
            local inside = body and math.abs(body.x) < Vehicles.half and math.abs(body.z) < 12 and body.y > -1.6 and body.y < 4
            local name = choice.text:lower()
            local detail = body and string.format('It stands at %.1f m along, %.1f m up and %.1f m across, and its up points %.2f up.', body.x, body.y, body.z, up) or 'It did not build.'
            self:check(choice.id, inside and up > 0.7, string.format('The %s stands upright on its course', name), detail)
        end
    end
end

-- Checks that the vehicle that drives by itself goes to the far end and back to the near end, turning back at each where it stands still, which the automatic run waits for, and settles once it did.
function Vehicles:checkRoundTrip()
    if self.touched or not self.autopilot or self.tripChecked then
        return
    end
    local check = string.format('The %s drives to the far end and back by itself', self.picked)
    if self.strayed > Vehicles.lane then
        self.tripChecked = true
        self:check('roundTrip', false, check, string.format('It strayed %.1f m across the course from the line it starts on, more than %.1f m.', self.strayed, Vehicles.lane))
        return
    end
    if self.turns < 2 then
        self:wait('roundTrip', check, string.format('It turned back %d of 2 times.', self.turns))
        return
    end
    self.tripChecked = true
    self:check('roundTrip', true, check, string.format('It stood still and turned back at both ends in %.1f s, within %.1f m of its line.', self.clock, self.strayed))
end

-- The automatic run waits until the vehicle that drives by itself went to the far end and back.
function Vehicles:hasPendingSteps()
    return self.autopilot and not self.touched and self.turns < 2 and self.strayed <= Vehicles.lane
end

-- The line of the status: the speed of the vehicle that the person drives, with the revolutions and the gear of its engine.
function Vehicles:describeRide()
    local body = self:chassis(self.picked)
    if not body then
        return 'The vehicle builds from its nodes.'
    end
    local speed = body.linearVelocity:length() * 3.6
    if self.picked == 'boat' then
        return string.format('Boat %.0f km/h.', speed)
    end
    local drive = self.rides[self.picked].drive
    return string.format('%s %.0f RPM, gear %d, %.0f km/h.', self.picked:sub(1, 1):upper() .. self.picked:sub(2), drive.rpm, drive.gear, speed)
end

-- The throttle, the steering and the brake: the input, or without input a drive at a calm speed toward the far end, the end of the deck for the vehicles on land and the far wall for the boat, that slows down to stand still short of it and then drives back to the near wall the same way. The boat, which has no brake, slows with its propeller turned back.
function Vehicles:driving()
    local x, y = input.vector('drive')
    local steered = x ~= 0 or y ~= 0
    self.touched = self.touched or steered
    if steered or not self.autopilot then
        return -y, x, input.down('brake') and 1 or 0
    end
    local body = self:chassis(self.picked)
    if not body then
        return 0, 0, 0
    end
    local speed = self.heading * body.linearVelocity.x
    local left = self.heading * (self:stopAt(self.heading) - body.x)
    self.strayed = math.max(self.strayed, math.abs(body.z - self:lineZ()))
    if left <= 0 and math.abs(speed) < Vehicles.still then
        self.heading = -self.heading
        self.turns = self.turns + 1
        return 0, 0, 1
    end
    local sailing = self.picked == 'boat'
    local grip = sailing and 1 or self.grip
    local wanted = math.sqrt(2 * Vehicles.slowing * grip * math.max(left, 0))
    if speed < math.min(wanted, Vehicles.cruise) then
        return self.heading, sailing and self:rudder(body, self.heading) or 0, 0
    end
    if speed <= wanted then
        return 0, 0, 0
    end
    if sailing then
        return -self.heading, self:rudder(body, -self.heading), 0
    end
    return 0, 0, 1
end

-- The rudder that turns the boat back to the line it starts on under a throttle. The boat drives forward and back with its bow toward the far end, so it points its bow toward the line while it heads to the far end and away from it while it heads back, and the propeller turns the bow toward the side of the rudder while it pushes forward and away from it while it pushes back.
function Vehicles:rudder(body, throttle)
    local keep = Vehicles.keepLine
    local bow = body.rotation:rotate(m.vec3(0, 0, -1))
    local yaw = math.atan(bow.z, bow.x)
    local toward = math.max(-keep.maxAngle, math.min(keep.maxAngle, (self:lineZ() - body.z) * keep.angle))
    local wanted = self.heading * toward
    local turn = (wanted - yaw) * keep.heading + body.angularVelocity.y * keep.turning
    local push = throttle < 0 and -1 or 1
    return math.max(-1, math.min(1, push * turn))
end

-- The line across the course that the vehicle that the person drives starts on, which it keeps while it drives by itself.
function Vehicles:lineZ()
    return self.picked == 'boat' and Vehicles.boat.start[3] or Vehicles.kinds[self.picked].start[3]
end

-- Where the middle of the vehicle that the person drives stands still on its way along the course in the direction of `heading`, with its ends short of the end of the deck or the wall by the room of a turn.
function Vehicles:stopAt(heading)
    local length = self.picked == 'boat' and Vehicles.boat.size[3] or Vehicles.kinds[self.picked].vehicle.size.z
    local reach = length / 2 + Vehicles.room
    if heading < 0 then
        return -Vehicles.half + reach
    end
    local far = self.picked == 'boat' and Vehicles.half or Vehicles.deck.x + Vehicles.deck.length / 2
    return far - reach
end

-- Drives the tank by its two tracks: it bends its way under the throttle, and turns on the spot without it.
function Vehicles:driveTank(drive, throttle, steer)
    local turn = Vehicles.tankTurn
    local inner = 1 - turn.slower * math.abs(steer)
    if math.abs(throttle) < turn.throttle and steer ~= 0 and drive.body then
        local rate = -drive.body.angularVelocity.y * (steer < 0 and -1 or 1)
        throttle = m.saturate((turn.rate * math.abs(steer) - rate) * turn.gain)
        inner = -1
    end
    drive.forward = throttle
    drive.leftRatio = steer < 0 and inner or 1
    drive.rightRatio = steer > 0 and inner or 1
end

-- The car and the motorcycle steer their front wheels, the tank its tracks and the boat its rudder. The vehicles that the person does not drive keep their brakes on.
function Vehicles:fixedUpdate(step)
    self.clock = self.clock + step
    local throttle, steer, brake = self:driving()
    for name, ride in pairs(self.rides) do
        local drive = ride.drive
        local picked = name == self.picked
        drive.brake = picked and brake or 1
        if name == 'tank' then
            self:driveTank(drive, picked and throttle or 0, picked and steer or 0)
        else
            drive.forward = picked and throttle or 0
            drive.right = picked and steer or 0
        end
    end
    local sailing = self.picked == 'boat'
    self.boat.forward = sailing and throttle or 0
    self.boat.right = sailing and steer or 0
    self.world:step(step)
end

-- The component moves the nodes of the vehicles after every update, so their models follow the nodes again just before the views draw.
function Vehicles:drawViews()
    for _, entry in ipairs(self.nodeParts) do
        self:syncShown(entry)
    end
    Vehicles.super.drawViews(self)
end

-- The card shows how the vehicle that the person drives is made and driven, with the grip of the ground.
function Vehicles:codeText()
    local steering, grip = "local x, y = input.vector('drive')", string.format('ground.friction = %.2f', self.grip)
    if self.picked == 'boat' then
        return table.concat({
            "local pond = world:addForceField({kind = 'buoyancy', position = {0, -0.95, 7}, size = {28, 1.3, 10}})",
            'local boat = world:addBoat({body = hull, water = pond, thrustPoint = {0, -0.3, 1.9}, maxThrust = 3000})',
            steering,
            'boat.forward, boat.right = -y, x',
        }, '\n')
    end
    local kind = Vehicles.kinds[self.picked]
    local spec = kind.vehicle
    local first = kind.wheels[1]
    local wheel = string.format("wheel:addComponent('vehicleWheel3d', {radius = %g, %s})", kind.wheel.radius, first.track and "track = 'left', trackLateralFriction = 1" or 'maxSteerAngle = ' .. first.steer)
    if self.picked == 'car' then
        local points = {}
        for _, point in ipairs(Vehicles.rearTire) do
            points[#points + 1] = string.format('{%g, %g}', point[1], point[2])
        end
        local tire = string.format('local rearTire = {%s}', table.concat(points, ', '))
        wheel = tire .. '\n' .. string.format("rearWheel:addComponent('vehicleWheel3d', {radius = %g, driven = true, lateralFriction = rearTire})", kind.wheel.radius)
    end
    return table.concat({
        'local tree = nodes3d.tree(scene.world(self))',
        string.format("local chassis = %s:addComponent('vehicle3d', {size = m.vec3(%g, %g, %g), mass = %d, maxTorque = %d%s})", self.picked, spec.size.x, spec.size.y, spec.size.z, spec.mass, spec.maxTorque, spec.lean and ', lean = true' or spec.drive and ", drive = 'tracks'" or ''),
        wheel,
        'local drive = physics3d.vehicle(chassis)',
        steering,
        self.picked == 'tank' and 'drive.forward, drive.leftRatio, drive.rightRatio = -y, x < 0 and 1 + 0.45 * x or 1, x > 0 and 1 - 0.45 * x or 1' or 'drive.forward, drive.right = -y, x',
        grip,
    }, '\n')
end

return Vehicles
