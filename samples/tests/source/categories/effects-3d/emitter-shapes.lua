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
-- The shapes whose particles leave away from their middle, while the particles of the others leave upward.
EmitterShapes.outward = {sphere = true, hemisphere = true}
EmitterShapes.spaces = {{id = 'world', text = 'World'}, {id = 'local', text = 'Local'}}

EmitterShapes.code = [[
local cloud = particles3d.newEmitter({rate = 240, shape = 'sphere', shapeSize = {0.5, 0.5, 0.5},
    directionMode = 'outward', spread = 0, speed = 0.15, lifetime = 1.6})
graphics3d.renderWorld(scene.world(self)):add(cloud)
cloud.position = orb
cloud:update(dt)]]

function EmitterShapes:enter()
    self.time = 0
    self.moving = true
    self:look({bounds = EmitterShapes.bounds, yaw = EmitterShapes.yaw, pitch = EmitterShapes.pitch})
    self:ground()
    local world = self:renderWorld()
    self.options = {shape = 'sphere', size = 0.5, spread = 0.8, space = 'world'}
    self.cloud = particles3d.newEmitter({seed = 3, maxParticles = 1200, rate = 240, speed = 0.15, lifetime = 1.6, startSize = 0.07, endSize = 0.02, texture = glow.dot(), blend = 'additive', colors = {glow.brighten(m.color(1, 0.85, 0.45), 6), glow.brighten(m.color(1, 0.4, 0.2, 0), 6)}})
    self:shape()
    world:add(self.cloud)
    self.orb = world:add({mesh = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 0.08})), materials = {self:material('accent', {emissive = 10})}, castsShadows = false})
    self:frame({
        hint = 'Fresh particles fill the shape and drift out slowly, a point sends them from one spot, a hemisphere only upward, a cone fans them out along its length and a ring sets them on a circle. In the space of the world the circling orb leaves a wake, and in its own space the whole cloud travels with it.',
        controls = {
            ui.formField{label = 'Shape', ui.stepper{id = 'shape', items = EmitterShapes.shapes, selected = 'sphere', loop = true, onChange = function(event) self:change('shape', event.selected) end}},
            ui.formField{label = 'Size in meters', ui.slider{id = 'size', min = 0.1, max = 1, step = 0.05, value = 0.5, showValue = true, onChange = function(event) self:change('size', event.value) end}},
            ui.formField{label = 'Cone spread in degrees', ui.slider{id = 'spread', min = 0, max = 180, step = 1, value = math.deg(0.8), showValue = true, decimals = 0, onChange = function(event) self:change('spread', math.rad(event.value)) end}},
            ui.formField{label = 'Space', ui.stepper{id = 'space', items = EmitterShapes.spaces, selected = 'world', onChange = function(event) self:change('space', event.selected) end}},
            ui.toggle{id = 'moving', text = 'Orb circles', checked = true, onChange = function(event) self.moving = event.checked end},
        },
    })
end

-- Changes one option of the shape and gives it to the emitter.
function EmitterShapes:change(key, value)
    self.options[key] = value
    self:shape()
end

-- Gives the emitter its shape with its size, the way its particles leave, the spread of a cone and the space of its particles, and writes the card.
function EmitterShapes:shape()
    local options = self.options
    local size = options.size
    local directionMode = EmitterShapes.outward[options.shape] and 'outward' or 'fixed'
    local spread = options.shape == 'cone' and options.spread or 0
    local localSpace = options.space == 'local'
    self.cloud:configure({shape = options.shape, shapeSize = m.vec3(size, size, size), directionMode = directionMode, spread = spread, localSpace = localSpace})
    local lines = {
        string.format("local cloud = particles3d.newEmitter({rate = 240, shape = '%s',", options.shape),
        string.format("    shapeSize = {%.2f, %.2f, %.2f}, directionMode = '%s', spread = math.rad(%.0f),", size, size, size, directionMode, math.deg(spread)),
        string.format('    localSpace = %s, speed = 0.15, lifetime = 1.6})', localSpace),
        'graphics3d.renderWorld(scene.world(self)):add(cloud)',
        'cloud.position = orb',
        'cloud:update(dt)',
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
    self:status(string.format('Shape %s, space %s, particles %d', self.options.shape, self.options.space, self.cloud.count))
end

return EmitterShapes
