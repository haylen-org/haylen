-- The same sea of Gerstner waves on both sides, where a light crate bobs, a heavy one sinks and a boat with a light crate in its hold rides the waves with the floor of its hold under the water line: on the left the water fills the hold, so it floats the cargo off the floor of the hold, on the right an exclusion that moves with the boat keeps the water out of the hold, so the cargo rests on its floor.
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')
local graphics2d = require('haylen.graphics2d')

local SideView = require('categories.physics-3d.side-view')

local Water = haylen.class('Water3D', SideView)

Water.code = [[
local sea = world:addForceField({kind = 'buoyancy', position = {0, -2, 0}, size = {12, 4, 6},
    waves = {{direction = {1, 0}, wavelength = 6, amplitude = 0.3, steepness = 0.6}},
    exclusions = {{body = boat, position = {0, 0.1, 0}, size = {1.4, 0.5, 0.9}}}})
local surface, normal = sea:surface(camera.position)]]

-- The points of the line of the surface that each side draws, from one end of its water to the other.
Water.samples = 60

-- The time after which the cargo has settled in its hold, from which the test keeps the lowest and highest each cargo floats over its floor in every update, and the time from which every run checks, until the test ends, that both boats ride upright, the open hold floats its cargo off its floor and the dry hold keeps its cargo on it. A check reads extremes of at least `leastSamples` updates, so a range never stands for one moment.
Water.settleTime = 1
Water.checkTime = 1.5
Water.leastSamples = 20

-- The most that a boat may tilt and the least that the cargo of the open hold floats over its floor, while the cargo of the dry hold stays within the slack of a contact of it.
Water.maxTilt = 20
Water.leastFloat = 0.03
Water.slack = 0.03

-- Half the side of the cube of cargo.
Water.cargoHalf = 0.15

-- The boat: a floor of ballast between two tanks of air at its ends and two thin side walls, so it floats with its floor under the water line and its tanks high above it. The parts list the size, the position and the density of each box.
Water.parts = {
    {size = {1.4, 0.1, 1}, position = {0, -0.2, 0}, density = 2500},
    {size = {0.3, 0.7, 1}, position = {-0.85, 0.1, 0}, density = 100},
    {size = {0.3, 0.7, 1}, position = {0.85, 0.1, 0}, density = 100},
    {size = {1.4, 0.4, 0.05}, position = {0, 0.05, -0.475}, density = 500},
    {size = {1.4, 0.4, 0.05}, position = {0, 0.05, 0.475}, density = 500},
}

-- The hold between the tanks, from the floor up past the water line, which the exclusion of the right side keeps dry.
Water.hold = {position = {0, 0.1, 0}, size = {1.4, 0.5, 0.9}}

-- The view cuts the boat open along its length, so it draws the floor and the tanks and leaves out the side walls, which would hide the hold.
Water.drawnParts = 3

function Water:enter()
    self:frame{
        code = Water.code,
        hint = 'The line on each side is the surface of its water, which fills the open hold on the left and stays out of the dry hold on the right. The status shows the lowest and highest each cargo floated over the floor of its hold and the most that the boats tilted, the values that the checks read.',
    }
    self.scale = 60
    self.lift = 0
    self.halves = {}
    local waves = {{direction = {1, 0}, wavelength = 8, amplitude = 0.15, steepness = 0.3}, {direction = {-1, 0.3}, wavelength = 2.5, amplitude = 0.04}}
    local children = {}
    for index, part in ipairs(Water.parts) do
        children[index] = {shape = physics3d.newBox(part.size, {density = part.density}), position = part.position}
    end
    local hull = physics3d.newCompound(children)
    for index = 1, 2 do
        local world = physics3d.newWorld({owner = self})
        local boat = world:addBody({shape = hull, position = {1.5, 0, 0}, sleepEnabled = false})
        local side = Water.cargoHalf * 2
        local cargo = world:addBody({shape = physics3d.newBox({side, side, side}, {density = 200}), position = {1.5, 0, 0}, sleepEnabled = false})
        local light = world:addBody({shape = physics3d.newBox({0.5, 0.5, 0.5}, {density = 400}), position = {-3, 0.5, 0}, sleepEnabled = false})
        local heavy = world:addBody({shape = physics3d.newBox({0.4, 0.4, 0.4}, {density = 2500}), position = {-1.5, 0.5, 0}})
        local options = {kind = 'buoyancy', position = {0, -2, 0}, size = {9, 4, 6}, linearDrag = 0.5, angularDrag = 0.05, waves = waves}
        if index == 2 then
            options.exclusions = {{body = boat, position = Water.hold.position, size = Water.hold.size}}
        end
        local sea = world:addForceField(options)
        world:addBody({type = 'static', shape = physics3d.newBox({9, 0.2, 6}), position = {0, -4.1, 0}})
        self.halves[index] = {world = world, sea = sea, boat = boat, cargo = cargo, bodies = {light, heavy}, offset = (index - 1.5) * 2 * SideView.halfOffset, lowestFloat = math.huge, highestFloat = -math.huge, farthest = 0, samples = 0}
    end
    self.time = 0
    self.worstTilt = 0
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
    if self.time < Water.checkTime then
        return
    end

    -- Every check holds over the whole run, so each one settles again whenever an extreme changes.
    local first = not self.checked
    self.checked = true
    if first or tilted then
        self:check('upright', self.worstTilt < Water.maxTilt, 'Both boats ride the waves upright', string.format('They tilted %.1f degrees at most, and %d is the limit.', self.worstTilt, Water.maxTilt))
    end
    if first or moved then
        local flooded = left.samples >= Water.leastSamples and left.lowestFloat > Water.leastFloat
        self:check('flooded', flooded, 'The water in the open hold floats the cargo off its floor', string.format('It floated from %.2f m to %.2f m over the floor of the hold over %d updates.', left.lowestFloat, left.highestFloat, left.samples))
        local dry = right.samples >= Water.leastSamples and right.highestFloat < Water.slack and right.lowestFloat > -Water.slack and right.farthest < Water.hold.size[1] / 2 - Water.cargoHalf
        self:check('dry', dry, 'The cargo rests on the floor of the dry hold', string.format('It stayed from %.2f m to %.2f m over the floor of the hold and within %.2f m of its middle over %d updates.', right.lowestFloat, right.highestFloat, right.farthest, right.samples))
    end
end

-- The line of the status, from the same extremes that the checks read.
function Water:describeRun()
    local left, right = self.halves[1], self.halves[2]
    if left.samples == 0 then
        return string.format('The cargo settles in its hold. The boats tilted %.1f degrees at most.', self.worstTilt)
    end
    return string.format('Since the cargo settled, the open hold floated it from %.2f m to %.2f m over its floor and the dry hold kept it from %.2f m to %.2f m. The boats tilted %.1f degrees at most.', left.lowestFloat, left.highestFloat, right.lowestFloat, right.highestFloat, self.worstTilt)
end

-- Keeps the lowest and highest the cargo of the half floated over the floor of its hold, how far along the boat it went from the middle of the hold and how many updates it was measured in, and returns whether any extreme changed.
function Water:track(half)
    local height = self:cargoHeight(half)
    local along = (half.cargo.position - half.boat.position):dot(half.boat.rotation:rotate(m.vec3(1, 0, 0)))
    local changed = height < half.lowestFloat or height > half.highestFloat or math.abs(along) > half.farthest
    half.lowestFloat = math.min(half.lowestFloat, height)
    half.highestFloat = math.max(half.highestFloat, height)
    half.farthest = math.max(half.farthest, math.abs(along))
    half.samples = half.samples + 1
    return changed
end

-- How high the bottom of the cargo floats over the floor of the hold of its boat, along the up of the boat.
function Water:cargoHeight(half)
    local up = half.boat.rotation:rotate(m.vec3(0, 1, 0))
    local floorTop = half.boat.position + up * -0.15
    return (half.cargo.position - floorTop):dot(up) - 0.15
end

-- The surface draws as a line through the points of the water at its time, with the water under it.
function Water:drawWater(half)
    local points = {}
    for sample = 0, Water.samples do
        local x = -4.5 + 9 * sample / Water.samples
        local point = half.sea:surface(m.vec3(x, 0, 0))
        local screenX, screenY = self:project(point, half.offset)
        points[#points + 1] = {screenX, screenY}
    end
    local deep = self.lift - (-4) * self.scale
    local outline = {}
    for _, point in ipairs(points) do
        outline[#outline + 1] = point
    end
    outline[#outline + 1] = {points[#points][1], deep}
    outline[#outline + 1] = {points[1][1], deep}
    graphics2d.drawPolygon(outline, SideView.colors.water, {layer = 4})
    graphics2d.drawPolyline(points, 3, '#FF8FD0FF', false, {layer = 5})
end

-- The boat and its cargo draw over the water, so the water shows in the open hold around the cargo, and the dry hold draws as air over the water.
function Water:draw()
    self:compare('Water in the hold', 'An exclusion keeps the hold dry', -320)
    for index, half in ipairs(self.halves) do
        self:drawBodies(half.bodies, half.offset)
        self:drawWater(half)
        if index == 2 then
            local position, size = Water.hold.position, Water.hold.size
            local min = m.vec3(position[1] - size[1] / 2, position[2] - size[2] / 2, position[3] - size[3] / 2)
            local max = m.vec3(position[1] + size[1] / 2, position[2] + size[2] / 2, position[3] + size[3] / 2)
            self:drawBox(half.boat, min, max, SideView.colors.air, half.offset, 6)
        end
        for part = 1, Water.drawnParts do
            local box = Water.parts[part]
            local min = m.vec3(box.position[1] - box.size[1] / 2, box.position[2] - box.size[2] / 2, box.position[3] - box.size[3] / 2)
            local max = m.vec3(box.position[1] + box.size[1] / 2, box.position[2] + box.size[2] / 2, box.position[3] + box.size[3] / 2)
            self:drawBox(half.boat, min, max, SideView.colors.body, half.offset, 8)
        end
        local corner = m.vec3(Water.cargoHalf, Water.cargoHalf, Water.cargoHalf)
        self:drawBox(half.cargo, -corner, corner, SideView.colors.hot, half.offset, 8)
    end
end

return Water
