-- The same sea of Gerstner waves on both sides, where a light crate of wood bobs, an iron weight sinks and a work boat with a light crate in its hold rides the waves with the floor of its hold under the water line: in the first pane the water fills the hold, so it floats the cargo off the floor of the hold, in the second an exclusion that moves with the boat keeps the water out of the hold, so the cargo rests on its floor. The person sets the height of the waves and the density of the water, drops more cargo into the holds, grabs the boats, the crates and the weights, throws balls and builds both seas again.
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')
local ui = require('haylen.ui')

local Models = require('harness.models')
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

-- The boat, the cargo and the crates are models of `content/physics-3d/water.glb`, which `tools/physics-3d/write-models.py` builds in Blender over the shapes of their bodies. The boat: a floor of ballast between two tanks of air at its ends and two thin side walls, so it floats with its floor under the water line and its tanks high above it. The parts list the size, the position and the density of each box.
Water.parts = {
    {size = {1.4, 0.1, 1}, position = {0, -0.2, 0}, density = 2500},
    {size = {0.3, 0.7, 1}, position = {-0.85, 0.1, 0}, density = 100},
    {size = {0.3, 0.7, 1}, position = {0.85, 0.1, 0}, density = 100},
    {size = {1.4, 0.4, 0.05}, position = {0, 0.05, -0.475}, density = 500},
    {size = {1.4, 0.4, 0.05}, position = {0, 0.05, 0.475}, density = 500},
}

-- The boats and the crates that float beside them, which the camera frames from above so the holds show, without the far sea around them.
Water.subject = m.box3d({-3.4, -0.6, -1.2}, {2.4, 0.8, 1.2})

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
    self.crateShape = physics3d.newBox({0.5, 0.5, 0.5}, {density = 400})
    self.weightShape = physics3d.newCylinder(0.4, 0.2, {density = 2500})
    self.looks = self:models()
    self:build()
    self:look({pitch = math.rad(45), bounds = Water.subject})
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
        local world = physics3d.world(self:nodesWorld(index))
        local boat = world:addBody({shape = self.hull, position = {1.5, 0, 0}, sleepEnabled = false})
        local cargo = world:addBody({shape = self.cargoShape, position = {1.5, 0, 0}, sleepEnabled = false})
        local light = world:addBody({shape = self.crateShape, position = {-3, 0.5, 0}, sleepEnabled = false})
        local heavy = world:addBody({shape = self.weightShape, position = {-1.5, 0.5, 0}})
        local options = {kind = 'buoyancy', position = {0, -2, 0}, size = {9, 4, 6}, linearDrag = 0.5, angularDrag = 0.05, density = self.density, waves = self:waves()}
        if index == 2 then
            options.exclusions = {{body = boat, position = Water.hold.position, size = Water.hold.size}}
        end
        local sea = world:addForceField(options)
        local bed = world:addBody({type = 'static', shape = physics3d.newBox({9, 0.2, 6}), position = {0, -4.1, 0}})
        local half = {world = world, sea = sea, boat = boat, cargo = cargo, extra = {}, pane = index, lowestFloat = math.huge, highestFloat = -math.huge, farthest = 0, samples = 0}
        self:show(bed, {pane = half.pane, color = 'ground'})
        self:showModel(light, 'crate', half.pane)
        self:showModel(heavy, 'weight', half.pane)
        self:showModel(boat, 'boat', half.pane)
        self:showModel(cargo, 'cargo', half.pane)
        self:showWater(sea, {pane = half.pane, x = -4.5, z = -3, width = 9, depth = 6, columns = 96, rows = 64})
        self:reach(world, {pane = index})
        self.halves[index] = half
    end
    self.time = 0
    self.worstTilt = 0
end

-- The model of each kind of body with the materials of its parts: the boat with a blue hull, a deck of planks and pale rails, the cargo of the holds in the yellow of the accent with a frame of wood, the light crate of wood and the iron weight.
function Water:models()
    local wood = self:material('wood')
    local looks = {
        boat = {model = Models.get('physics-3d/water', 'WorkBoat'), parts = {hull = self:material('stone'), deck = wood, rail = self:material('scenery')}},
        cargo = {model = Models.get('physics-3d/water', 'Cargo'), parts = {panel = self:material('accent'), frame = wood}},
        crate = {model = Models.get('physics-3d/water', 'FloatCrate'), parts = {panel = wood, frame = self:material('scenery')}},
        weight = {model = Models.get('physics-3d/water', 'Weight'), parts = {iron = self:material('rubber')}},
    }
    for _, look in pairs(looks) do
        look.mesh = look.model.mesh
        look.materials = Models.materials(look.model, look.parts)
    end
    return looks
end

-- Shows a body of a pane as the model of its kind.
function Water:showModel(body, kind, pane)
    local look = self.looks[kind]
    self:show(body, {pane = pane, mesh = look.mesh, materials = look.materials})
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
            self:showModel(crate, 'cargo', half.pane)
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
        string.format("local sea = world:addForceField({kind = 'buoyancy', position = {0, -2, 0}, size = {9, 4, 6}, density = %d,", self.density),
        string.format('    waves = {{direction = {1, 0}, wavelength = 8, amplitude = %.2f, steepness = 0.3}},', self.waveHeight),
        '    exclusions = {{body = boat, position = {0, 0.1, 0}, size = {1.4, 0.5, 0.9}}}})  -- The open hold has none.',
        "local material = graphics3d.newMaterial({shader = graphics3d.surfaceShader('water'), alphaMode = 'blend'})",
        'local water = renderWorld:addWater({material = material, waves = sea.waves})',
        'water.time, water.exclusions = sea.time, sea:exclusionBoxes()  -- In every frame.',
    }
    return table.concat(lines, '\n')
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
        self:checkHold('flooded', left, flooded, 'The water in the open hold floats the cargo off its floor', string.format('It floated from %s m to %s m over the floor of the hold over %d updates.', Water.meters(left.lowestFloat), Water.meters(left.highestFloat), left.samples))
        local dry = right.highestFloat < Water.slack and right.lowestFloat > -Water.slack and right.farthest < Water.hold.size[1] / 2 - Water.cargoHalf
        self:checkHold('dry', right, dry, 'The cargo rests on the floor of the dry hold', string.format('It stayed from %s m to %s m over the floor of the hold and within %s m of its middle over %d updates.', Water.meters(right.lowestFloat), Water.meters(right.highestFloat), Water.meters(right.farthest), right.samples))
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
    return string.format('Since the cargo settled, the open hold floated it from %s m to %s m over its floor and the dry hold kept it from %s m to %s m. The boats tilted %.1f degrees at most.', Water.meters(left.lowestFloat), Water.meters(left.highestFloat), Water.meters(right.lowestFloat), Water.meters(right.highestFloat), self.worstTilt)
end

-- A height in meters to the centimeter, rounded first, with its sign only when it is not zero, so a cargo that rests on its floor reads 0.00 and never -0.00.
function Water.meters(value)
    local rounded = math.floor(value * 100 + 0.5) / 100
    if rounded == 0 then
        return '0.00'
    end
    return string.format('%.2f', rounded)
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
