-- Many meshes: a meadow of tens of thousands of toys, spinning tops on the grass and gems and balls that float over it, laid out from the middle outward. Each kind is one mesh with three levels of detail, the toys turn and bob every frame from one float buffer that one call hands to the render world, and the camera draws only the toys inside its view. The panel adds and removes toys twenty thousand at a time, picks how many toys move each frame, and turns the levels of detail and the shadows of the sun on and off, so the cost of each part shows in the readout, and a tap sends a wave through the meadow.
local collections = require('haylen.collections')
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Lathe = require('categories.stress.lathe')
local Readout = require('categories.stress.readout')
local Stage3D = require('harness.stage3d')
local Tour = require('categories.stress.tour')
local shapes = require('categories.graphics-3d.shapes')

local ManyMeshes = haylen.class('ManyMeshes', Stage3D)

ManyMeshes.yaw = math.rad(-30)
ManyMeshes.pitch = math.rad(20)

ManyMeshes.start = 20000
ManyMeshes.step = 20000
ManyMeshes.maximum = 100000

-- The toys lie on a spiral of the golden angle, so they keep one spacing in meters however many there are, and the meadow grows outward as toys join it.
ManyMeshes.goldenAngle = math.pi * (3 - math.sqrt(5))
ManyMeshes.spacing = 0.95

-- A wave runs out from a tap at this speed in meters per second, this wide and this high, and fades out by this distance.
ManyMeshes.waveSpeed = 14
ManyMeshes.waveWidth = 3
ManyMeshes.waveHeight = 0.9
ManyMeshes.waveReach = 70

ManyMeshes.tints = {
    {r = 1, g = 0.45, b = 0.4, a = 1}, {r = 1, g = 0.78, b = 0.3, a = 1}, {r = 0.45, g = 0.88, b = 0.62, a = 1},
    {r = 0.45, g = 0.68, b = 1, a = 1}, {r = 0.75, g = 0.55, b = 1, a = 1}, {r = 1, g = 0.62, b = 0.45, a = 1},
}

ManyMeshes.motions = {{id = 'every', text = 'Every frame'}, {id = 'half', text = 'Half each frame'}, {id = 'still', text = 'Still'}}
ManyMeshes.names = {every = 'every toy every frame', half = 'half the toys each frame', still = 'still'}
ManyMeshes.help = {
    every = 'Every toy turns and bobs every frame, which costs the Lua work of the whole meadow.',
    half = 'Half the toys move in each frame, the other half in the next, which halves the Lua work.',
    still = 'Nothing moves and nothing is handed over, which leaves only what drawing and culling cost.',
}

-- The levels of detail of each kind of toy: the full mesh near the camera, then fewer segments below a share of the narrower side of the view.
ManyMeshes.levels = {
    top = {{segments = 24}, {segments = 10, screenSize = 0.05}, {segments = 5, screenSize = 0.015}},
    gem = {{segments = 8}, {segments = 6, screenSize = 0.04}, {segments = 4, screenSize = 0.012}},
    ball = {{segments = 20, rings = 10}, {segments = 10, rings = 6, screenSize = 0.05}, {segments = 6, rings = 4, screenSize = 0.015}},
}

-- How each kind stands: the height of its middle over the grass and how far it bobs.
ManyMeshes.kinds = {
    {name = 'top', lift = 0, bob = 0},
    {name = 'gem', lift = 0.55, bob = 0.18},
    {name = 'ball', lift = 0.6, bob = 0.12},
}

ManyMeshes.actions = {
    {name = 'more', type = 'button', bindings = {'key:equal', 'key:keypadAdd', 'button:north'}},
    {name = 'fewer', type = 'button', bindings = {'key:minus', 'key:keypadSubtract', 'button:west'}},
    {name = 'motion', type = 'button', bindings = {'key:n'}},
    {name = 'lods', type = 'button', bindings = {'key:l'}},
}

-- The profiles of the toys from the top down, in light shades that the tint of each toy colors.
function ManyMeshes.shapes()
    local wood, light, stripe = {0.62, 0.46, 0.3}, {0.92, 0.92, 0.92}, {1, 1, 1}
    local top = {{profile = {
        {0, 1, wood}, {0.06, 1, wood}, {0.06, 0.8, light}, {0.3, 0.74, light}, {0.46, 0.6, stripe},
        {0.46, 0.5, light}, {0.3, 0.3, light}, {0.05, 0.06, wood}, {0, 0, wood},
    }}}
    local gem = {{profile = {{0, 0.62, {1, 1, 1}}, {0.2, 0.62, {0.86, 0.86, 0.86}}, {0.36, 0.48, {0.7, 0.7, 0.7}}, {0.36, 0.42, {0.6, 0.6, 0.6}}, {0, 0, {0.6, 0.6, 0.6}}}, center = {0, -0.3, 0}}}
    local ball = {{profile = function(rings)
        return Lathe.ball(0.32, rings, function(band) return band % 2 == 0 and {1, 1, 1} or {0.55, 0.55, 0.55} end)
    end}}
    return {top = top, gem = gem, ball = ball}
end

ManyMeshes.code = [[
local top = graphics3d.newMesh({positions = p, normals = n, colors = c, indices = i, lods = {{screenSize = 0.05, submeshes = {middle}}, {screenSize = 0.015, submeshes = {far}}}})
toys[index] = world:add({mesh = top, materials = {plastic}, tint = coral})
buffer[base + 1], buffer[base + 3], buffer[base + 9], buffer[base + 11] = c, -s, s, c  -- Turned around y.
world:setTransforms(toys, buffer)  -- 20,000 toys, 16 floats each.
print(debug.stats().rendering.instances3D, debug.stats().rendering.culled3D)]]

function ManyMeshes:enter()
    local world = self:renderWorld()
    world:add({mesh = shapes.floor(680), materials = {graphics3d.newMaterial({baseColor = {r = 0.36, g = 0.6, b = 0.32, a = 1}, roughness = 0.95})}, castsShadows = false})
    self.materials = {
        top = graphics3d.newMaterial({roughness = 0.45}),
        gem = graphics3d.newMaterial({roughness = 0.15}),
        ball = graphics3d.newMaterial({roughness = 0.55}),
    }
    self.meshes, self.flatMeshes = {}, {}
    for name, shape in pairs(ManyMeshes.shapes()) do
        local levels = ManyMeshes.levels[name]
        self.meshes[name] = Lathe.mesh(shape, levels, 'stress-' .. name)
        self.flatMeshes[name] = Lathe.mesh(shape, {levels[1]}, 'stress-' .. name .. '-one-level')
    end

    self.random = m.random(5)
    self.buffer = collections.newFloatBuffer(16 * ManyMeshes.maximum)
    self.toys = {}
    self.places = {x = {}, z = {}, phase = {}, spin = {}, scale = {}, lift = {}, bob = {}}
    self.motion = 'every'
    self.useLods = true
    self.clock = 0
    self.frameIndex = 0
    self:addToys(ManyMeshes.start)
    self.orbit:frame(m.box({-22, 0, -22}, {22, 1.5, 22}))

    self.readout = Readout(self, {
        {id = 'toys', label = 'Toys'},
        {id = 'drawn', label = 'Toys drawn'},
        {id = 'culled', label = 'Toys outside the view'},
        {id = 'motionTime', label = 'Motion in Lua'},
        {id = 'placingTime', label = 'Placing in one call'},
    })
    self:frame({
        hint = 'Plus and minus or the north and west buttons add and remove toys, N changes the motion and L turns the levels of detail on and off. Far toys draw with fewer faces, and the toys behind the camera are never drawn.',
        act = 'Send a wave through the toys',
        actions = ManyMeshes.actions,
        controls = {
            self.readout.node,
            ui.divider{},
            ui.row{wrap = true, gap = 12,
                ui.button{id = 'add', text = 'Add ' .. Readout.count(ManyMeshes.step), variant = 'primary', grow = 1, onClick = function() self:addToys(ManyMeshes.step) end},
                ui.button{id = 'remove', text = 'Remove ' .. Readout.count(ManyMeshes.step), grow = 1, onClick = function() self:removeToys(ManyMeshes.step) end},
            },
            ui.label{text = 'Motion', font = 'caption', color = 'textMuted'},
            ui.segmentedControl{id = 'motion', items = ManyMeshes.motions, selected = 'every', onChange = function(event) self:setMotion(event.value) end},
            ui.label{id = 'motionHelp', text = ManyMeshes.help.every, font = 'caption'},
            ui.toggle{id = 'lods', text = 'Levels of detail', checked = true, onChange = function(event) self:setLods(event.checked) end},
            ui.toggle{id = 'shadows', text = 'Shadows of the sun', checked = true, onChange = function(event) self:setShadows(event.checked) end},
        },
    })
    self:showCode()
    if Tour.wanted(self) then
        Tour(self, self:tourSteps())
    end
end

-- The steps of the tour of the automatic run: more toys, every motion, the levels of detail off and on, the most toys, a wave and fewer toys.
function ManyMeshes:tourSteps()
    local function step(change)
        return function()
            change()
            return string.format('%s toys, %s, levels of detail %s', Readout.count(#self.toys), ManyMeshes.names[self.motion], self.useLods and 'on' or 'off')
        end
    end
    return {
        step(function() end),
        step(function() self:addToys(ManyMeshes.step) end),
        step(function() self:setMotion('half') end),
        step(function() self:setMotion('still') end),
        step(function() self:setLods(false) end),
        step(function() self:setLods(true) end),
        step(function() self:addToys(ManyMeshes.maximum) end),
        step(function() self:setMotion('every') end),
        step(function() self:startWave(0, 0) end),
        step(function() self:removeToys(ManyMeshes.maximum - ManyMeshes.start) end),
    }
end

-- Adds toys at the next places of the spiral, up to the most the test holds, each with its own turn, speed, size and tint.
function ManyMeshes:addToys(count)
    local world, buffer, places, random = self:renderWorld(), self.buffer, self.places, self.random
    local first = #self.toys + 1
    local last = math.min(ManyMeshes.maximum, #self.toys + count)
    for index = first, last do
        local kind = ManyMeshes.kinds[(index - 1) % #ManyMeshes.kinds + 1]
        local radius = ManyMeshes.spacing * math.sqrt(index - 0.5)
        local angle = index * ManyMeshes.goldenAngle
        places.x[index], places.z[index] = math.cos(angle) * radius, math.sin(angle) * radius
        places.phase[index] = random:range(0, math.pi * 2)
        places.spin[index] = random:range(0.4, 1.6) * (random:chance(0.5) and 1 or -1)
        places.scale[index] = random:range(0.8, 1.25)
        places.lift[index], places.bob[index] = kind.lift, kind.bob
        local tint = ManyMeshes.tints[random:integer(1, #ManyMeshes.tints)]
        self.toys[index] = world:add({mesh = self:meshOf(kind.name), materials = {self.materials[kind.name]}, tint = tint})

        local base = (index - 1) * 16
        buffer[base + 6], buffer[base + 16] = places.scale[index], 1
        buffer[base + 13], buffer[base + 15] = places.x[index], places.z[index]
    end
    self:write(first, last, 1)
    world:setTransforms(self.toys, buffer)
    self:showCode()
end

-- Removes the toys added last, so the meadow shrinks toward its middle.
function ManyMeshes:removeToys(count)
    local world = self:renderWorld()
    for index = #self.toys, math.max(1, #self.toys - count + 1), -1 do
        world:remove(self.toys[index])
        self.toys[index] = nil
    end
    self:showCode()
end

function ManyMeshes:meshOf(name)
    return self.useLods and self.meshes[name] or self.flatMeshes[name]
end

function ManyMeshes:setMotion(mode)
    self.motion = mode
    self.readout:set('motion', 'selected', mode)
    self.readout:show('motionHelp', ManyMeshes.help[mode])
    self:showCode()
end

function ManyMeshes:nextMotion()
    for index, item in ipairs(ManyMeshes.motions) do
        if item.id == self.motion then
            self:setMotion(ManyMeshes.motions[index % #ManyMeshes.motions + 1].id)
            return
        end
    end
end

-- Gives every toy the mesh with levels of detail or the mesh of one level.
function ManyMeshes:setLods(enabled)
    self.useLods = enabled
    self.readout:set('lods', 'checked', enabled)
    for index, toy in ipairs(self.toys) do
        toy.mesh = self:meshOf(ManyMeshes.kinds[(index - 1) % #ManyMeshes.kinds + 1].name)
    end
    self:showCode()
end

function ManyMeshes:setShadows(enabled)
    self.orbit.panes[1].sun.castsShadows = enabled
end

function ManyMeshes:startWave(x, z)
    self.wave = {x = x, z = z, age = 0, front = 0, fade = 1}
end

-- A tap or the action button sends a wave out from the point of the grass under it.
function ManyMeshes:act(ray)
    local hit = ray:cast(m.planeFromPoint(m.vec3(0, 1, 0), m.vec3(0, 0, 0)))
    if hit then
        self:startWave(hit.point.x, hit.point.z)
    end
end

-- Moves the toys of every frame, or every other toy in turn, and lifts those that the ring of the wave passes. Returns whether any matrix changed.
function ManyMeshes:move(dt)
    local wave = self.wave
    if self.motion ~= 'still' then
        self.clock = self.clock + dt
    elseif not wave then
        return false
    end
    if wave then
        wave.age = wave.age + dt
        wave.front = wave.age * ManyMeshes.waveSpeed
        wave.fade = 1 - wave.front / ManyMeshes.waveReach
        if wave.fade <= 0 then
            self.wave = nil
        end
    end
    if self.motion == 'half' then
        self.frameIndex = self.frameIndex + 1
        self:write(self.frameIndex % 2 + 1, #self.toys, 2)
    else
        self:write(1, #self.toys, 1)
    end
    return true
end

-- Writes the turn, the size and the height of the toys from `first` to `last`, every `stride` of them, at the time of the clock into their 16 floats each, a matrix by columns that turns around y.
function ManyMeshes:write(first, last, stride)
    local places, buffer, clock, wave = self.places, self.buffer, self.clock, self.wave
    local xs, zs, phases, spins, scales, lifts, bobs = places.x, places.z, places.phase, places.spin, places.scale, places.lift, places.bob
    local cos, sin, sqrt, abs = math.cos, math.sin, math.sqrt, math.abs
    local width, height = ManyMeshes.waveWidth, ManyMeshes.waveHeight
    for index = first, last, stride do
        local base = (index - 1) * 16
        local angle = phases[index] + clock * spins[index]
        local size = scales[index]
        local c, s = cos(angle) * size, sin(angle) * size
        buffer[base + 1], buffer[base + 3], buffer[base + 9], buffer[base + 11] = c, -s, s, c
        local y = lifts[index] + bobs[index] * sin(clock * 2.2 + phases[index])
        if wave then
            local dx, dz = xs[index] - wave.x, zs[index] - wave.z
            local off = abs(sqrt(dx * dx + dz * dz) - wave.front)
            if off < width then
                y = y + height * wave.fade * (0.5 + 0.5 * cos(off / width * math.pi))
            end
        end
        buffer[base + 14] = y
    end
end

-- The card follows the count of toys, the motion and the levels of detail on screen.
function ManyMeshes:showCode()
    local lines = {}
    if self.useLods then
        lines[1] = 'local top = graphics3d.newMesh({positions = p, normals = n, colors = c, indices = i, lods = {{screenSize = 0.05, submeshes = {middle}}, {screenSize = 0.015, submeshes = {far}}}})'
    else
        lines[1] = 'local top = graphics3d.newMesh({positions = p, normals = n, colors = c, indices = i})  -- One level only.'
    end
    lines[2] = 'toys[index] = world:add({mesh = top, materials = {plastic}, tint = coral})'
    if self.motion == 'still' then
        lines[3] = '-- Still: no matrix changes, so nothing is handed over.'
    else
        lines[3] = 'buffer[base + 1], buffer[base + 3], buffer[base + 9], buffer[base + 11] = c, -s, s, c  -- Turned around y.'
    end
    lines[4] = string.format('world:setTransforms(toys, buffer)  -- %s toys, 16 floats each.', Readout.count(#self.toys))
    lines[5] = 'print(debug.stats().rendering.instances3D, debug.stats().rendering.culled3D)'
    self:setCode(table.concat(lines, '\n'))
end

function ManyMeshes:update(dt)
    ManyMeshes.super.update(self, dt)
    if input.pressed('more') then
        self:addToys(ManyMeshes.step)
    end
    if input.pressed('fewer') then
        self:removeToys(ManyMeshes.step)
    end
    if input.pressed('motion') then
        self:nextMotion()
    end
    if input.pressed('lods') then
        self:setLods(not self.useLods)
    end

    debugging.beginScope('motion')
    local moved = self:move(dt)
    debugging.endScope()
    debugging.beginScope('placing')
    if moved then
        self:renderWorld():setTransforms(self.toys, self.buffer)
    end
    debugging.endScope()

    if self.readout:update(dt) then
        local readout = self.readout
        local rendering = readout.stats.rendering
        readout:show('toys', Readout.count(#self.toys))
        readout:show('drawn', Readout.count(rendering.instances3D or 0))
        readout:show('culled', Readout.count(rendering.culled3D or 0))
        readout:show('motionTime', Readout.milliseconds(Readout.scope('motion')))
        readout:show('placingTime', Readout.milliseconds(Readout.scope('placing')))
        self:status(string.format('%s toys, %s drawn and %s outside the view, %s, at %.0f frames per second.', Readout.count(#self.toys), Readout.count(rendering.instances3D or 0), Readout.count(rendering.culled3D or 0), ManyMeshes.names[self.motion], readout.stats.frame.fps))
    end
end

return ManyMeshes
