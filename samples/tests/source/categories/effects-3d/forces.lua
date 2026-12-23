-- Forces on particles: a nozzle on the plinth that sprays glowing particles up in a cone, which fall under the gravity, drift in the wind, slow with the damping and live as long as the person sets, and a button that fires a burst on top of the stream. The person drags the nozzle across the plinth, and the share of its velocity that each particle takes as it is born throws the spray along. The code card shows the emitter with its values.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local particles3d = require('haylen.particles3d')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local glow = require('categories.effects-3d.glow')

local Forces = haylen.class('Forces', Stage3D)

Forces.yaw = math.rad(-25)
Forces.pitch = math.rad(22)
Forces.bounds = m.box3d({-2.6, 0, -1.6}, {2.6, 3, 1.6})

-- The height of the mouth of the nozzle, the part of the plinth it moves on and the particles of a burst.
Forces.mouth = 0.25
Forces.reach = m.box3d({-2.2, 0, -1.3}, {2.2, 0, 1.3})
Forces.burstCount = 150

Forces.code = [[
local spray = particles3d.newEmitter({rate = 120, shape = 'cone', spread = 0.5,
    speed = {4, 5}, gravity = m.vec3(0, -9.81, 0), damping = 0, lifetime = 1.8})
spray:burst(150)]]

function Forces:enter()
    self:look({bounds = Forces.bounds, yaw = Forces.yaw, pitch = Forces.pitch})
    self:ground()
    local world = self:renderWorld()
    self.forces = {gravity = -9.81, wind = 0, damping = 0, lifetime = 1.8, inheritVelocity = 0}
    self.spray = particles3d.newEmitter({seed = 5, maxParticles = 2000, rate = 120, shape = 'cone', shapeSize = {0.05, 0, 0}, spread = 0.5, speed = {4, 5}, startSize = 0.09, endSize = 0.03, texture = glow.dot(), blend = 'additive', colors = {glow.brighten(m.color(0.55, 0.85, 1), 5), glow.brighten(m.color(0.3, 0.4, 1, 0), 5)}})
    self.nozzlePoint = m.vec3(0, 0, 0)
    world:add(self.spray)
    local nozzle = graphics3d.primitives.cylinder({topRadius = 0.06, bottomRadius = 0.15, height = Forces.mouth, radialSegments = 32})
    self.nozzle = world:add({mesh = graphics3d.newMesh(nozzle), materials = {self:material('metal')}})
    self:apply()
    self:moveNozzle(self.nozzlePoint)

    self:addHandle({id = 'nozzle', text = 'Nozzle', color = Test.warm, box = Forces.reach, size = 0.2, get = function() return self.nozzlePoint end, set = function(point) self:moveNozzle(point) end})
    self:frame({
        hint = 'Gravity pulls the spray down into an arc, a negative wind blows it left and a positive one right, damping slows every particle so the arc steepens and the spray hangs, and a longer life lets the particles reach the plinth. Drag the nozzle with some of its velocity passed on, and the spray swings along with it.',
        controls = {
            ui.formField{label = 'Gravity in meters per second squared', ui.slider{id = 'gravity', min = -15, max = 2, step = 0.5, value = -9.81, showValue = true, onChange = function(event) self:change('gravity', event.value) end}},
            ui.formField{label = 'Wind in meters per second squared', ui.slider{id = 'wind', min = -6, max = 6, step = 0.5, value = 0, showValue = true, onChange = function(event) self:change('wind', event.value) end}},
            ui.formField{label = 'Damping', ui.slider{id = 'damping', min = 0, max = 4, step = 0.1, value = 0, showValue = true, onChange = function(event) self:change('damping', event.value) end}},
            ui.formField{label = 'Lifetime in seconds', ui.slider{id = 'lifetime', min = 0.3, max = 4, step = 0.1, value = 1.8, showValue = true, onChange = function(event) self:change('lifetime', event.value) end}},
            ui.formField{label = 'Velocity passed on', ui.slider{id = 'inherit', min = 0, max = 1, step = 0.05, value = 0, showValue = true, onChange = function(event) self:change('inheritVelocity', event.value) end}},
            ui.button{id = 'burst', text = 'Burst', onClick = function() self.spray:burst(Forces.burstCount) end},
        },
    })
end

-- Changes one force and gives every force to the emitter.
function Forces:change(key, value)
    self.forces[key] = value
    self:apply()
end

-- Gives the emitter the gravity with the wind along x, the damping, the lifetime and the share of its velocity that particles take, and writes the card.
function Forces:apply()
    local forces = self.forces
    self.spray:configure({gravity = m.vec3(forces.wind, forces.gravity, 0), damping = forces.damping, lifetime = forces.lifetime, inheritVelocity = forces.inheritVelocity})
    local lines = {
        "local spray = particles3d.newEmitter({rate = 120, shape = 'cone', spread = 0.5, speed = {4, 5},",
        string.format('    gravity = m.vec3(%.1f, %.2f, 0), damping = %.1f, lifetime = %.1f,', forces.wind, forces.gravity, forces.damping, forces.lifetime),
        string.format('    inheritVelocity = %.2f})', forces.inheritVelocity),
        string.format('spray:burst(%d)', Forces.burstCount),
    }
    self:setCode(table.concat(lines, '\n'))
end

-- Stands the nozzle on the plinth at the point, with the emitter at its mouth.
function Forces:moveNozzle(point)
    self.nozzlePoint = m.vec3(point.x, 0, point.z)
    self.nozzle.transform = m.compose(m.vec3(point.x, Forces.mouth / 2, point.z))
end

function Forces:update(dt)
    Forces.super.update(self, dt)
    local mouth = self.nozzlePoint + m.vec3(0, Forces.mouth, 0)
    self.spray.position = mouth
    self.spray:update(dt)
    self:status(string.format('Particles %d, gravity %.2f, wind %.1f, damping %.1f, lifetime %.1f s', self.spray.count, self.forces.gravity, self.forces.wind, self.forces.damping, self.forces.lifetime))
end

return Forces
