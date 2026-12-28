-- A car that the mechanic drives: a chassis on four sprung wheels of the physics, with its model, its lights, its engine and the seat of its driver.
local assets = require('haylen.assets')
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')

local config = require('config')
local sound = require('systems.sound')

local Car = haylen.class('Car')

-- The length of a suspension at rest, and how far it moves around that.
Car.restLength = 0.3
Car.leastLength = 0.12
Car.mostLength = 0.4

-- The speed in meters per second at which a tire slides over the ground from which it smokes, and the one at which it squeals the loudest.
Car.slide = {smoke = 3.6, loud = 9}

-- The change of speed in meters per second within a frame that dents the mood of the driver and shakes the picture.
Car.bump = 3

function Car:init(city, kind, place)
    self.city = city
    self.kind = kind
    self.home = place
    self.values = config.cars[kind]
    self.node = assets.load(self.values.model):instantiate(city.tree, {name = kind})
    self.wheels = {}
    local chassis = self.node:children()[1]
    for index = 1, 4 do
        local node = chassis:find('wheel' .. index)
        self.wheels[index] = {node = node, rest = node.position, spin = 0, stream = {}}
    end
    self:buildVehicle()
    self.beam = city.world:addLight({type = 'spot', color = '#FFE8BE', intensity = 0, range = 34, innerConeAngle = 0.24, outerConeAngle = 0.52, castsShadows = false})
    self:moveHome()
end

function Car:buildVehicle()
    local values = self.values
    local width, height, length = table.unpack(values.size)
    local wheels = {}
    for index, wheel in ipairs(self.wheels) do
        wheels[index] = {
            position = wheel.rest + m.vec3(0, Car.restLength, 0),
            radius = wheel.rest.y,
            width = 0.24,
            maxSteerAngle = index <= 2 and values.steer or 0,
            suspensionMinLength = Car.leastLength,
            suspensionMaxLength = Car.mostLength,
            suspensionFrequency = 1.6,
            suspensionDamping = 0.55,
            maxBrakeTorque = index <= 2 and values.brake.front or values.brake.rear,
            maxHandBrakeTorque = index > 2 and 5000 or 0,
        }
    end
    self.vehicle = self.city.physics:addWheeledVehicle({
        shape = physics3d.newCompound({{shape = physics3d.newBox({width, height, length}, {convexRadius = 0.05}), position = {0, values.lift, 0}}}),
        mass = values.mass,
        centerOfMass = {0, 0.42, 0},
        category = 'cars',
        mask = {'world', 'props', 'cars', 'robots', 'people', 'player', 'bolts'},
        maxPitchRollAngle = math.rad(62),
        wheels = wheels,
        engine = {maxTorque = values.torque},
        differentials = {{leftWheel = 1, rightWheel = 2, engineTorqueRatio = 0.4}, {leftWheel = 3, rightWheel = 4, engineTorqueRatio = 0.6}},
        antiRollBars = {{leftWheel = 1, rightWheel = 2}, {leftWheel = 3, rightWheel = 4}},
        steeringSpeed = 1.9,
        highSpeedLock = 0.26,
        highSpeed = 24,
    })
    self.body = self.vehicle.body
    self.body.data = {car = self}
end

-- Puts the car back where the map parks it.
function Car:moveHome()
    self:moveTo(m.vec3(self.home.x, 0.15, self.home.z), m.fromAxisAngle(m.up(), self.home.angle or 0))
end

function Car:moveTo(position, rotation)
    self.body:setTransform(position, rotation)
    self.body.linearVelocity = m.vec3(0, 0, 0)
    self.body.angularVelocity = m.vec3(0, 0, 0)
    self:steer(0, 0, 0, true)
    self.speed = 0
    self.lastVelocity = m.vec3(0, 0, 0)
    self:place()
end

-- Takes the car out of the physics where it is, or brings it back.
function Car:rest(rests)
    if self.body.enabled == rests then
        self.body.enabled = not rests
    end
end

-- The place and the turn of a car for a saved game, and back.
function Car:save()
    local position, rotation = self.body.position, self.body.rotation
    return {position = {position.x, position.y, position.z}, rotation = {rotation.x, rotation.y, rotation.z, rotation.w}}
end

function Car:load(saved)
    self:moveTo(m.vec3(table.unpack(saved.position)), m.quat(table.unpack(saved.rotation)))
end

function Car:forward()
    return self.rotation:rotate(m.vec3(0, 0, -1))
end

-- Gives the car to a driver, or takes it back and leaves the hand brake on.
function Car:setDriven(driven)
    self.driven = driven
    if driven then
        self.hum = sound.loop('loops/engine.ogg', {bus = 'sfx', volume = 0.4, position = self.position, reach = 5})
        self.squeal = sound.loop('loops/skid.ogg', {bus = 'sfx', volume = 0, position = self.position, reach = 5})
    else
        self:steer(0, 0, 0, true)
        self:hush()
    end
end

function Car:hush()
    if self.hum then
        sound.stop(self.hum)
        sound.stop(self.squeal)
        self.hum, self.squeal = nil, nil
    end
end

-- Takes the gas and the brake, each from 0 to 1, the steering from -1 on the left to 1 and the hand brake. The brake turns into the reverse gear once the car stands.
function Car:steer(gas, brake, steering, handBrake)
    local vehicle = self.vehicle
    local ahead = self.body.linearVelocity:dot(self.body.rotation:rotate(m.vec3(0, 0, -1)))
    local forward, stop = gas - brake, 0
    if forward > 0 and ahead < -1 or forward < 0 and ahead > 1 then
        forward, stop = 0, math.abs(forward)
    end
    vehicle.forward = forward
    vehicle.brake = stop
    vehicle.right = steering
    vehicle.handBrake = handBrake and 1 or 0
    if gas > 0 or brake > 0 then
        self.body.awake = true
    end
end

-- Turns the car back onto its wheels where it lies.
function Car:isStuck()
    return self.speed < 1 and self.body.rotation:rotate(m.up()).y < 0.5
end

function Car:upright()
    local forward = self:forward()
    self:moveTo(self.body.position + m.vec3(0, 0.6, 0), m.fromAxisAngle(m.up(), math.atan(-forward.x, -forward.z)))
end

-- Where the hips of the driver go, and how they turn. Characters look along positive `z`, and cars drive along negative `z`.
function Car:seat()
    local seat = self.values.seat
    return self.position + self.rotation:rotate(m.vec3(seat[1], seat[2] - 0.5, seat[3])), self.rotation * m.fromAxisAngle(m.up(), math.pi)
end

-- The place on the street beside a door, or `nil` when a wall stands there.
function Car:doorPlace()
    for _, side in ipairs({-1, 1}) do
        local out = self.rotation:rotate(m.vec3(side, 0, 0))
        local from = self.position + self.rotation:rotate(m.vec3(0, 1, self.values.seat[3]))
        local reach = self.values.size[1] / 2 + 0.75
        local blocked = self.city.physics:raycast(m.ray3d(from, out, reach + 0.3), {mask = {'world', 'props', 'cars'}, ignore = self.body})
        local ground = not blocked and self.city.physics:raycast(m.ray3d(from + out * reach, m.vec3(0, -1, 0), 3), {mask = {'world', 'props'}})
        if ground then
            return ground.point + m.vec3(0, 0.05, 0)
        end
    end
    return self.position + m.vec3(0, self.values.lift + self.values.size[2] / 2 + 0.1, 0)
end

function Car:distanceTo(point)
    local place = self.rotation:inverse():rotate(point - self.position)
    local beyondX = math.max(0, math.abs(place.x) - self.values.size[1] / 2)
    local beyondZ = math.max(0, math.abs(place.z) - self.values.size[3] / 2)
    return math.sqrt(beyondX * beyondX + beyondZ * beyondZ)
end

-- Draws the car between two steps of the physics, with its wheels where the springs hold them.
function Car:place()
    self.position, self.rotation = self.body:renderTransform()
    self.node.position = self.position
    self.node.rotation = self.rotation
end

function Car:update(dt, darkness)
    self:place()
    local velocity = self.body.linearVelocity
    self.speed = velocity:length()
    self.ahead = velocity:dot(self:forward())
    self:turnWheels(dt)
    self:feelBump(velocity)
    self:shine(darkness)
    if self.hum then
        self:hear(dt)
    end
end

function Car:turnWheels(dt)
    self.sliding = 0
    for index, wheel in ipairs(self.wheels) do
        local state = self.vehicle:wheel(index)
        wheel.spin = (wheel.spin + state.angularVelocity * dt) % (2 * math.pi)
        wheel.node.position = wheel.rest + m.vec3(0, Car.restLength - state.suspensionLength, 0)
        wheel.node.rotation = m.fromAxisAngle(m.up(), state.steerAngle) * m.fromAxisAngle(m.vec3(1, 0, 0), -wheel.spin)
        local sliding = self:slideOf(wheel, state)
        self.sliding = math.max(self.sliding, sliding)
        if sliding > Car.slide.smoke then
            self.city.effects:skid(state.contactPoint, dt, wheel.stream)
        end
    end
end

-- The meters per second at which a tire slides over the ground. The push of the engine within one step shows either in the slip along the tire or in the speed that the wheel keeps after it, while a tire that lost its grip shows in both.
function Car:slideOf(wheel, state)
    if not state.contact then
        return 0
    end
    local body = self.body
    local velocity = body.linearVelocity + body.angularVelocity:cross(state.contactPoint - body.position)
    local turn = body.rotation * m.fromAxisAngle(m.up(), state.steerAngle)
    local along, across = velocity:dot(turn:rotate(m.forward())), velocity:dot(turn:rotate(m.right()))
    local kept = math.abs(state.angularVelocity * wheel.rest.y - along)
    return math.max(math.min(kept, math.abs(state.longitudinalSlip * along)), math.abs(across))
end

-- Notes a sudden stop, such as against a wall.
function Car:feelBump(velocity)
    local change = (velocity - self.lastVelocity):length()
    self.lastVelocity = velocity
    if change > Car.bump then
        local strength = m.saturate(change / 12)
        sound.play('bump', self.position, strength)
        if self.driven then
            self.city.view:knock(strength * 0.6)
        end
    end
end

function Car:shine(darkness)
    self.beam.intensity = self.driven and darkness * 900 or 0
    self.beam.position = self.position + self.rotation:rotate(m.vec3(0, 0.7, -self.values.size[3] / 2))
    self.beam.direction = self.rotation:rotate(m.vec3(0, -0.12, -1))
end

function Car:hear(dt)
    self.hum.position = self.position
    self.squeal.position = self.position
    local turn = m.saturate((self.vehicle.rpm - 1000) / 5000)
    self.hum.pitch = m.lerp(self.hum.pitch, 0.7 + turn * 1.1, m.dampFactor(10, dt))
    self.hum.volume = 0.28 + turn * 0.3
    self.squeal.volume = m.lerp(self.squeal.volume, m.smoothstep(Car.slide.smoke, Car.slide.loud, self.sliding) * 0.6, m.dampFactor(14, dt))
end

function Car:honk()
    sound.play('horn', self.position)
end

return Car
