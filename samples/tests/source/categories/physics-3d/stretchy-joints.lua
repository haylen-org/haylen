-- A chain of light links that holds a weight a hundred times heavier than one link: in the first pane the joints of the chain stretch under the weight, in the second the tethers of the chain tie each link and the weight to its anchor, so the chain hangs at its length and holds it under a pull. The person sets the mass of the weight and the passes of the solver, turns the tethers off and on, grabs the weight or a link and pulls, throws balls and hangs both chains again.
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')
local ui = require('haylen.ui')

local PhysicsView3D = require('categories.physics-3d.physics-view')

local StretchyJoints = haylen.class('StretchyJoints3D', PhysicsView3D)

StretchyJoints.panes = 2

StretchyJoints.links = 12
StretchyJoints.linkLength = 0.3
StretchyJoints.top = 5.5
StretchyJoints.radius = 0.25

-- The weight starts a hundred times heavier than a link. A weight a thousand times heavier throws the links of the chain alone apart, which no joint holds, as the guide explains.
StretchyJoints.weight = 20
StretchyJoints.passes = 10

-- The time after which a run that the person left alone checks that the chain without tethers stretches and the tethered one keeps its length.
StretchyJoints.checkTime = 1.5

function StretchyJoints:enter()
    self.weight = StretchyJoints.weight
    self.passes = StretchyJoints.passes
    self.tethered = true
    self.link = physics3d.newBox({0.06, StretchyJoints.linkLength, 0.06})
    self.ballShape = physics3d.newSphere(StretchyJoints.radius)
    self:build()
    -- The view frames the chains with a meter of room under the weights, which the heaviest weight of the slider stretches the chain alone into.
    local bottom = StretchyJoints.top - StretchyJoints.links * StretchyJoints.linkLength - 0.5
    self:look({pitch = math.rad(12), bounds = m.box({-0.5, bottom - 1, -0.25}, {0.6, StretchyJoints.top + 0.1, 0.25})})
    self:frame{
        code = self:source(),
        hint = 'Both chains hold a weight a hundred times heavier than one of their links, and the green line beside each chain marks its length at rest. Make the weight heavier, give the solver more passes or turn the tethers off, and pull the weight down to feel the tethers hold the chain. Press and drag a body, or hold the action button over it, to grab and throw it.',
        controls = {
            ui.formField{label = 'Mass of the weight in kilograms', ui.slider{id = 'weight', min = 5, max = 50, step = 5, value = self.weight, showValue = true, decimals = 0, onChange = function(event) self:setWeight(event.value) end}},
            ui.formField{label = 'Passes of the solver', ui.slider{id = 'passes', min = 2, max = 40, step = 1, value = self.passes, showValue = true, decimals = 0, onChange = function(event) self:setPasses(event.value) end}},
            ui.toggle{id = 'tethers', text = 'Tethers on the right', checked = self.tethered, onChange = function(event) self:setTethered(event.checked) end},
            ui.button{id = 'build', text = 'Hang again', onClick = function() self:build() end},
        },
    }
end

-- The length of a chain at rest, from its anchor to the center of its weight.
function StretchyJoints.restLength()
    return StretchyJoints.links * StretchyJoints.linkLength + StretchyJoints.radius
end

-- Hangs both chains again with the values of the controls.
function StretchyJoints:build()
    for _, half in ipairs(self.halves or {}) do
        half.world:destroy()
    end
    self:clear()
    self.halves = {}
    local top, bottom = StretchyJoints.top, StretchyJoints.top - StretchyJoints.links * StretchyJoints.linkLength
    for index, tethered in ipairs({false, true}) do
        local world = physics3d.newWorld({owner = self, velocitySteps = self.passes})
        local anchor = world:addBody({type = 'static', shape = physics3d.newBox({0.4, 0.1, 0.4}), position = {0, top + 0.05, 0}})
        self:show(anchor, {pane = index})
        local weight = world:addBody({shape = self.ballShape, position = {0, bottom - StretchyJoints.radius, 0}, mass = self.weight})
        local chain = world:addChain({start = {0, top, 0}, ['end'] = {0, bottom, 0}, links = StretchyJoints.links, shape = self.link, mass = 0.2, startBody = anchor, endBody = weight, tethers = tethered})
        for number = 1, chain.linkCount do
            self:show(chain:link(number), {shape = self.link, pane = index})
        end
        if tethered then
            chain.tethered = self.tethered
        end
        local half = {world = world, weight = weight, chain = chain}
        self:show(weight, {pane = index, color = 'accent'})
        -- The line beside each chain marks its length at rest, from the anchor down to the center of the weight.
        self:showLine(m.vec3(0.5, top, 0), m.vec3(0.5, top - StretchyJoints.restLength(), 0), 'good', index)
        self:reach(world, {pane = index})
        self.halves[index] = half
    end
    self.time = 0
end

-- A change of a control wakes both chains, so they settle at the new values at once.
function StretchyJoints:changed()
    for _, half in ipairs(self.halves) do
        half.weight.awake = true
    end
    self.tuned = true
    self:setCode(self:source())
end

function StretchyJoints:setWeight(mass)
    self.weight = mass
    for _, half in ipairs(self.halves) do
        half.weight.mass = mass
    end
    self:changed()
end

function StretchyJoints:setPasses(value)
    self.passes = value
    for _, half in ipairs(self.halves) do
        half.world.velocitySteps = value
    end
    self:changed()
end

function StretchyJoints:setTethered(value)
    self.tethered = value
    self.halves[2].chain.tethered = value
    self:changed()
end

-- The calls of the chain on the right with the values of the controls.
function StretchyJoints:source()
    local lines = {
        string.format('world.velocitySteps = %d', self.passes),
        string.format('local weight = world:addBody({shape = physics3d.newSphere(0.25), mass = %d})', self.weight),
        '-- The tethers tie each link and the weight to the anchor, so the chain keeps its length.',
        "local chain = world:addChain({start = {0, 5.5, 0}, ['end'] = {0, 1.9, 0}, links = 12, mass = 0.2,",
        '    startBody = anchor, endBody = weight})',
        string.format('chain.tethered = %s', tostring(self.tethered)),
    }
    return table.concat(lines, '\n')
end

function StretchyJoints:fixedUpdate(step)
    self.time = self.time + step
    for _, half in ipairs(self.halves) do
        half.world:step(step)
    end
end

-- How much longer than at rest the chain hangs, from its anchor to the center of its weight.
function StretchyJoints:stretch(half)
    return (StretchyJoints.top - half.weight.y) - StretchyJoints.restLength()
end

function StretchyJoints:update(dt)
    StretchyJoints.super.update(self, dt)
    local alone, held = self:stretch(self.halves[1]), self:stretch(self.halves[2])
    self:status(string.format('The chain on the left hangs %.1f cm longer than at rest, the chain on the right %.1f cm.', alone * 100, held * 100))
    if self.time >= StretchyJoints.checkTime and not self.checked and not self.tuned and not self.touched then
        self.checked = true
        self:check('stretch', alone > 0.05 and alone < 1.5, 'The chain alone stretches and stays in view', string.format('It hangs %.0f cm longer than at rest.', alone * 100))
        self:check('length', held < 0.03, 'The tethers keep the chain at its length', string.format('It hangs %.1f cm longer than at rest.', held * 100))
    end
end

function StretchyJoints:draw()
    self:compare('Links that give', self.tethered and 'Tethers to the anchor' or 'The tethers turned off')
end

return StretchyJoints
