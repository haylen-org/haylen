-- Tall stacks of crates with a crate on top: the first pane solves its stack with the passes and the mass of the top crate that the person picks, two passes and a top crate fifty times heavier at the start, which sway and drift apart, and the second with ten passes and crates of the same mass, which stand still until they fall asleep. The person knocks either stack with balls, grabs its crates, turns sleep on and off and builds both stacks again.
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')
local ui = require('haylen.ui')

local PhysicsView3D = require('categories.physics-3d.physics-view')

local Stacks = haylen.class('Stacks3D', PhysicsView3D)

Stacks.panes = 2

Stacks.levels = 10

-- The side of the square floor and the height of the low rim around it, in meters, so the crates of a stack that falls stay on the floor in view.
Stacks.floorSide = 10
Stacks.rimHeight = 0.4

-- The passes and the mass of the top crate, in crates, of the stack on the right, which the stack on the left starts far from.
Stacks.solution = {passes = 10, ratio = 1}

function Stacks:enter()
    self.passes = 2
    self.ratio = 50
    self.sleep = true
    self.crate = physics3d.newBox({0.5, 0.5, 0.5})
    self:build()
    local half = Stacks.floorSide / 2
    self:look({yaw = math.rad(-20), pitch = math.rad(25), bounds = m.box3d({-half, 0, -half}, {half, 5.75, half})})
    self:legend({{'body', 'Moving'}, {'resting', 'Asleep'}})
    self:frame{
        code = self:source(),
        hint = 'Both stacks hold ten crates and a crate on top. Set the passes and the top crate of the stack on the left, and see it sway with few passes and a heavy top and stand still with more passes and close masses. Press and drag a crate, or hold the action button over it, to grab and throw it.',
        controls = {
            ui.formField{label = 'Passes on the left', ui.slider{id = 'passes', min = 2, max = 20, step = 1, value = self.passes, showValue = true, decimals = 0, onChange = function(event) self:setPasses(event.value) end}},
            ui.formField{label = 'Top crate on the left, in crates', ui.slider{id = 'ratio', min = 1, max = 100, step = 1, value = self.ratio, showValue = true, decimals = 0, onChange = function(event) self:setRatio(event.value) end}},
            ui.toggle{id = 'sleep', text = 'Crates fall asleep', checked = self.sleep, onChange = function(event) self:setSleep(event.checked) end},
            ui.button{id = 'build', text = 'Build again', onClick = function() self:build() end},
        },
    }
end

-- Builds both stacks again, the left one with the values of the controls.
function Stacks:build()
    for _, half in ipairs(self.halves or {}) do
        half.world:destroy()
    end
    self:clear()
    self.halves = {}
    for index, settings in ipairs({{passes = self.passes, ratio = self.ratio}, Stacks.solution}) do
        local world = physics3d.world(self:nodesWorld(index), {velocitySteps = settings.passes, sleepEnabled = self.sleep})
        self:show(world:addBody({type = 'static', shape = physics3d.newBox({Stacks.floorSide, 0.2, Stacks.floorSide}), position = {0, -0.1, 0}}), {pane = index, color = 'ground'})
        self:showAll(Stacks.addRim(world), {pane = index, color = 'scenery'})
        local crates = {}
        for level = 0, Stacks.levels do
            crates[#crates + 1] = world:addBody({shape = self.crate, position = {0, 0.25 + level * 0.5, 0}})
        end
        local top = crates[#crates]
        top.mass = crates[1].mass * settings.ratio
        self:showAll(crates, {pane = index, shape = self.crate, color = Stacks.paint})
        self:reach(world, {pane = index})
        self.halves[index] = {world = world, crates = crates, top = top}
    end
end

-- Adds the four low walls around the floor and returns them.
function Stacks.addRim(world)
    local reach = Stacks.floorSide / 2
    local height = Stacks.rimHeight
    local long = physics3d.newBox({Stacks.floorSide + 0.4, height, 0.2})
    local short = physics3d.newBox({0.2, height, Stacks.floorSide})
    return {
        world:addBody({type = 'static', shape = long, position = {0, height / 2, -reach - 0.1}}),
        world:addBody({type = 'static', shape = long, position = {0, height / 2, reach + 0.1}}),
        world:addBody({type = 'static', shape = short, position = {-reach - 0.1, height / 2, 0}}),
        world:addBody({type = 'static', shape = short, position = {reach + 0.1, height / 2, 0}}),
    }
end

function Stacks:setPasses(value)
    self.passes = value
    self.halves[1].world.velocitySteps = value
    self:showCode()
end

-- A new mass wakes the top crate, so the stack feels it at once.
function Stacks:setRatio(value)
    self.ratio = value
    local half = self.halves[1]
    half.top.mass = half.crates[1].mass * value
    half.top.awake = true
    self:showCode()
end

function Stacks:setSleep(value)
    self.sleep = value
    for _, half in ipairs(self.halves) do
        half.world.sleepEnabled = value
    end
    self:showCode()
end

-- The calls that build the stack on the left with the values of the controls.
function Stacks:source()
    local lines = {
        string.format('local world = physics3d.world(scene.world(self), {velocitySteps = %d, sleepEnabled = %s})', self.passes, tostring(self.sleep)),
        'for level = 0, 10 do',
        '    local body = world:addBody({shape = crate, position = {0, 0.25 + level * 0.5, 0}})',
        string.format('    if level == 10 then body.mass = body.mass * %d end', self.ratio),
        'end',
    }
    return table.concat(lines, '\n')
end

function Stacks:showCode()
    self:setCode(self:source())
end

function Stacks:fixedUpdate(step)
    for _, half in ipairs(self.halves) do
        half.world:step(step)
    end
end

-- The drift of a stack is the farthest that a crate moved from the line it started on.
function Stacks:drift(half)
    local farthest = 0
    for _, crate in ipairs(half.crates) do
        if crate.valid then
            farthest = math.max(farthest, math.abs(crate.x), math.abs(crate.z))
        end
    end
    return farthest
end

function Stacks:update(dt)
    Stacks.super.update(self, dt)
    local left, right = self.halves[1], self.halves[2]
    self:status(string.format('Drift on the left %.1f cm, awake crates %d. Drift on the right %.1f cm, awake crates %d.', self:drift(left) * 100, left.world.activeBodyCount, self:drift(right) * 100, right.world.activeBodyCount))
end

-- A crate that sleeps draws darker than one that moves.
function Stacks.paint(body)
    return body.awake and 'body' or 'resting'
end

function Stacks:draw()
    self:compare(string.format('Passes %d, top crate %d to 1', self.passes, self.ratio), string.format('Passes %d, top crate %d to 1', Stacks.solution.passes, Stacks.solution.ratio))
end

return Stacks
