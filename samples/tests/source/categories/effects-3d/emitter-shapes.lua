-- Emitter shapes and spaces: an orb that circles over the plinth and emits slow glowing particles from a point, a sphere, a hemisphere, a box, a cone or a ring of the size that the person sets, so the cloud of fresh particles draws the shape. In the space of the world the particles stay where they were born and the orb leaves a wake of them, and in its own space they travel with the orb. The code card shows the emitter with its values.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local particles3d = require('haylen.particles3d')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local glow = require('categories.effects-3d.glow')

local EmitterShapes = haylen.class('EmitterShapes', Stage3D)

EmitterShapes.yaw = math.rad(-20)
EmitterShapes.pitch = math.rad(32)
EmitterShapes.bounds = m.box3d({-2.4, 0, -2.4}, {2.4, 2.4, 2.4})

-- The height the orb circles at, the radius of its circle and how fast it goes around in radians per second.
EmitterShapes.height = 1.3
EmitterShapes.circle = 1.4
EmitterShapes.pace = 0.6

EmitterShapes.shapes = {{id = 'point', text = 'Point'}, {id = 'sphere', text = 'Sphere'}, {id = 'hemisphere', text = 'Hemisphere'}, {id = 'box', text = 'Box'}, {id = 'cone', text = 'Cone'}, {id = 'ring', text = 'Ring'}}
EmitterShapes.spaces = {{id = 'world', text = 'World'}, {id = 'local', text = 'Local'}}

EmitterShapes.code = [[
local cloud = particles3d.newEmitter({rate = 240, shape = 'sphere', radius = 0.5,
    space = 'world', speed = 0.15, lifetime = 1.6})
cloud.position = orb
cloud:update(dt)
cloud:writeTo(dots, eye.position)]]

function EmitterShapes:enter()
    self.time = 0
    self.moving = true
    self:look({bounds = EmitterShapes.bounds, yaw = EmitterShapes.yaw, pitch = EmitterShapes.pitch})
    self:ground()
    local world = self:renderWorld()
    self.options = {shape = 'sphere', size = 0.5, angle = 0.4, space = 'world'}
    self.cloud = particles3d.newEmitter({maxParticles = 1200, rate = 240, speed = 0.15, lifetime = 1.6, startSize = 0.07, endSize = 0.02, startColor = {r = 1, g = 0.85, b = 0.45, a = 1}, endColor = {r = 1, g = 0.4, b = 0.2, a = 0}}, 3)
    self:shape()
    self.dots = glow.add(world, 6)
    self.orb = world:add({mesh = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 0.08})), materials = {self:material('accent', {emissive = 10})}, castsShadows = false})
    self:frame({
        hint = 'Fresh particles fill the shape and drift out slowly, a point sends them from one spot, a hemisphere only upward, a cone fans them along its axis and a ring sets them on a circle. In the space of the world the circling orb leaves a wake, and in its own space the whole cloud travels with it.',
        controls = {
            ui.formField{label = 'Shape', ui.stepper{id = 'shape', items = EmitterShapes.shapes, selected = 'sphere', wrap = true, onChange = function(event) self:change('shape', event.value) end}},
            ui.formField{label = 'Size in meters', ui.slider{id = 'size', min = 0.1, max = 1, step = 0.05, value = 0.5, showValue = true, onChange = function(event) self:change('size', event.value) end}},
            ui.formField{label = 'Cone angle in degrees', ui.slider{id = 'angle', min = 0, max = 90, step = 1, value = math.deg(0.4), showValue = true, decimals = 0, onChange = function(event) self:change('angle', math.rad(event.value)) end}},
            ui.formField{label = 'Space', ui.stepper{id = 'space', items = EmitterShapes.spaces, selected = 'world', onChange = function(event) self:change('space', event.value) end}},
            ui.toggle{id = 'moving', text = 'Orb circles', checked = true, onChange = function(event) self.moving = event.checked end},
        },
    })
end

-- Changes one option of the shape and gives it to the emitter.
function EmitterShapes:change(key, value)
    self.options[key] = value
    self:shape()
end

-- Gives the emitter its shape, the size of a box along each axis or the radius of the other shapes, the angle of a cone and the space of its particles, and writes the card.
function EmitterShapes:shape()
    local options = self.options
    local size = options.size
    self.cloud:setOptions({shape = options.shape, radius = size, size = m.vec3(size * 2, size * 2, size * 2), angle = options.angle, space = options.space})
    local lines = {
        string.format("local cloud = particles3d.newEmitter({rate = 240, shape = '%s', radius = %.2f,", options.shape, size),
        string.format("    size = m.vec3(%.2f, %.2f, %.2f), angle = math.rad(%.0f), space = '%s',", size * 2, size * 2, size * 2, math.deg(options.angle), options.space),
        '    speed = 0.15, lifetime = 1.6})',
        'cloud.position = orb',
        'cloud:writeTo(dots, eye.position)',
    }
    self:setCode(table.concat(lines, '\n'))
end

function EmitterShapes:update(dt)
    EmitterShapes.super.update(self, dt)
    if self.moving then
        self.time = self.time + dt
    end
    local angle = self.time * EmitterShapes.pace
    local orb = m.vec3(math.cos(angle) * EmitterShapes.circle, EmitterShapes.height, math.sin(angle) * EmitterShapes.circle)
    self.orb.transform = m.compose(orb)
    self.cloud.position = orb
    self.cloud:update(dt)
    self.cloud:writeTo(self.dots, self:eye().position)
    self:status(string.format('Shape %s, space %s, particles %d', self.options.shape, self.options.space, self.cloud.count))
end

return EmitterShapes
