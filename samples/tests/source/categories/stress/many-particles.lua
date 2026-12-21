-- Many particles: a grid of fountains on the plinth of the stage, each an emitter of 3D on the CPU that sprays thousands of glowing particles up under gravity into the batch of one quad, from a few fountains to hundreds of thousands of particles. The panel adds and removes fountains four at a time, stops and starts the spray and turns the sort of the particles from the farthest to the nearest on and off, so the cost of moving the particles and of writing them into the batches shows in the readout, and a tap fires a burst from every fountain.
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local particles3d = require('haylen.particles3d')
local ui = require('haylen.ui')

local Readout = require('categories.stress.readout')
local Stage3D = require('harness.stage3d')
local Tour = require('categories.stress.tour')
local glow = require('categories.effects-3d.glow')

local ManyParticles = haylen.class('ManyParticles', Stage3D)

-- The fountains along each side of the grid, the meters between them, how many start and how many each button adds or removes.
ManyParticles.columns = 6
ManyParticles.rows = 4
ManyParticles.spacing = 1.3
ManyParticles.start = 4
ManyParticles.step = 4

-- The most particles of one fountain, the particles it sprays each second and the particles of a burst.
ManyParticles.perFountain = 16384
ManyParticles.rate = 6000
ManyParticles.burst = 4000

-- The height of the mouth of a nozzle.
ManyParticles.mouth = 0.2

ManyParticles.colors = {{r = 1, g = 0.75, b = 0.35, a = 1}, {r = 0.45, g = 0.8, b = 1, a = 1}, {r = 0.6, g = 1, b = 0.55, a = 1}, {r = 1, g = 0.5, b = 0.8, a = 1}}

ManyParticles.code = [[
local fountain = particles3d.newEmitter({maxParticles = 16384, rate = 6000, shape = 'cone',
    angle = 0.2, speed = {4, 5.5}, gravity = m.vec3(0, -9.81, 0), lifetime = {1.6, 2.4}})
fountain:update(dt)
fountain:writeTo(dots, eye.position)]]

function ManyParticles:enter()
    local width = (ManyParticles.columns - 1) * ManyParticles.spacing / 2 + 0.6
    local depth = (ManyParticles.rows - 1) * ManyParticles.spacing / 2 + 0.6
    self:look({bounds = m.box3d({-width, 0, -depth}, {width, 2.4, depth})})
    self:ground()
    self.nozzle = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = 0.05, bottomRadius = 0.12, height = ManyParticles.mouth, radialSegments = 24}))
    self.fountains = {}
    self.spraying = true
    self.sorted = true
    self:addFountains(ManyParticles.start)

    self.readout = Readout(self, {
        {id = 'fountains', label = 'Fountains'},
        {id = 'particles', label = 'Particles'},
        {id = 'movingTime', label = 'Moving the particles'},
        {id = 'writingTime', label = 'Writing the batches'},
    })
    self:frame({
        hint = 'Each fountain moves its particles in the engine and hands them to the batch of one quad in one call. Sorting puts the particles of each fountain in order from the farthest to the nearest, which blended particles need and additive ones do not.',
        act = 'Fire a burst from every fountain',
        controls = {
            self.readout.node,
            ui.divider{},
            ui.row{wrap = true, gap = 12,
                ui.button{id = 'add', text = 'Add ' .. ManyParticles.step, variant = 'primary', grow = 1, onClick = function() self:addFountains(ManyParticles.step) end},
                ui.button{id = 'remove', text = 'Remove ' .. ManyParticles.step, grow = 1, onClick = function() self:removeFountains(ManyParticles.step) end},
            },
            ui.toggle{id = 'spraying', text = 'Spray', checked = true, onChange = function(event) self:setSpraying(event.checked) end},
            ui.toggle{id = 'sorted', text = 'Sort from far to near', checked = true, onChange = function(event) self:setSorted(event.checked) end},
        },
    })
    self:showCode()
    if Tour.wanted(self) then
        Tour(self, self:tourSteps())
    end
end

-- The steps of the tour of the automatic run: more fountains, the sort off and on, every fountain, the spray off and on with a burst, and fewer fountains.
function ManyParticles:tourSteps()
    return {
        self:tourStep(function() end),
        self:tourStep(function() self:addFountains(ManyParticles.step) end),
        self:tourStep(function() self:setSorted(false) end),
        self:tourStep(function() self:setSorted(true) end),
        self:tourStep(function() self:addFountains(ManyParticles.columns * ManyParticles.rows) end),
        self:tourStep(function() self:setSpraying(false) end),
        self:tourStep(function() self:fireBursts() end),
        self:tourStep(function() self:setSpraying(true) end),
        self:tourStep(function() self:removeFountains(ManyParticles.columns * ManyParticles.rows - ManyParticles.start) end),
    }
end

-- A step of the tour that makes the change and describes the load it set.
function ManyParticles:tourStep(change)
    return function()
        change()
        return string.format('%d fountains, %s particles, sort %s', #self.fountains, Readout.count(self:particleCount()), self.sorted and 'on' or 'off')
    end
end

-- Adds fountains at the next places of the grid, up to every place it has, each with its nozzle, its emitter and the batch its particles draw in.
function ManyParticles:addFountains(count)
    local world = self:renderWorld()
    local last = math.min(ManyParticles.columns * ManyParticles.rows, #self.fountains + count)
    for index = #self.fountains + 1, last do
        local column = (index - 1) % ManyParticles.columns
        local row = (index - 1) // ManyParticles.columns
        local x = (column - (ManyParticles.columns - 1) / 2) * ManyParticles.spacing
        local z = (row - (ManyParticles.rows - 1) / 2) * ManyParticles.spacing
        local color = ManyParticles.colors[(index - 1) % #ManyParticles.colors + 1]
        local emitter = particles3d.newEmitter({maxParticles = ManyParticles.perFountain, rate = ManyParticles.rate, shape = 'cone', angle = 0.2, radius = 0.04, speed = {4, 5.5}, gravity = m.vec3(0, -9.81, 0), lifetime = {1.6, 2.4}, startSize = 0.05, endSize = 0.02, startColor = color, endColor = {r = color.r, g = color.g, b = color.b, a = 0}}, index)
        emitter.position = m.vec3(x, ManyParticles.mouth, z)
        emitter.emitting = self.spraying
        local nozzle = world:add({mesh = self.nozzle, materials = {self:material('metal')}, transform = m.compose({x, ManyParticles.mouth / 2, z})})
        self.fountains[index] = {emitter = emitter, nozzle = nozzle, dots = glow.add(world, 4)}
    end
    self:showCode()
end

-- Removes the fountains added last with their nozzles and batches.
function ManyParticles:removeFountains(count)
    local world = self:renderWorld()
    for _ = 1, math.min(count, #self.fountains) do
        local fountain = table.remove(self.fountains)
        world:remove(fountain.nozzle)
        world:remove(fountain.dots)
    end
    self:showCode()
end

-- Starts or stops the spray of every fountain, while the particles in the air finish their lives.
function ManyParticles:setSpraying(enabled)
    self.spraying = enabled
    for _, fountain in ipairs(self.fountains) do
        fountain.emitter.emitting = enabled
    end
    self.readout:set('spraying', 'checked', enabled)
end

-- Turns the sort of the particles from the farthest to the nearest on or off.
function ManyParticles:setSorted(enabled)
    self.sorted = enabled
    self.readout:set('sorted', 'checked', enabled)
    self:showCode()
end

-- Fires a burst from every fountain.
function ManyParticles:fireBursts()
    for _, fountain in ipairs(self.fountains) do
        fountain.emitter:burst(ManyParticles.burst)
    end
end

function ManyParticles:act()
    self:fireBursts()
end

-- The particles alive in every fountain.
function ManyParticles:particleCount()
    local count = 0
    for _, fountain in ipairs(self.fountains) do
        count = count + fountain.emitter.count
    end
    return count
end

function ManyParticles:showCode()
    local lines = {
        "local fountain = particles3d.newEmitter({maxParticles = 16384, rate = 6000, shape = 'cone',",
        '    angle = 0.2, speed = {4, 5.5}, gravity = m.vec3(0, -9.81, 0), lifetime = {1.6, 2.4}})',
        'fountain:update(dt)',
        self.sorted and 'fountain:writeTo(dots, eye.position)  -- Sorted from far to near.' or 'fountain:writeTo(dots)  -- In the order they were born.',
        string.format('-- %d fountains.', #self.fountains),
    }
    self:setCode(table.concat(lines, '\n'))
end

function ManyParticles:update(dt)
    ManyParticles.super.update(self, dt)
    debugging.beginScope('moving')
    for _, fountain in ipairs(self.fountains) do
        fountain.emitter:update(dt)
    end
    debugging.endScope()
    debugging.beginScope('writing')
    local eye = self:eye().position
    for _, fountain in ipairs(self.fountains) do
        if self.sorted then
            fountain.emitter:writeTo(fountain.dots, eye)
        else
            fountain.emitter:writeTo(fountain.dots)
        end
    end
    debugging.endScope()

    if self.readout:update(dt) then
        local readout = self.readout
        local particles = self:particleCount()
        readout:show('fountains', Readout.count(#self.fountains))
        readout:show('particles', Readout.count(particles))
        readout:show('movingTime', Readout.milliseconds(Readout.scope('moving')))
        readout:show('writingTime', Readout.milliseconds(Readout.scope('writing')))
        self:status(string.format('%d fountains, %s particles, sort %s, at %.0f frames per second.', #self.fountains, Readout.count(particles), self.sorted and 'on' or 'off', readout.stats.frame.fps))
    end
end

return ManyParticles
