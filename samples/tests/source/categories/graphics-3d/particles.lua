-- Particles and trails: on the plinth of the stage, a fountain of sparks from a nozzle that add their light, a column of smoke that fades softly into the plinth, a comet that leaves a glowing trail facing the camera and a kart whose back wheels leave marks that lie flat on the plinth.
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local particles3d = require('haylen.particles3d')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')

local Particles = haylen.class('Particles', Stage3D)

Particles.softness = {{id = '0.6', text = 'Soft'}, {id = '0', text = 'Hard'}}
Particles.modes = {{id = 'stream', text = 'Stream'}, {id = 'bursts', text = 'Bursts'}}

-- Where the fountain and the smoke rise from, the middle of the loop of the kart, and the box of the scene that the camera frames.
Particles.fountainAt = m.vec3(-1.9, 0.16, 0.2)
Particles.smokeAt = m.vec3(0, 0, -0.4)
Particles.loopAt = m.vec3(2, 0, 0.1)
Particles.wheelRadius = 0.1

-- The places of the wheels of the kart across and along it, in meters from its middle.
Particles.wheelPlaces = {{-0.29, 0.27}, {0.29, 0.27}, {-0.29, -0.27}, {0.29, -0.27}}

Particles.bounds = m.box3d({-2.4, 0, -1.4}, {3.1, 2.3, 1.4})
Particles.yaw = math.rad(-15)
Particles.pitch = math.rad(24)

Particles.code = [[
local sparks = particles3d.newEmitter({rate = 160, shape = 'cone', angle = 0.3,
    speed = {4, 6}, gravity = m.vec3(0, -9.81, 0), lifetime = {0.9, 1.4}})
sparks:update(dt)
sparks:writeTo(fountain, eye.position)
local trail = particles3d.newTrail({lifetime = 1.2, startWidth = 0.4})
trail:update(dt, comet.position)]]

function Particles:enter()
    self.time = 0
    self:look({bounds = Particles.bounds, yaw = Particles.yaw, pitch = Particles.pitch})
    self:ground()
    self.world = self:renderWorld()
    Stage3D.changePost(self:eye(), {effects = {'bloom'}})
    self:sparks()
    self:smoke()
    self:comet()
    self:kart()
    self:legend({{'accent', 'Sparks'}, {'scenery', 'Smoke'}, {'body', 'Comet'}, {'bad', 'Kart'}})
    self:frame({
        hint = 'The sparks brighten what lies behind them and fall back, the smoke meets the plinth without a hard line while soft and cuts into it when hard, the trail of the comet faces the camera as it circles, and the tire marks lie flat and fade behind the kart.',
        controls = {
            ui.formField{label = 'Smoke', ui.stepper{id = 'smoke', items = Particles.softness, selected = '0.6', onChange = function(event) self.puff.softDistance = tonumber(event.value) end}},
            ui.formField{label = 'Sparks', ui.stepper{id = 'sparks', items = Particles.modes, selected = 'stream', onChange = function(event) self:fire(event.value) end}},
        },
    })
end

-- A fountain of sparks from a nozzle on the left, whose light adds to what lies behind it.
function Particles:sparks()
    local nozzle = graphics3d.primitives.cylinder({topRadius = 0.07, bottomRadius = 0.16, height = Particles.fountainAt.y, radialSegments = 32})
    self.world:add({mesh = graphics3d.newMesh(nozzle), materials = {self:material('metal')}, transform = m.compose(Particles.fountainAt - m.vec3(0, Particles.fountainAt.y / 2, 0))})
    self.spray = particles3d.newEmitter({maxParticles = 2000, rate = 160, shape = 'cone', angle = 0.3, radius = 0.05, speed = {4, 6}, gravity = m.vec3(0, -9.81, 0), lifetime = {0.9, 1.4}, startSize = {0.1, 0.16}, endSize = 0.03, startColor = {r = 1, g = 0.8, b = 0.4, a = 1}, endColor = {r = 1, g = 0.3, b = 0.05, a = 0}}, 1)
    self.spray.position = Particles.fountainAt
    local glow = graphics3d.newMaterial({shader = graphics3d.surfaceShader('particle'), alphaMode = 'blend'})
    glow:set('particle_color', {12, 12, 12, 1})
    glow:set('particle_texture', Particles.blob(32, 0))
    glow:set('particle_settings', {1, 0, 0, 0})
    self.fountain = self.world:add({mesh = particles3d.newQuadMesh(), materials = {glow}})
end

-- A white texture of the size whose alpha fades from its middle to a round edge, broken into billows by noise of the strength from 0 to 1.
function Particles.blob(size, billows)
    local noise = m.noise2d(7)
    local bytes = {}
    for y = 0, size - 1 do
        for x = 0, size - 1 do
            local u, v = (x + 0.5) / size * 2 - 1, (y + 0.5) / size * 2 - 1
            local fade = math.max(0, 1 - (u * u + v * v))
            local billow = 1 - billows * (0.5 - 0.5 * noise:fractal(x / size * 4, y / size * 4, 3, 2, 0.5))
            bytes[#bytes + 1] = string.char(255, 255, 255, math.floor(255 * fade * fade * billow + 0.5))
        end
    end
    return graphics.newTexture(size, size, {pixels = table.concat(bytes), filter = 'linear'})
end

-- Switches the fountain between a steady stream and bursts of sparks every half second.
function Particles:fire(mode)
    if mode == 'bursts' then
        self.spray:setOptions({rate = 0, cycle = 'loop', duration = 0.5, bursts = {{time = 0, count = 80}}})
    else
        self.spray:setOptions({rate = 160, cycle = 'endless', bursts = {}})
    end
    self.spray:restart()
end

-- A column of smoke in the middle that rises, grows and fades, and fades softly where it meets the ground.
function Particles:smoke()
    self.fumes = particles3d.newEmitter({maxParticles = 300, rate = 12, shape = 'sphere', radius = 0.3, speed = {0.2, 0.5}, lifetime = {3, 5}, gravity = m.vec3(0, 0.4, 0), drag = 0.4, startSize = {0.6, 0.9}, endSize = {1.8, 2.4}, spin = {-0.4, 0.4}, startColor = {r = 0.55, g = 0.55, b = 0.58, a = 0.5}, endColor = {r = 0.4, g = 0.4, b = 0.42, a = 0}}, 2)
    self.fumes.position = Particles.smokeAt
    self.puff = graphics3d.newMaterial({shader = graphics3d.surfaceShader('particle'), alphaMode = 'blend', softDistance = 0.6})
    self.puff:set('particle_color', {2.6, 2.6, 2.6, 1})
    self.puff:set('particle_texture', Particles.blob(64, 0.6))
    self.cloud = self.world:add({mesh = particles3d.newQuadMesh(), materials = {self.puff}})
end

-- A glowing ball that circles over the scene with a trail that faces the camera.
function Particles:comet()
    self.tail = particles3d.newTrail({maxPoints = 64, lifetime = 1.2, minDistance = 0.05, startWidth = 0.4, endWidth = 0, startColor = {r = 0.5, g = 0.8, b = 1, a = 1}, endColor = {r = 0.2, g = 0.3, b = 1, a = 0}})
    local streak = graphics3d.newMaterial({shader = graphics3d.surfaceShader('trail'), alphaMode = 'blend', doubleSided = true})
    streak:set('trail_color', {9, 9, 9, 1})
    streak:set('trail_settings', {1, 0, 1, 0})
    self.world:add({mesh = self.tail.mesh, materials = {streak}})
    local head = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 0.16}))
    self.ball = self.world:add({mesh = head, materials = {self:material('body', {emissive = 12})}})
end

-- A kart on the right that drives in a loop, a body on four wheels, whose two back wheels leave marks across the up direction.
function Particles:kart()
    local primitives = graphics3d.primitives
    local body = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(0.5, 0.16, 0.8), radius = 0.05, segments = 3}))
    local seat = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(0.3, 0.2, 0.22), radius = 0.05, segments = 3}))
    local wheel = graphics3d.newMesh(primitives.cylinder({topRadius = Particles.wheelRadius, bottomRadius = Particles.wheelRadius, height = 0.08, radialSegments = 24}))
    self.body = self.world:add({mesh = body, materials = {self:material('bad')}})
    self.seat = self.world:add({mesh = seat, materials = {self:material('rubber')}})
    self.wheels = {}
    for index = 1, 4 do
        self.wheels[index] = self.world:add({mesh = wheel, materials = {self:material('rubber')}})
    end
    local rubber = graphics3d.newMaterial({shader = graphics3d.surfaceShader('trail'), alphaMode = 'blend', doubleSided = true})
    rubber:set('trail_color', {0.02, 0.02, 0.02, 0.95})
    rubber:set('trail_settings', {0, 0, 1, 0})
    self.marks = {}
    for side = 1, 2 do
        local mark = particles3d.newTrail({maxPoints = 128, lifetime = 4, minDistance = 0.08, startWidth = 0.1, endWidth = 0.1, startColor = {r = 1, g = 1, b = 1, a = 1}, endColor = {r = 1, g = 1, b = 1, a = 0}, facing = 'aligned', alignment = m.vec3(0, 1, 0)})
        self.world:add({mesh = mark.mesh, materials = {rubber}})
        self.marks[side] = mark
    end
end

function Particles:update(dt)
    Particles.super.update(self, dt)
    self.time = self.time + dt
    local eye = self:eye().position
    self.spray:update(dt)
    self.spray:writeTo(self.fountain, eye)
    self.fumes:update(dt)
    self.fumes:writeTo(self.cloud, eye)
    local comet = m.vec3(math.cos(self.time * 1.5) * 1.6, 2 + math.sin(self.time * 3) * 0.25, math.sin(self.time * 1.5) * 1.1)
    self.ball.transform = m.compose(comet)
    self.tail:update(dt, comet)
    self:driveKart(dt)
    self:status(string.format('Sparks %d, smoke %d, trail points %d', self.spray.count, self.fumes.count, self.tail.pointCount))
end

-- Drives the kart around its loop, turns it along its path and leaves the marks of its back wheels.
function Particles:driveKart(dt)
    local angle = self.time * 0.8
    local loop = Particles.loopAt
    local center = m.vec3(loop.x + math.cos(angle) * 0.9, 0, loop.z + math.sin(angle) * 1.1)
    local heading = m.vec3(-math.sin(angle) * 0.9, 0, math.cos(angle) * 1.1):normalized()
    local turn = m.fromAxisAngle(m.up(), math.atan(heading.x, heading.z))
    local placement = m.compose(center, turn)
    local radius = Particles.wheelRadius
    self.body.transform = placement * m.compose({0, radius + 0.1, 0})
    self.seat.transform = placement * m.compose({0, radius + 0.28, -0.12})
    local axle = m.fromAxisAngle(m.forward(), math.pi / 2)
    for index, place in ipairs(Particles.wheelPlaces) do
        self.wheels[index].transform = placement * m.compose({place[1], radius, place[2]}, axle)
    end
    for side = 1, 2 do
        local place = Particles.wheelPlaces[side + 2]
        local wheel = placement:apply(m.vec3(place[1], 0.01, place[2]))
        self.marks[side]:update(dt, wheel)
    end
end

return Particles
