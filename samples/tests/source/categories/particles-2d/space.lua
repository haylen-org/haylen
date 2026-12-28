-- Local and world space: in world space live particles stay where they were born when the emitter moves, and with `localSpace` they move with the emitter. Two lanterns of the night festival swing around their posts, one leaves its sparks behind like a comet and the other carries them along like a halo.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local particles2d = require('haylen.particles2d')
local ui = require('haylen.ui')

local Festival = require('categories.particles-2d.festival')
local ParticleTest = require('categories.particles-2d.particle-test')

local Space = haylen.class('Space', ParticleTest)

Space.code = [[
local options = {texture = dot, rate = 120, speed = {40, 90}, spread = 6.2832}
options.localSpace = false  -- Particles stay where they were born.
local trail = particles2d.newEmitter(options)
options.localSpace = true  -- Particles move with the emitter.
local shield = particles2d.newEmitter(options)
shield.position = {x + math.cos(time) * 220, y + math.sin(time) * 220}]]

-- The height of the hubs that the arms turn around, the length of the arms and the edge of the square that the posts stand on.
Space.hub, Space.arm, Space.ground = -120, 220, 250

function Space:init(entry)
    Space.super.init(self, entry)
    self.festival = Festival()
    self.speed = 2
    self.time = 0
    local options = ParticleTest.look('soft-dot', {rate = 120, lifetime = {1, 1.4}, speed = {40, 90}, spread = 6.2832, startSize = {34, 44}, endSize = 4, colors = {'#FFFFE080', '#FFFF7040', '#00A02060'}, blend = 'additive', maxParticles = 512, layer = 2})
    options.localSpace, options.seed = false, 50
    self.worldSpace = particles2d.newEmitter(options)
    options.localSpace, options.seed = true, 51
    self.localSpace = particles2d.newEmitter(options)
    self.orbits = {
        {emitter = self.worldSpace, x = -480, lantern = 'lantern-red', label = 'World space', option = 'localSpace = false'},
        {emitter = self.localSpace, x = 480, lantern = 'lantern-yellow', label = 'Local space', option = 'localSpace = true'},
    }
end

function Space:enter()
    self:frame{
        hint = 'Both lanterns throw the same sparks and differ only in "localSpace". Change how fast they circle.',
        code = Space.code,
        controls = {ui.formField{label = 'Circling speed', ui.slider{id = 'speed', min = 0, max = 6, value = self.speed, showValue = true, onChange = function(event)
            self.speed = event.value
        end}}},
        focus = 'speed',
    }
end

function Space:update(dt)
    Space.super.update(self, dt)
    self.festival:update(dt)
    self.time = self.time + dt * self.speed
    for _, orbit in ipairs(self.orbits) do
        orbit.emitter.position = {orbit.x + math.cos(self.time) * Space.arm, Space.hub + math.sin(self.time) * Space.arm}
        orbit.emitter:update(dt)
    end
    self:report('%d sparks stay behind in world space, and %d move with their lantern in local space.', self.worldSpace.count, self.localSpace.count)
end

function Space:draw(area)
    local festival = self.festival
    festival:draw(Space.ground)
    for _, orbit in ipairs(self.orbits) do
        local x, y, emitter = orbit.x, Space.hub, orbit.emitter
        Festival.post(x, y, Space.ground + 30, 30, 0)
        graphics2d.drawRing(x, y, Space.arm, 3, '#50FFFFFF', {layer = 0})
        graphics2d.drawLine(x, y, emitter.x, emitter.y, 22, Festival.outline, {layer = 1})
        graphics2d.drawLine(x, y, emitter.x, emitter.y, 12, '#FFA8682F', {layer = 1})
        graphics2d.drawCircle(x, y, 26, Festival.outline, {layer = 1})
        graphics2d.drawCircle(x, y, 19, '#FFFFC24A', {layer = 1})
        Festival.glow(emitter.x, emitter.y, 110, Festival.glows[orbit.lantern], 1)
        emitter:draw()
        festival:prop(orbit.lantern, emitter.x, emitter.y, 120, {pivotY = 0.48, layer = 3})
        Festival.caption(orbit.label, x, Space.ground + 64, orbit.option)
    end
end

return Space
