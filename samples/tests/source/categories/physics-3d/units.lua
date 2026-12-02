-- The same crate dropped in two worlds: on the left the scene was built in centimeters, so the crate is a hundred units wide and falls from five hundred units, ten times slower than a real crate, while on the right it is one meter wide and falls from five meters, as a real crate does, because every distance of 3D physics is in meters.
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')

local PhysicsView3D = require('categories.physics-3d.physics-view')

local Units = haylen.class('Units3D', PhysicsView3D)

Units.code = [[
-- Distances are in meters, so a crate one meter wide falls as a real crate does.
local crate = world:addBody({shape = physics3d.newBox({1, 1, 1}), position = {0, 5, 0}})
-- A scene built in centimeters falls ten times slower, as if it were a hundred times bigger.]]

function Units:enter()
    self:frame{
        code = Units.code,
        hint = 'Both sides draw their crate at the same size on the screen. Each crate starts over a second after it lands, and the status shows how long each one fell.',
    }
    self.halves = {}
    for index, unit in ipairs({100, 1}) do
        local world = physics3d.newWorld({owner = self})
        local floor = world:addBody({type = 'static', shape = physics3d.newBox({8 * unit, 0.2 * unit, 4 * unit}), position = {0, -0.1 * unit, 0}})
        local crate = world:addBody({shape = physics3d.newBox({unit, unit, unit}), position = {0, 5 * unit, 0}})
        -- Each half draws its world at a scale that shows its crate at the same size.
        local offset = (index - 1.5) * 2 * PhysicsView3D.halfOffset
        self:show(floor, {offset = offset, scale = 1 / unit})
        self:show(crate, {offset = offset, scale = 1 / unit, color = 'hot'})
        self.halves[index] = {world = world, crate = crate, unit = unit, clock = 0, fall = nil, landed = nil}
    end
    self:look({pitch = math.rad(14)})
end

-- A crate lands once its bottom reaches a tenth of its size above the floor, and starts over a second later.
function Units:fixedUpdate(step)
    for _, half in ipairs(self.halves) do
        half.world:step(step)
        half.clock = half.clock + step
        local unit = half.unit
        if not half.landed and half.crate.y < 0.6 * unit then
            half.landed = half.clock
            half.fall = half.clock
        end
        if half.landed and half.clock > half.landed + 1 then
            half.crate.position = {0, 5 * unit, 0}
            half.crate.linearVelocity = {0, 0, 0}
            half.crate.angularVelocity = {0, 0, 0}
            half.clock, half.landed = 0, nil
        end
    end
end

function Units:update(dt)
    Units.super.update(self, dt)
    local left, right = self.halves[1], self.halves[2]
    self:status(string.format('The crate in centimeters fell for %s. The crate in meters fell for %s.', left.fall and string.format('%.2f s', left.fall) or 'a while yet', right.fall and string.format('%.2f s', right.fall) or 'a while yet'))
end

function Units:draw()
    self:compare('Built in centimeters', 'Built in meters', 6.5)
end

return Units
