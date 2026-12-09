-- The same sea of Gerstner waves on both sides, where a light crate bobs, a heavy one sinks and a boat with a light crate in its hold rides the waves with the floor of its hold under the water line: in the first pane the water fills the hold, so it floats the cargo off the floor of the hold, in the second an exclusion that moves with the boat keeps the water out of the hold, so the cargo rests on its floor. The person sets the height of the waves and the density of the water, drops more cargo into the holds, grabs the boats and the crates, throws balls and builds both seas again.
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')
local ui = require('haylen.ui')

local PhysicsView3D = require('categories.physics-3d.physics-view')

local Water = haylen.class('Water3D', PhysicsView3D)

Water.panes = 2

-- The time after which the cargo has settled in its hold, from which the test keeps the lowest and highest each cargo floats over its floor in every update, and the time from which a run that the person leaves alone checks, until the person changes the scene, that both boats ride upright, the open hold floats its cargo off its floor and the dry hold keeps its cargo on it. A check reads extremes of at least `leastSamples` updates, so a range never stands for one moment.
Water.settleTime = 1
Water.checkTime = 1.5
Water.leastSamples = 20

-- The most that a boat may tilt and the least that the cargo of the open hold floats over its floor, while the cargo of the dry hold stays within the slack of a contact of it.
Water.maxTilt = 20
Water.leastFloat = 0.03
Water.slack = 0.03

-- Half the side of the cube of cargo, and the most crates of cargo that the person drops into each hold.
Water.cargoHalf = 0.15
Water.maxCargo = 4

-- The boat: a floor of ballast between two tanks of air at its ends and two thin side walls, so it floats with its floor under the water line and its tanks high above it. The parts list the size, the position and the density of each box.
Water.parts = {
    {size = {1.4, 0.1, 1}, position = {0, -0.2, 0}, density = 2500},
    {size = {0.3, 0.7, 1}, position = {-0.85, 0.1, 0}, density = 100},
    {size = {0.3, 0.7, 1}, position = {0.85, 0.1, 0}, density = 100},
    {size = {1.4, 0.4, 0.05}, position = {0, 0.05, -0.475}, density = 500},
    {size = {1.4, 0.4, 0.05}, position = {0, 0.05, 0.475}, density = 500},
}

-- The hold between the tanks, from the floor up past the water line, which the exclusion of the second world keeps dry.
Water.hold = {position = {0, 0.1, 0}, size = {1.4, 0.5, 0.9}}

function Water:enter()
    self.waveHeight = 0.15
    self.density = 1000
    local children = {}
    for index, part in ipairs(Water.parts) do
        children[index] = {shape = physics3d.newBox(part.size, {density = part.density}), position = part.position}
    end
    self.hull = physics3d.newCompound(children)
    self.cargoShape = physics3d.newBox({Water.cargoHalf * 2, Water.cargoHalf * 2, Water.cargoHalf * 2}, {density = 200})
    self:build()
    self:frame{
        code = self:source(),
        hint = 'The water fills the open hold of one boat and stays out of the dry hold of the other. Raise the waves, make the water lighter to sink the boats or heavier to lift them, and drop more cargo into the holds. Drag to look into the holds from above. Press and drag a body, or hold the action button over it, to grab and throw it.',
        controls = {
            ui.formField{label = 'Height of the waves in meters', ui.slider{id = 'waves', min = 0, max = 0.4, step = 0.05, value = self.waveHeight, showValue = true, decimals = 2, onChange = function(event) self:setWaveHeight(event.value) end}},
            ui.formField{label = 'Density of the water in kilograms a cubic meter', ui.slider{id = 'density', min = 300, max = 1500, step = 50, value = self.density, showValue = true, decimals = 0, onChange = function(event) self:setDensity(event.value) end}},
            ui.button{id = 'cargo', text = 'Drop cargo into the holds', onClick = function() self:dropCargo() end},
            ui.button{id = 'build', text = 'Build again', onClick = function() self:build() end},
        },
    }
end

-- Builds both seas again with the values of the controls.
function Water:build()
    for _, half in ipairs(self.halves or {}) do
        half.world:destroy()
    end
    self:clear()
    self.halves = {}
    for index = 1, 2 do
        local world = physics3d.newWorld({owner = self})
        local boat = world:addBody({shape = self.hull, position = {1.5, 0, 0}, sleepEnabled = false})
        local cargo = world:addBody({shape = self.cargoShape, position = {1.5, 0, 0}, sleepEnabled = false})
        local light = world:addBody({shape = physics3d.newBox({0.5, 0.5, 0.5}, {density = 400}), position = {-3, 0.5, 0}, sleepEnabled = false})
        local heavy = world:addBody({shape = physics3d.newBox({0.4, 0.4, 0.4}, {density = 2500}), position = {-1.5, 0.5, 0}})
        local options = {kind = 'buoyancy', position = {0, -2, 0}, size = {9, 4, 6}, linearDrag = 0.5, angularDrag = 0.05, density = self.density, waves = self:waves()}
        if index == 2 then
            options.exclusions = {{body = boat, position = Water.hold.position, size = Water.hold.size}}
        end
        local sea = world:addForceField(options)
        local bed = world:addBody({type = 'static', shape = physics3d.newBox({9, 0.2, 6}), position = {0, -4.1, 0}})
        local half = {world = world, sea = sea, boat = boat, cargo = cargo, extra = {}, pane = index, lowestFloat = math.huge, highestFloat = -math.huge, farthest = 0, samples = 0}
        self:showAll({bed, light, heavy}, {pane = half.pane})
        self:show(boat, {shape = self.hull, pane = half.pane})
        self:show(cargo, {pane = half.pane, color = 'accent'})
        self:showWater(sea, {pane = half.pane, x = -4.5, z = -3, width = 9, depth = 6, columns = 64, rows = 33, carve = index == 2 and function(positions) self:dryHold(half, positions) end or nil})
        self:reach(world, {pane = index})
        self.halves[index] = half
    end
    self.time = 0
    self.worstTilt = 0
end

-- The waves of the sea, a long swell of the height of the control and a short ripple a quarter as high.
function Water:waves()
    return {{direction = {1, 0}, wavelength = 8, amplitude = self.waveHeight, steepness = 0.3}, {direction = {-1, 0.3}, wavelength = 2.5, amplitude = self.waveHeight * 0.27}}
end

function Water:setWaveHeight(value)
    self.waveHeight = value
    for _, half in ipairs(self.halves) do
        half.sea.waves = self:waves()
    end
    self:changed()
end

function Water:setDensity(value)
    self.density = value
    for _, half in ipairs(self.halves) do
        half.sea.density = value
    end
    self:changed()
end

-- Drops a crate of cargo over the hold of each boat, up to the most that a hold takes.
function Water:dropCargo()
    for _, half in ipairs(self.halves) do
        if #half.extra < Water.maxCargo then
            local above = half.boat.position + half.boat.rotation:rotate(m.vec3((math.random() - 0.5) * 0.6, 1, 0))
            local crate = half.world:addBody({shape = self.cargoShape, position = above, sleepEnabled = false})
            half.extra[#half.extra + 1] = crate
            self:show(crate, {shape = self.cargoShape, pane = half.pane, color = 'accent'})
        end
    end
    self:changed()
end

function Water:changed()
    self.tuned = true
    self:setCode(self:source())
end

-- The calls of the sea on the right with the values of the controls.
function Water:source()
    local lines = {
        "local sea = world:addForceField({kind = 'buoyancy', position = {0, -2, 0}, size = {9, 4, 6},",
        '    exclusions = {{body = boat, position = {0, 0.1, 0}, size = {1.4, 0.5, 0.9}}}})',
        string.format('sea.density = %d', self.density),
        string.format('sea.waves = {{direction = {1, 0}, wavelength = 8, amplitude = %.2f, steepness = 0.3}}', self.waveHeight),
        '-- On the left the sea has no exclusion, so the water fills the open hold.',
    }
    return table.concat(lines, '\n')
end

-- The exclusion keeps the water out of the dry hold, so the surface over the hold sinks to the floor of the hold, where the water would stand if the hold had no walls.
function Water:dryHold(half, positions)
    local boat = half.boat
    local turn = boat.rotation
    local back = turn:inverse()
    local hold, size = Water.hold.position, Water.hold.size
    local center = half.sea.position
    for at = 1, #positions, 3 do
        local point = m.vec3(positions[at] + center.x, positions[at + 1] + center.y + half.sea.size.y * 0.5, positions[at + 2] + center.z)
        local inside = back:rotate(point - boat.position)
        if math.abs(inside.x - hold[1]) <= size[1] / 2 and math.abs(inside.z - hold[3]) <= size[3] / 2 and inside.y > hold[2] - size[2] / 2 then
            local floor = boat.position + turn:rotate(m.vec3(inside.x, hold[2] - size[2] / 2, inside.z))
            positions[at + 1] = floor.y - center.y - half.sea.size.y * 0.5
        end
    end
end

function Water:fixedUpdate(step)
    for _, half in ipairs(self.halves) do
        half.world:step(step)
    end
end

-- The status and the checks read the same extremes: the worst tilt of both boats since the start and the range of each cargo over its floor since it settled.
function Water:update(dt)
    Water.super.update(self, dt)
    local left, right = self.halves[1], self.halves[2]
    self.time = self.time + dt
    local tilted = false
    for _, half in ipairs(self.halves) do
        local tilt = math.deg(math.acos(math.min(1, half.boat.rotation:rotate(m.vec3(0, 1, 0)).y)))
        if tilt > self.worstTilt then
            self.worstTilt = tilt
            tilted = true
        end
    end
    local moved = false
    if self.time >= Water.settleTime then
        local movedLeft = self:track(left)
        local movedRight = self:track(right)
        moved = movedLeft or movedRight
    end
    self:status(self:describeRun())
    if self.time < Water.checkTime or self.tuned or self.touched then
        return
    end

    -- Every check holds over the whole run, so each one settles again whenever an extreme changes.
    local first = not self.checked
    self.checked = true
    if first or tilted then
        self:check('upright', self.worstTilt < Water.maxTilt, 'Both boats ride the waves upright', string.format('They tilted %.1f degrees at most, and %d is the limit.', self.worstTilt, Water.maxTilt))
    end
    if first or moved then
        local flooded = left.lowestFloat > Water.leastFloat
        self:checkHold('flooded', left, flooded, 'The water in the open hold floats the cargo off its floor', string.format('It floated from %.2f m to %.2f m over the floor of the hold over %d updates.', left.lowestFloat, left.highestFloat, left.samples))
        local dry = right.highestFloat < Water.slack and right.lowestFloat > -Water.slack and right.farthest < Water.hold.size[1] / 2 - Water.cargoHalf
        self:checkHold('dry', right, dry, 'The cargo rests on the floor of the dry hold', string.format('It stayed from %.2f m to %.2f m over the floor of the hold and within %.2f m of its middle over %d updates.', right.lowestFloat, right.highestFloat, right.farthest, right.samples))
    end
end

-- Settles the check of a hold once its cargo was measured in the updates that the check needs, and keeps it waiting before that, since a slow device reaches the time of the checks with fewer.
function Water:checkHold(key, half, passed, name, detail)
    if half.samples < Water.leastSamples then
        self:wait(key, name, detail)
        return
    end
    self:check(key, passed, name, detail)
end

-- The line of the status, from the same extremes that the checks read.
function Water:describeRun()
    local left, right = self.halves[1], self.halves[2]
    if left.samples == 0 then
        return string.format('The cargo settles in its hold. The boats tilted %.1f degrees at most.', self.worstTilt)
    end
    return string.format('Since the cargo settled, the open hold floated it from %.2f m to %.2f m over its floor and the dry hold kept it from %.2f m to %.2f m. The boats tilted %.1f degrees at most.', left.lowestFloat, left.highestFloat, right.lowestFloat, right.highestFloat, self.worstTilt)
end

-- Keeps the lowest and highest the cargo of the half floated over the floor of its hold, how far along the boat it went from the middle of the hold and how many updates it was measured in, and returns whether any extreme changed or the updates just reached the least that the checks need, since a slow device reaches the time of the checks with fewer.
function Water:track(half)
    local height = self:cargoHeight(half)
    local along = (half.cargo.position - half.boat.position):dot(half.boat.rotation:rotate(m.vec3(1, 0, 0)))
    local changed = height < half.lowestFloat or height > half.highestFloat or math.abs(along) > half.farthest
    half.lowestFloat = math.min(half.lowestFloat, height)
    half.highestFloat = math.max(half.highestFloat, height)
    half.farthest = math.max(half.farthest, math.abs(along))
    half.samples = half.samples + 1
    return changed or half.samples == Water.leastSamples
end

-- How high the bottom of the cargo floats over the floor of the hold of its boat, along the up of the boat.
function Water:cargoHeight(half)
    local up = half.boat.rotation:rotate(m.vec3(0, 1, 0))
    local floorTop = half.boat.position + up * -0.15
    return (half.cargo.position - floorTop):dot(up) - 0.15
end

function Water:draw()
    self:compare('Water in the hold', 'An exclusion keeps the hold dry')
end

return Water
