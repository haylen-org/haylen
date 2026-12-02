-- Platforms that carry crates back and forth: on the left the platform jumps to its place in every step, so it has no velocity, slides out from under its crates and drops them, on the right `body:moveTo` gives the kinematic platform the velocity that takes it there, so friction carries the crates along.
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')

local PhysicsView3D = require('categories.physics-3d.physics-view')

local MovingPlatforms = haylen.class('MovingPlatforms3D', PhysicsView3D)

MovingPlatforms.code = [[
-- Moving a kinematic platform to its target over the step gives it velocity, so friction carries what stands on it.
platform:moveTo({math.sin(time) * 2.5, 2, 0}, m.quat(), step)]]

MovingPlatforms.height = 2

function MovingPlatforms:enter()
    self:frame{
        code = MovingPlatforms.code,
        hint = 'Both platforms swing two and a half meters each way with two crates on them. The status counts the crates that each platform dropped.',
    }
    self.halves = {}
    for index = 1, 2 do
        local world = physics3d.newWorld({owner = self})
        local floor = world:addBody({type = 'static', shape = physics3d.newBox({9, 0.2, 4}), position = {0, -0.1, 0}})
        local platform = world:addBody({type = 'kinematic', shape = physics3d.newBox({2, 0.2, 2}), position = {0, MovingPlatforms.height, 0}, friction = 1})
        local half = {world = world, floor = floor, platform = platform, crates = {}, dropped = 0, offset = (index - 1.5) * 2 * PhysicsView3D.halfOffset, moved = index == 2}
        self:show(floor, {offset = half.offset})
        self:show(platform, {offset = half.offset, color = 'good'})
        self.halves[index] = half
        self:stackCrates(half)
    end
    self.still = m.quat()
    self.time = 0
    self:look({pitch = math.rad(20)})
end

-- Puts two crates on the platform where it is.
function MovingPlatforms:stackCrates(half)
    local x = half.platform.x
    for _, crate in ipairs(half.crates) do
        self:forget(crate)
        crate:destroy()
    end
    half.crates = {}
    self.crate = self.crate or physics3d.newBox({0.4, 0.4, 0.4})
    for slot = -1, 1, 2 do
        local crate = half.world:addBody({shape = self.crate, position = {x + slot * 0.4, MovingPlatforms.height + 0.3, 0}, friction = 1})
        half.crates[#half.crates + 1] = crate
        self:show(crate, {shape = self.crate, offset = half.offset})
    end
end

function MovingPlatforms:fixedUpdate(step)
    self.time = self.time + step
    local x = math.sin(self.time * 1.2) * 2.5
    for _, half in ipairs(self.halves) do
        if half.moved then
            half.platform:moveTo({x, MovingPlatforms.height, 0}, self.still, step)
        else
            half.platform.position = {x, MovingPlatforms.height, 0}
        end
        half.world:step(step)
        local fallen = 0
        for _, crate in ipairs(half.crates) do
            if crate.y < MovingPlatforms.height - 0.5 then
                fallen = fallen + 1
            end
        end
        if fallen == #half.crates then
            half.dropped = half.dropped + fallen
            self:stackCrates(half)
        end
    end
end

function MovingPlatforms:update(dt)
    MovingPlatforms.super.update(self, dt)
    self:status(string.format('Crates dropped by the platform that jumps: %d. By the platform that moves: %d.', self.halves[1].dropped, self.halves[2].dropped))
end

function MovingPlatforms:draw()
    self:compare('A platform that jumps', 'A platform moved by velocity', 4)
end

return MovingPlatforms
