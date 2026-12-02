-- Tall stacks of crates with a heavy crate on top: on the left the solver runs two velocity passes in each step and the stack sways and drifts apart, on the right the default ten passes, sleep and crates of close masses keep it still until it falls asleep.
local haylen = require('haylen')
local physics3d = require('haylen.physics3d')
local ui = require('haylen.ui')

local SideView = require('categories.physics-3d.side-view')

local Stacks = haylen.class('Stacks3D', SideView)

Stacks.code = [[
-- More passes push the crates of a tall stack apart, and a stack at rest sleeps.
local world = physics3d.newWorld({velocitySteps = 10, sleepEnabled = true})
for level = 0, 9 do
    world:addBody({shape = crate, position = {0, 0.25 + level * 0.5, 0}})
end]]

Stacks.levels = 10

function Stacks:enter()
    self:frame{
        code = Stacks.code,
        hint = 'Both stacks hold ten crates and a crate on top. The left world solves with two passes and a top crate fifty times heavier, the right one with ten passes and a top crate of the same mass. The status shows how far each stack drifted.',
        controls = {ui.button{id = 'reset', text = 'Start over', onClick = function() self:build() end}},
    }
    self:build()
end

function Stacks:build()
    if self.halves then
        for _, half in ipairs(self.halves) do
            half.world:destroy()
        end
    end
    self.halves = {}
    local crate = physics3d.newBox({0.5, 0.5, 0.5})
    for index, settings in ipairs({{velocitySteps = 2, top = 50}, {velocitySteps = 10, top = 1}}) do
        local world = physics3d.newWorld({owner = self, velocitySteps = settings.velocitySteps})
        world:addBody({type = 'static', shape = physics3d.newBox({6, 0.2, 4}), position = {0, -0.1, 0}})
        local crates = {}
        for level = 0, Stacks.levels - 1 do
            crates[#crates + 1] = world:addBody({shape = crate, position = {0, 0.25 + level * 0.5, 0}})
        end
        local top = world:addBody({shape = crate, position = {0, 0.25 + Stacks.levels * 0.5, 0}})
        top.mass = crates[1].mass * settings.top
        crates[#crates + 1] = top
        self.halves[index] = {world = world, crates = crates, offset = (index - 1.5) * 2 * SideView.halfOffset}
    end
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
        farthest = math.max(farthest, math.abs(crate.x), math.abs(crate.z))
    end
    return farthest
end

function Stacks:update(dt)
    Stacks.super.update(self, dt)
    local left, right = self.halves[1], self.halves[2]
    self:status(string.format('Drift with two passes: %.1f cm, awake crates %d. With ten passes: %.1f cm, awake crates %d.', self:drift(left) * 100, left.world.activeBodyCount, self:drift(right) * 100, right.world.activeBodyCount))
end

function Stacks:draw()
    self:compare('Two passes and a heavy top', 'Ten passes and close masses', -320)
    for _, half in ipairs(self.halves) do
        self:ground(half.offset, 0, 6)
        self:drawBodies(half.crates, half.offset, function(body)
            return body.awake and SideView.colors.body or SideView.colors.resting
        end)
    end
end

return Stacks
