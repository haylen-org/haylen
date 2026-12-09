-- Particles and trails: a fountain of sparks that add their light, a column of smoke that fades softly into the ground, a comet that leaves a glowing trail facing the camera and a kart whose wheels leave marks that lie flat on the ground.
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local particles3d = require('haylen.particles3d')
local ui = require('haylen.ui')

local Test = require('harness.test')
local outdoors = require('categories.graphics-3d.outdoors')
local shapes = require('categories.graphics-3d.shapes')

local Particles = haylen.class('Particles', Test)

local kSoftness = {{id = '0.6', text = 'Soft'}, {id = '0', text = 'Hard'}}
local kSparks = {{id = 'stream', text = 'Stream'}, {id = 'bursts', text = 'Bursts'}}

local kCode = [[
local sparks = particles3d.newEmitter({rate = 120, shape = 'cone', angle = 0.25,
    speed = {3, 5}, gravity = m.vec3(0, -9.81, 0), lifetime = {0.8, 1.4}})
sparks:update(dt)
sparks:writeTo(fountain, eye.position)
local trail = particles3d.newTrail({lifetime = 1.2, startWidth = 0.25})
trail:update(dt, comet.position)]]

function Particles:enter()
    self.time = 0
    self.world = graphics3d.newRenderWorld()
    local ground = graphics3d.newMaterial({baseColor = {r = 0.32, g = 0.3, b = 0.28, a = 1}, roughness = 0.9})
    self.world:add({mesh = shapes.floor(12), materials = {ground}})
    self.world:addLight({type = 'hemisphere', color = {r = 0.35, g = 0.4, b = 0.5, a = 1}, groundColor = {r = 0.2, g = 0.18, b = 0.16, a = 1}, intensity = 0.7})
    self.world:addLight({type = 'directional', color = {r = 1, g = 0.95, b = 0.9, a = 1}, intensity = 2, direction = m.vec3(-0.5, -1, -0.6), castsShadows = true})
    self:sparks()
    self:smoke()
    self:comet()
    self:kart()
    self.eye = graphics3d.newCamera({position = m.vec3(0, 3, 7), clearColor = Test.stageColor, postEffects = {'bloom'}})
    self.eye:lookAt(m.vec3(0, 1, 0))
    self:frame({
        hint = 'The sparks brighten what lies behind them and fall back, the smoke meets the ground without a hard line while soft and cuts into it when hard, the trail of the comet faces the camera as it circles, and the tire marks lie flat and fade behind the kart.',
        code = kCode,
        controls = {
            ui.formField{label = 'Smoke', ui.stepper{id = 'smoke', items = kSoftness, selected = '0.6', onChange = function(event) self.puff.softDistance = tonumber(event.value) end}},
            ui.formField{label = 'Sparks', ui.stepper{id = 'sparks', items = kSparks, selected = 'stream', onChange = function(event) self:fire(event.value) end}},
        },
        focus = 'smoke',
    })
end

-- A fountain of sparks on the left, whose light adds to what lies behind it.
function Particles:sparks()
    self.spray = particles3d.newEmitter({maxParticles = 2000, rate = 120, shape = 'cone', angle = 0.25, radius = 0.05, speed = {3, 5}, gravity = m.vec3(0, -9.81, 0), lifetime = {0.8, 1.4}, startSize = {0.04, 0.08}, endSize = 0.01, startColor = {r = 1, g = 0.8, b = 0.4, a = 1}, endColor = {r = 1, g = 0.3, b = 0.05, a = 0}}, 1)
    self.spray.position = m.vec3(-2.5, 0, 0)
    self.spray.rotation = m.fromAxisAngle(m.vec3(1, 0, 0), -math.pi / 2)
    local glow = graphics3d.newMaterial({shader = graphics3d.getShader('particle'), alphaMode = 'blend'})
    glow:set('particle_color', {4, 4, 4, 1})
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
        self.spray:setOptions({rate = 0, bursts = {{time = 0, count = 80, cycles = 10, interval = 0.5}}})
    else
        self.spray:setOptions({rate = 120, bursts = {}})
    end
    self.spray:restart()
end

-- A column of smoke in the middle that rises, grows and fades, and fades softly where it meets the ground.
function Particles:smoke()
    self.fumes = particles3d.newEmitter({maxParticles = 300, rate = 12, shape = 'sphere', radius = 0.3, speed = {0.2, 0.5}, lifetime = {3, 5}, gravity = m.vec3(0, 0.4, 0), drag = 0.4, startSize = {0.6, 0.9}, endSize = {1.8, 2.4}, spin = {-0.4, 0.4}, startColor = {r = 0.55, g = 0.55, b = 0.58, a = 0.5}, endColor = {r = 0.4, g = 0.4, b = 0.42, a = 0}}, 2)
    self.puff = graphics3d.newMaterial({shader = graphics3d.getShader('particle'), alphaMode = 'blend', softDistance = 0.6})
    self.puff:set('particle_color', {1, 1, 1, 1})
    self.puff:set('particle_texture', Particles.blob(64, 0.6))
    self.cloud = self.world:add({mesh = particles3d.newQuadMesh(), materials = {self.puff}})
end

-- A glowing ball that circles over the scene with a trail that faces the camera.
function Particles:comet()
    self.tail = particles3d.newTrail({maxPoints = 64, lifetime = 1.2, minDistance = 0.05, startWidth = 0.25, endWidth = 0, startColor = {r = 0.5, g = 0.8, b = 1, a = 1}, endColor = {r = 0.2, g = 0.3, b = 1, a = 0}})
    local streak = graphics3d.newMaterial({shader = graphics3d.getShader('trail'), alphaMode = 'blend', doubleSided = true})
    streak:set('trail_color', {3, 3, 3, 1})
    streak:set('trail_settings', {1, 0, 1, 0})
    self.world:add({mesh = self.tail.mesh, materials = {streak}})
    local light = graphics3d.newMaterial({baseColor = {r = 0.7, g = 0.9, b = 1, a = 1}, emissiveColor = {r = 0.6, g = 0.85, b = 1, a = 1}, emissiveStrength = 4})
    self.ball = self.world:add({mesh = shapes.sphere(0.12), materials = {light}})
end

-- A kart on the right that drives in a loop, whose two back wheels leave marks across the up direction.
function Particles:kart()
    local paint = graphics3d.newMaterial({baseColor = {r = 0.85, g = 0.2, b = 0.15, a = 1}, roughness = 0.4})
    self.body = self.world:add({mesh = shapes.box(0.5), materials = {paint}})
    local rubber = graphics3d.newMaterial({shader = graphics3d.getShader('trail'), alphaMode = 'blend', doubleSided = true})
    rubber:set('trail_color', {0.05, 0.05, 0.05, 0.8})
    rubber:set('trail_settings', {0, 0, 1, 0})
    self.marks = {}
    for side = 1, 2 do
        local mark = particles3d.newTrail({maxPoints = 128, lifetime = 3, minDistance = 0.08, startWidth = 0.1, endWidth = 0.1, startColor = {r = 1, g = 1, b = 1, a = 1}, endColor = {r = 1, g = 1, b = 1, a = 0}, facing = 'aligned', alignment = m.vec3(0, 1, 0)})
        self.world:add({mesh = mark.mesh, materials = {rubber}})
        self.marks[side] = mark
    end
end

function Particles:update(dt)
    Particles.super.update(self, dt)
    self.time = self.time + dt
    self.spray:update(dt)
    self.spray:writeTo(self.fountain, self.eye.position)
    self.fumes:update(dt)
    self.fumes:writeTo(self.cloud, self.eye.position)
    local comet = m.vec3(math.cos(self.time * 1.5) * 2, 2.2 + math.sin(self.time * 3) * 0.3, math.sin(self.time * 1.5) * 1.5)
    self.ball.transform = m.compose(comet)
    self.tail:update(dt, comet)
    local angle = self.time * 0.8
    local center = m.vec3(2.8 + math.cos(angle) * 1.2, 0.15, math.sin(angle) * 1.6)
    local heading = m.vec3(-math.sin(angle) * 1.2, 0, math.cos(angle) * 1.6):normalized()
    local across = m.vec3(heading.z, 0, -heading.x)
    self.body.transform = m.compose(center, m.fromAxisAngle(m.vec3(0, 1, 0), math.atan(heading.x, heading.z)), m.vec3(1, 0.4, 1.6))
    for side = 1, 2 do
        local offset = (side == 1 and -0.22 or 0.22)
        local wheel = m.vec3(center.x + across.x * offset - heading.x * 0.3, 0.01, center.z + across.z * offset - heading.z * 0.3)
        self.marks[side]:update(dt, wheel)
    end
    self:status(string.format('Sparks %d, smoke %d, trail points %d', self.spray.count, self.fumes.count, self.tail.pointCount))
end

function Particles:render()
    outdoors.render(self, self.world, self.eye)
end

return Particles
