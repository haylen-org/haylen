-- Many 2D particles: four fountains of glowing dots, up to twenty-five thousand each. Large emitters simulate on worker threads and draw as one batch each, so tens of thousands of particles stay cheap.
local haylen = require('haylen')
local m = require('haylen.math')
local particles2d = require('haylen.particles2d')
local ui = require('haylen.ui')

local ParticleTest = require('categories.particles-2d.particle-test')
local Readout = require('categories.stress.readout')
local Tour = require('categories.stress.tour')

local ManyParticles2D = haylen.class('ManyParticles2D', ParticleTest)

ManyParticles2D.code = [[
local fountain = particles2d.newEmitter({texture = dot, rate = 2000, lifetime = {2.2, 2.8}})
fountain:configure({speed = {500, 900}, gravity = {0, 600}, maxParticles = 25000})
fountain:update(dt)  -- Large emitters simulate on worker threads.
fountain:draw()  -- One batch for the whole emitter.
log.info(fountain.count, graphics2d.stats().drawCalls)]]

ManyParticles2D.fountains = 4
ManyParticles2D.start = 8000
ManyParticles2D.maximum = 40000

function ManyParticles2D:init(entry)
    ManyParticles2D.super.init(self, entry)
    self.emitters = {}
    local fountains = ManyParticles2D.fountains
    for index = 1, fountains do
        local colors = {m.fromHsv(m.tau * index / fountains, 0.6, 1):withAlpha(0.8), m.fromHsv(m.tau * (index / fountains + 0.2), 0.8, 1):withAlpha(0)}
        local emitter = particles2d.newEmitter(ParticleTest.look('soft-dot', {rate = ManyParticles2D.start / fountains, lifetime = {2.2, 2.8}, speed = {500, 900}, direction = -1.5708, spread = 0.9, gravity = {0, 600}, startSize = {10, 14}, endSize = 4, colors = colors, blend = 'additive', maxParticles = 25000, layer = 2, seed = 90 + index}))
        emitter.position = {(index - 2.5) * 420, 460}
        self.emitters[index] = emitter
    end
end

function ManyParticles2D:enter()
    self.readout = Readout(self, {
        {id = 'particles', label = 'Particles'},
        {id = 'fountains', label = 'Fountains'},
    })
    self:frame{
        hint = 'Raise the rate to fill the screen. Four fountains share the particles, up to 25,000 each.',
        controls = {
            self.readout.node,
            ui.divider{},
            ui.formField{label = 'Particles per second', ui.slider{id = 'rate', min = 500, max = ManyParticles2D.maximum, step = 500, value = ManyParticles2D.start, showValue = true, decimals = 0, onChange = function(event)
                self:setRate(event.value)
            end}},
        },
        focus = 'rate',
    }
    if Tour.wanted(self) then
        Tour(self, self:tourSteps())
    end
end

-- Shares the particles of a second between the fountains.
function ManyParticles2D:setRate(rate)
    for _, emitter in ipairs(self.emitters) do
        emitter:configure({rate = rate / ManyParticles2D.fountains})
    end
end

-- The steps of the tour of the automatic run: from a thin spray to the fullest one and back.
function ManyParticles2D:tourSteps()
    local function load(rate)
        return function()
            self:setRate(rate)
            self.gui:set('rate', {value = rate})
            return Readout.count(rate) .. ' particles per second'
        end
    end
    return {load(ManyParticles2D.start), load(20000), load(ManyParticles2D.maximum), load(500)}
end

function ManyParticles2D:update(dt)
    ManyParticles2D.super.update(self, dt)
    local count = ParticleTest.updateAll(self.emitters, dt)
    if self.readout:update(dt) then
        self.readout:show('particles', Readout.count(count))
        self.readout:show('fountains', Readout.count(#self.emitters))
    end
end

function ManyParticles2D:draw(area)
    ParticleTest.backdrop({0.02, 0.02, 0.05}, {0.05, 0.05, 0.1})
    ParticleTest.drawAll(self.emitters)
end

return ManyParticles2D
