-- Many particles: a grid of fountains on the plinth of the stage, each an emitter of 3D on the CPU that sprays thousands of glowing particles up under gravity and draws them in one batch, from a few fountains to hundreds of thousands of particles. The panel adds and removes fountains four at a time, stops and starts the spray and turns the blending of the particles over each other on and off, which sorts them from the farthest to the nearest, so the cost of moving the particles and of drawing the frame shows in the readout, and a tap fires a burst from every fountain.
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

ManyParticles.colors = {glow.brighten(m.color(1, 0.75, 0.35), 4), glow.brighten(m.color(0.45, 0.8, 1), 4), glow.brighten(m.color(0.6, 1, 0.55), 4), glow.brighten(m.color(1, 0.5, 0.8), 4)}

ManyParticles.code = [[
local fountain = particles3d.newEmitter({maxParticles = 16384, rate = 6000, shape = 'cone',
    spread = 0.4, speed = {4, 5.5}, gravity = m.vec3(0, -9.81, 0), lifetime = {1.6, 2.4}, blend = 'additive'})
graphics3d.renderWorld(scene.world(self)):add(fountain)
fountain:update(dt)]]

function ManyParticles:enter()
    local width = (ManyParticles.columns - 1) * ManyParticles.spacing / 2 + 0.6
    local depth = (ManyParticles.rows - 1) * ManyParticles.spacing / 2 + 0.6
    self:look({bounds = m.box3d({-width, 0, -depth}, {width, 2.4, depth})})
    self:ground()
    self.nozzle = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = 0.05, bottomRadius = 0.12, height = ManyParticles.mouth, radialSegments = 24}))
    self.dot = glow.dot()
    self.fountains = {}
    self.spraying = true
    self.sorted = false
    self:addFountains(ManyParticles.start)

    self.readout = Readout(self, {
        {id = 'fountains', label = 'Fountains'},
        {id = 'particles', label = 'Particles'},
        {id = 'movingTime', label = 'Moving the particles'},
        {id = 'drawingTime', label = 'Drawing the frame'},
    })
    self:frame({
        hint = 'Each fountain moves its particles in the engine and draws them in one batch. Particles that cover each other need the order from the farthest to the nearest, which the engine sorts in every frame, while particles that only add their light need no sort.',
        act = 'Fire a burst from every fountain',
        controls = {
            self.readout.node,
            ui.divider{},
            ui.row{wrap = true, gap = 12,
                ui.button{id = 'add', text = 'Add ' .. ManyParticles.step, variant = 'primary', grow = 1, onClick = function() self:addFountains(ManyParticles.step) end},
                ui.button{id = 'remove', text = 'Remove ' .. ManyParticles.step, grow = 1, onClick = function() self:removeFountains(ManyParticles.step) end},
            },
            ui.toggle{id = 'spraying', text = 'Spray', checked = true, onChange = function(event) self:setSpraying(event.checked) end},
            ui.toggle{id = 'sorted', text = 'Cover and sort from far to near', checked = false, onChange = function(event) self:setSorted(event.checked) end},
        },
    })
    self:showCode()
    if Tour.wanted(self) then
        Tour(self, self:tourSteps())
    end
end

-- The steps of the tour of the automatic run: more fountains, every fountain, the sort on and off, the spray off and on with a burst, and fewer fountains.
function ManyParticles:tourSteps()
    return {
        self:tourStep(function() end),
        self:tourStep(function() self:addFountains(ManyParticles.step) end),
        self:tourStep(function() self:addFountains(ManyParticles.columns * ManyParticles.rows) end),
        self:tourStep(function() self:setSorted(true) end),
        self:tourStep(function() self:setSorted(false) end),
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

-- Adds fountains at the next places of the grid, up to every place it has, each with its nozzle and its emitter, which the render world draws.
function ManyParticles:addFountains(count)
    local world = self:renderWorld()
    local last = math.min(ManyParticles.columns * ManyParticles.rows, #self.fountains + count)
    for index = #self.fountains + 1, last do
        local column = (index - 1) % ManyParticles.columns
        local row = (index - 1) // ManyParticles.columns
        local x = (column - (ManyParticles.columns - 1) / 2) * ManyParticles.spacing
        local z = (row - (ManyParticles.rows - 1) / 2) * ManyParticles.spacing
        local color = ManyParticles.colors[(index - 1) % #ManyParticles.colors + 1]
        local emitter = particles3d.newEmitter({seed = index, maxParticles = ManyParticles.perFountain, rate = ManyParticles.rate, shape = 'cone', shapeSize = {0.04, 0, 0}, spread = 0.4, speed = {4, 5.5}, gravity = m.vec3(0, -9.81, 0), lifetime = {1.6, 2.4}, startSize = 0.05, endSize = 0.02, texture = self.dot, blend = self.sorted and 'normal' or 'additive', colors = {color, color:withAlpha(0)}})
        emitter.position = m.vec3(x, ManyParticles.mouth, z)
        emitter.emitting = self.spraying
        local nozzle = world:add({mesh = self.nozzle, materials = {self:material('metal')}, transform = m.compose({x, ManyParticles.mouth / 2, z})})
        world:add(emitter)
        self.fountains[index] = {emitter = emitter, nozzle = nozzle}
    end
    self:showCode()
end

-- Removes the fountains added last with their nozzles.
function ManyParticles:removeFountains(count)
    local world = self:renderWorld()
    for _ = 1, math.min(count, #self.fountains) do
        local fountain = table.remove(self.fountains)
        world:remove(fountain.nozzle)
        world:remove(fountain.emitter)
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

-- Blends the particles over each other, sorted from the farthest to the nearest, or adds their light without a sort.
function ManyParticles:setSorted(enabled)
    self.sorted = enabled
    for _, fountain in ipairs(self.fountains) do
        fountain.emitter:configure({blend = enabled and 'normal' or 'additive'})
    end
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
        '    spread = 0.4, speed = {4, 5.5}, gravity = m.vec3(0, -9.81, 0), lifetime = {1.6, 2.4},',
        self.sorted and "    blend = 'normal'})  -- Sorted from far to near." or "    blend = 'additive'})  -- In the order they were born.",
        'graphics3d.renderWorld(scene.world(self)):add(fountain)',
        'fountain:update(dt)',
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

    if self.readout:update(dt) then
        local readout = self.readout
        local particles = self:particleCount()
        readout:show('fountains', Readout.count(#self.fountains))
        readout:show('particles', Readout.count(particles))
        readout:show('movingTime', Readout.milliseconds(Readout.scope('moving')))
        readout:show('drawingTime', Readout.milliseconds(Readout.scope('submit')))
        self:status(string.format('%d fountains, %s particles, sort %s, at %.0f frames per second.', #self.fountains, Readout.count(particles), self.sorted and 'on' or 'off', readout.stats.frame.fps))
    end
end

return ManyParticles
