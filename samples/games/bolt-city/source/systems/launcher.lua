-- The launcher of the mechanic: quick bolts that hit at once, charged bolts that fly and burst, and the marks, the light and the noise that they leave.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')

local Textures = require('world.textures')
local config = require('config')
local sound = require('systems.sound')

local Launcher = haylen.class('Launcher')

-- The seconds for which the trace of a quick bolt, which grows thin as it ends, and the light of a shot last.
Launcher.traceTime = 0.16
Launcher.flashTime = 0.09

-- The trace of a quick bolt, one meter long from its start on the muzzle to its end, thin at both: the share of its length and the radius at each point.
Launcher.beam = {m.vec2(0, 0), m.vec2(0.035, 0.12), m.vec2(0.04, 0.3), m.vec2(0.03, 0.8), m.vec2(0, 1)}

-- The light of a shot on what stands around the muzzle: a short accent by day and a strong flash by night. A charged bolt shines more by a factor.
Launcher.shine = {day = {intensity = 5, range = 3}, night = {intensity = 18, range = 9}, charged = 2.3}

-- The most marks that stay on the walls and the ground.
Launcher.marks = 40

-- The seconds after which a charged bolt that hit nothing bursts.
Launcher.flight = 3

-- What a bolt hits.
Launcher.targets = {'world', 'props', 'cars', 'robots', 'people'}

function Launcher:init(city)
    self.city = city
    self.energy = config.launcher.energy
    self.wait = 0
    self.cool = 0
    self.held = 0
    self.traces = {}
    self.flights = {}
    self.decals = {}
    self.scorch = Textures.scorch()
    self.flash = city.world:addLight({type = 'point', color = '#7FF6E8', intensity = 0, range = Launcher.shine.night.range})

    local glow = graphics3d.newMaterial({model = 'unlit', baseColor = {r = 1.2, g = 5, b = 4.6, a = 1}})
    self.beam = {mesh = graphics3d.newMesh(graphics3d.primitives.lathe(Launcher.beam, {segments = 12})), materials = {glow}}
    self.orb = {mesh = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 0.16})), materials = {glow}}
    self.shape = physics3d.newSphere(0.16, {density = 2000})
    -- One hidden instance of each lets the city prepare them before it shows, so the first shot shows its trace.
    for _, look in ipairs({self.beam, self.orb}) do
        city.world:add({mesh = look.mesh, materials = look.materials, castsShadows = false, visible = false})
    end
end

function Launcher:restart()
    self.energy = config.launcher.energy
    self.held = 0
    for _, flight in ipairs(self.flights) do
        self:removeFlight(flight)
    end
    self.flights = {}
    for _, decal in ipairs(self.decals) do
        self.city.world:removeDecal(decal)
    end
    self.decals = {}
end

-- The share of the charge of the next bolt, from 0 to 1.
function Launcher:charge()
    return m.saturate(self.held / config.launcher.charge)
end

function Launcher:isCharged()
    return self.held >= config.launcher.charge and self.energy >= config.launcher.chargeCost
end

-- Takes the trigger of this frame. A press shoots a quick bolt at once, and one that holds on charges the big one, which leaves with the release.
function Launcher:pull(dt, pressed, down, muzzle, direction)
    if pressed and self.cool <= 0 and self.energy >= 1 then
        self:shoot(muzzle, direction)
    end
    if down then
        self.held = self.held + dt
        return
    end
    if self:isCharged() then
        self:launch(muzzle, direction)
    end
    self.held = 0
end

function Launcher:spend(cost)
    self.energy = self.energy - cost
    self.wait = config.launcher.wait
    self.cool = config.launcher.interval
end

-- Lets go of a charge, such as while the mechanic falls or sits in a car.
function Launcher:release()
    self.held = 0
end

function Launcher:shoot(muzzle, direction)
    self:spend(1)
    local reach = config.launcher.range
    local city = self.city
    local hit = city.physics:raycast(m.ray3d(muzzle, direction, reach), {mask = Launcher.targets})
    local finish = hit and hit.point or muzzle + direction * reach
    self:trace(muzzle, finish)
    self:light(muzzle, 1)
    sound.play('shot', muzzle)
    city:noise(muzzle, config.launcher.noise)
    if hit then
        self:strike(hit, direction)
    end
end

-- What a quick bolt does to what it hits.
function Launcher:strike(hit, direction)
    local city = self.city
    local data = hit.body.data
    city.effects:sparks(hit.point)
    if data and data.robot then
        data.robot:hurt(config.launcher.damage, direction)
        return
    end
    if data and data.person then
        data.person:startle(hit.point)
        return
    end
    if data and data.runaway then
        data.runaway:hurt(1)
        return
    end
    sound.play('ricochet', hit.point)
    if hit.body.type == 'dynamic' then
        hit.body:applyImpulse(direction * math.min(hit.body.mass * 2.5, 160), hit.point)
    elseif hit.body.type == 'static' then
        self:mark(hit.point, hit.normal, 0.34)
    end
end

function Launcher:trace(from, to)
    if from:distance(to) < 0.2 then
        return
    end
    local instance = self.city.world:add({mesh = self.beam.mesh, materials = self.beam.materials, castsShadows = false})
    self.traces[#self.traces + 1] = {instance = instance, finish = to, left = Launcher.traceTime}
end

-- Draws every trace from the muzzle, which moves with the hand of the mechanic, to where its bolt hit.
function Launcher:showTraces(muzzle)
    for _, trace in ipairs(self.traces) do
        local along = trace.finish - muzzle
        local length = math.max(along:length(), 0.01)
        local thick = trace.left / Launcher.traceTime
        trace.instance.transform = m.compose(muzzle, m.rotationBetween(m.up(), along / length), {thick, length, thick})
    end
end

-- Lights what stands around the muzzle for a moment, stronger and farther the darker the city is.
function Launcher:light(place, strength)
    local day, night = Launcher.shine.day, Launcher.shine.night
    local darkness = self.city.clock:darkness()
    self.brightness = strength * m.lerp(day.intensity, night.intensity, darkness)
    self.flash.position = place
    self.flash.range = m.lerp(day.range, night.range, darkness)
    self.flash.intensity = self.brightness
end

-- Burns a mark into a surface and takes the oldest one away when there are too many.
function Launcher:mark(point, normal, size)
    local world = self.city.world
    if #self.decals >= Launcher.marks then
        world:removeDecal(table.remove(self.decals, 1))
    end
    self.decals[#self.decals + 1] = world:addDecal({
        position = point,
        rotation = m.rotationBetween(m.vec3(0, 0, 1), normal) * m.fromAxisAngle(m.vec3(0, 0, 1), math.random() * 6),
        size = m.vec3(size, size, 0.4),
        baseColorTexture = self.scorch,
        roughness = 0.95,
        maxDistance = 45,
        fadeDistance = 8,
    })
end

-- Sends a charged bolt on its way, which bursts at the first thing it touches.
function Launcher:launch(muzzle, direction)
    self:spend(config.launcher.chargeCost)
    local city = self.city
    local body = city.physics:addBody({
        shape = self.shape,
        position = muzzle + direction * 0.3,
        linearVelocity = direction * config.launcher.chargeSpeed,
        motionQuality = 'linearCast',
        gravityScale = 0.35,
        category = 'bolts',
        mask = Launcher.targets,
    })
    local flight = {body = body, age = 0, instance = city.world:add({mesh = self.orb.mesh, materials = self.orb.materials, castsShadows = false})}
    body.data = {flight = flight}
    self.flights[#self.flights + 1] = flight
    self:light(muzzle, Launcher.shine.charged)
    sound.play('launch', muzzle)
    city:noise(muzzle, config.launcher.noise)
end

-- Notes that a charged bolt touched something. It bursts in the next frame, outside of the step of the physics.
function Launcher.touch(first, second)
    for _, body in ipairs({first, second}) do
        local flight = body.data and body.data.flight
        if flight then
            flight.touched = true
        end
    end
end

function Launcher:removeFlight(flight)
    self.city.world:remove(flight.instance)
    flight.body:destroy()
end

function Launcher:updateFlights(dt)
    for index = #self.flights, 1, -1 do
        local flight = self.flights[index]
        flight.age = flight.age + dt
        local place = flight.body:renderTransform()
        flight.instance.transform = m.compose(place)
        self.city.effects:trail(place, dt, flight)
        if flight.touched or flight.age > Launcher.flight then
            table.remove(self.flights, index)
            self:removeFlight(flight)
            self.city:burst(place)
        end
    end
end

function Launcher:update(dt)
    self.cool = math.max(0, self.cool - dt)
    self.wait = math.max(0, self.wait - dt)
    if self.wait <= 0 then
        self.energy = math.min(config.launcher.energy, self.energy + config.launcher.refill * dt)
    end
    for index = #self.traces, 1, -1 do
        local trace = self.traces[index]
        trace.left = trace.left - dt
        if trace.left <= 0 then
            self.city.world:remove(trace.instance)
            table.remove(self.traces, index)
        end
    end
    self.flash.intensity = math.max(0, self.flash.intensity - (self.brightness or 0) * dt / Launcher.flashTime)
    self:updateFlights(dt)
end

return Launcher
