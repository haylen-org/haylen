-- Many lights: a toy town at night where up to a thousand lanterns float through the streets, point lights that drift on circles of their own and spot lights that hang over the roofs and sweep the ground, each with a glowing bulb. The view splits what its camera sees into clusters and lights each surface with the lanterns of its cluster alone, and it takes at most 128 lights, keeping those that shine strongest at the camera and cutting the rest. The panel sets the count, the kind and the reach of the lanterns and stops them, and a tap calls them to a point of the town, so the readout shows the lights that the view takes and cuts and what the frame costs.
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

local ManyLights = haylen.class('ManyLights', Stage3D)

ManyLights.yaw = math.rad(-35)
ManyLights.pitch = math.rad(38)

ManyLights.maximum = 1000
ManyLights.counts = {{id = '50', text = '50'}, {id = '200', text = '200'}, {id = '500', text = '500'}, {id = '1000', text = '1,000'}}
ManyLights.kinds = {{id = 'point', text = 'Points'}, {id = 'spot', text = 'Spots'}, {id = 'both', text = 'Both'}}
ManyLights.kindNames = {point = 'point lights', spot = 'spot lights', both = 'point and spot lights'}

-- The town spans this many meters from its middle, its houses stand on a grid of this spacing, and the spot lights hang at this height.
ManyLights.extent = 36
ManyLights.block = 12
ManyLights.spotHeight = 5

-- The brightness of each kind in candela, and the cone of the spot lights in radians.
ManyLights.pointIntensity = 6
ManyLights.spotIntensity = 30
ManyLights.innerCone = 0.3
ManyLights.outerCone = 0.6

-- The lanterns that a tap calls gather around the point for this many seconds, then drift home.
ManyLights.callTime = 6

ManyLights.colors = {
    {r = 1, g = 0.72, b = 0.36, a = 1}, {r = 1, g = 0.5, b = 0.3, a = 1}, {r = 1, g = 0.86, b = 0.5, a = 1},
    {r = 0.5, g = 0.8, b = 1, a = 1}, {r = 0.62, g = 1, b = 0.66, a = 1}, {r = 0.9, g = 0.56, b = 1, a = 1},
}

ManyLights.houseColors = {{r = 0.86, g = 0.8, b = 0.7, a = 1}, {r = 0.7, g = 0.78, b = 0.88, a = 1}, {r = 0.92, g = 0.72, b = 0.62, a = 1}, {r = 0.76, g = 0.86, b = 0.72, a = 1}}

ManyLights.code = [[
for index = 1, 200 do
    lights[index] = world:addLight({type = index % 2 == 0 and 'spot' or 'point', range = 5.0, color = colors[index % 6 + 1]})
end
lights[index].position = m.vec3(x, y, z)  -- Each light moves on its own circle.
print(debug.stats().rendering.lights3D, debug.stats().rendering.lightsCut3D)]]

ManyLights.actions = {
    {name = 'more', type = 'button', bindings = {'key:equal', 'key:keypadAdd', 'button:north'}},
    {name = 'fewer', type = 'button', bindings = {'key:minus', 'key:keypadSubtract', 'button:west'}},
    {name = 'kind', type = 'button', bindings = {'key:k'}},
    {name = 'drift', type = 'button', bindings = {'key:m'}},
}

function ManyLights:enter()
    local world = self:renderWorld()
    local pane = self.orbit.panes[1]
    pane.sun.intensity = 0.06
    pane.sun.castsShadows = false
    pane.sky.intensity = 0.05
    world:add({mesh = shapes.floor(ManyLights.extent * 2 + 16), materials = {graphics3d.newMaterial({baseColor = {r = 0.5, g = 0.52, b = 0.56, a = 1}, roughness = 0.85})}, castsShadows = false})
    self:buildTown(world)

    self.bulb = Lathe.mesh({{profile = function(rings) return Lathe.ball(1, rings, function() return {1, 1, 1} end) end}}, {{segments = 10, rings = 6}, {segments = 6, rings = 4, screenSize = 0.01}}, 'stress-bulb')
    self.glow = graphics3d.newMaterial({model = 'unlit'})
    self.random = m.random(17)
    self.lanterns = {}
    self.bulbs = {}
    self.bulbBuffer = collections.newFloatBuffer(16 * ManyLights.maximum)
    self.kind = 'both'
    self.range = 5
    self.drifting = true
    self.clock = 0
    self.callAge = ManyLights.callTime
    self.lure = m.vec3(0, 0, 0)
    self:setCount(200)
    self.orbit:frame(m.box({-ManyLights.extent, 0, -ManyLights.extent}, {ManyLights.extent, 4, ManyLights.extent}))

    self.readout = Readout(self, {
        {id = 'lanterns', label = 'Lights in the world'},
        {id = 'taken', label = 'Lights the view takes'},
        {id = 'cut', label = 'Lights the view cuts'},
        {id = 'driftTime', label = 'Moving the lights in Lua'},
    })
    self:frame({
        hint = 'Plus and minus or the north and west buttons change the count, K changes the kind and M stops and starts the lanterns. Each surface reads only the lanterns of its cluster, and a view takes at most 128 lights, so the farthest and dimmest lanterns go dark once more than that reach the view.',
        act = 'Call the lanterns to a point',
        actions = ManyLights.actions,
        controls = {
            self.readout.node,
            ui.divider{},
            ui.label{text = 'Lanterns', font = 'caption', color = 'textMuted'},
            ui.segmentedControl{id = 'count', items = ManyLights.counts, selected = '200', onChange = function(event) self:setCount(tonumber(event.value)) end},
            ui.label{text = 'Kind', font = 'caption', color = 'textMuted'},
            ui.segmentedControl{id = 'kind', items = ManyLights.kinds, selected = 'both', onChange = function(event) self:setKind(event.value) end},
            ui.formField{label = 'Reach in meters', ui.slider{id = 'range', min = 2, max = 10, step = 0.5, value = self.range, showValue = true, decimals = 1, onChange = function(event) self:setRange(event.value) end}},
            ui.toggle{id = 'drift', text = 'Lanterns move', checked = true, onChange = function(event) self:setDrifting(event.checked) end},
        },
    })
    self:showCode()
    if Tour.wanted(self) then
        Tour(self, self:tourSteps())
    end
end

-- The steps of the tour of the automatic run: every count and kind, a short and a long reach, still lanterns and a call.
function ManyLights:tourSteps()
    local function step(change)
        return function()
            change()
            return string.format('%s %s with a reach of %.1f m', Readout.count(#self.lanterns), ManyLights.kindNames[self.kind], self.range)
        end
    end
    return {
        step(function() end),
        step(function() self:setCount(500) end),
        step(function() self:setCount(1000) end),
        step(function() self:setKind('point') end),
        step(function() self:setKind('spot') end),
        step(function() self:setRange(10) end),
        step(function() self:setDrifting(false) end),
        step(function() self:call(m.vec3(6, 0, -6)) end),
        step(function() self:setRange(2) end),
        step(function() self:setCount(50) end),
    }
end

-- Rows of houses with pyramid roofs along the streets of the town, placed once from one float buffer.
function ManyLights:buildTown(world)
    local box = shapes.box(1)
    local roof = Lathe.mesh({{profile = {{0, 1, {1, 1, 1}}, {math.sqrt(2) / 2, 0, {1, 1, 1}}}}}, {{segments = 4}}, 'stress-roof')
    local roofMaterial = graphics3d.newMaterial({baseColor = {r = 0.66, g = 0.3, b = 0.26, a = 1}, roughness = 0.7})
    local walls = {}
    for index, color in ipairs(ManyLights.houseColors) do
        walls[index] = graphics3d.newMaterial({baseColor = color, roughness = 0.8})
    end
    local random = m.random(3)
    local parts, places = {}, {}
    local steps = math.floor(ManyLights.extent / ManyLights.block)
    for row = -steps, steps do
        for column = -steps, steps do
            if (row + column) % 2 == 0 then
                local width, depth, height = random:range(3, 5), random:range(3, 5), random:range(2, 4)
                local x, z = column * ManyLights.block, row * ManyLights.block
                parts[#parts + 1] = world:add({mesh = box, materials = {walls[random:integer(1, #walls)]}})
                places[#places + 1] = m.compose({x, height / 2, z}, m.quat(), {width, height, depth})
                parts[#parts + 1] = world:add({mesh = roof, materials = {roofMaterial}})
                places[#places + 1] = m.compose({x, height, z}, m.fromAxisAngle(m.vec3(0, 1, 0), math.pi / 4), {width, 1.6, depth})
            end
        end
    end
    local buffer = collections.newFloatBuffer(16 * #places)
    for index, place in ipairs(places) do
        buffer:set((index - 1) * 16 + 1, {place:unpack()})
    end
    world:setTransforms(parts, buffer)
end

-- Whether the lantern of the index is a spot light under the kind of the panel.
function ManyLights:isSpot(index)
    return self.kind == 'spot' or (self.kind == 'both' and index % 2 == 0)
end

-- Adds or removes lanterns until the town holds `count`, each with its home, its circle, its speed and its color.
function ManyLights:setCount(count)
    local world, random = self:renderWorld(), self.random
    for index = #self.lanterns + 1, count do
        local color = ManyLights.colors[random:integer(1, #ManyLights.colors)]
        local extent = ManyLights.extent
        local lantern = {
            homeX = random:range(-extent, extent), homeZ = random:range(-extent, extent),
            circle = random:range(1, 4), speed = random:range(0.3, 0.9) * (random:chance(0.5) and 1 or -1),
            phase = random:range(0, math.pi * 2), height = random:range(0.8, 3.2),
        }
        lantern.light = world:addLight({color = color, innerConeAngle = ManyLights.innerCone, outerConeAngle = ManyLights.outerCone, direction = m.vec3(0, -1, 0)})
        self.lanterns[index] = lantern
        self.bulbs[index] = world:add({mesh = self.bulb, materials = {self.glow}, tint = color, castsShadows = false})
        self.bulbBuffer[(index - 1) * 16 + 16] = 1
        self:shape(index)
    end
    for index = #self.lanterns, count + 1, -1 do
        world:removeLight(self.lanterns[index].light)
        world:remove(self.bulbs[index])
        self.lanterns[index], self.bulbs[index] = nil, nil
    end
    if self.readout then
        self.readout:set('count', 'selected', tostring(count))
    end
    self:drift(0)
    self:showCode()
end

-- Gives the lantern of the index the type, brightness and reach of its kind.
function ManyLights:shape(index)
    local light = self.lanterns[index].light
    local spot = self:isSpot(index)
    light.type = spot and 'spot' or 'point'
    light.intensity = spot and ManyLights.spotIntensity or ManyLights.pointIntensity
    light.range = spot and self.range * 1.6 or self.range
end

function ManyLights:setKind(kind)
    self.kind = kind
    self.readout:set('kind', 'selected', kind)
    for index in ipairs(self.lanterns) do
        self:shape(index)
    end
    self:drift(0)
    self:showCode()
end

function ManyLights:nextKind()
    for index, item in ipairs(ManyLights.kinds) do
        if item.id == self.kind then
            self:setKind(ManyLights.kinds[index % #ManyLights.kinds + 1].id)
            return
        end
    end
end

function ManyLights:nextCount(step)
    for index, item in ipairs(ManyLights.counts) do
        if tonumber(item.id) == #self.lanterns then
            local next = ManyLights.counts[m.clamp(index + step, 1, #ManyLights.counts)]
            self:setCount(tonumber(next.id))
            return
        end
    end
end

function ManyLights:setRange(range)
    self.range = range
    self.readout:set('range', 'value', range)
    for index in ipairs(self.lanterns) do
        self:shape(index)
    end
    self:showCode()
end

function ManyLights:setDrifting(drifting)
    self.drifting = drifting
    self.readout:set('drift', 'checked', drifting)
    self:showCode()
end

function ManyLights:call(point)
    self.lure = point
    self.callAge = 0
end

-- A tap or the action button calls the lanterns to the point of the ground under it.
function ManyLights:act(ray)
    local hit = ray:cast(m.planeFromPoint(m.vec3(0, 1, 0), m.vec3(0, 0, 0)))
    if hit then
        self:call(hit.point)
    end
end

-- Moves every lantern on its circle around its home, or around the point it was called to while the call lasts, and its bulb with it. Spot lights hang over the roofs and point down.
function ManyLights:drift(dt)
    if self.drifting then
        self.clock = self.clock + dt
    end
    self.callAge = self.callAge + dt
    local pull = 0
    if self.callAge < ManyLights.callTime then
        pull = 0.85 * math.min(1, self.callAge * 2) * math.min(1, (ManyLights.callTime - self.callAge) / 2)
    end
    local lureX, lureZ = self.lure.x, self.lure.z
    local buffer, clock = self.bulbBuffer, self.clock
    for index, lantern in ipairs(self.lanterns) do
        local angle = lantern.phase + clock * lantern.speed
        local centerX = lantern.homeX + (lureX - lantern.homeX) * pull
        local centerZ = lantern.homeZ + (lureZ - lantern.homeZ) * pull
        local x, z = centerX + math.cos(angle) * lantern.circle, centerZ + math.sin(angle) * lantern.circle
        local spot = self:isSpot(index)
        local y = spot and ManyLights.spotHeight or lantern.height + 0.4 * math.sin(clock * 1.3 + lantern.phase)
        lantern.light.position = m.vec3(x, y, z)

        local base = (index - 1) * 16
        local size = spot and 0.2 or 0.12
        buffer[base + 1], buffer[base + 6], buffer[base + 11] = size, size, size
        buffer[base + 13], buffer[base + 14], buffer[base + 15] = x, y, z
    end
    self:renderWorld():setTransforms(self.bulbs, buffer)
end

-- The card follows the count, the kind and the reach on screen.
function ManyLights:showCode()
    local count = #self.lanterns
    local lines = {string.format('for index = 1, %d do', count)}
    if self.kind == 'both' then
        lines[2] = string.format("    lights[index] = world:addLight({type = index %% 2 == 0 and 'spot' or 'point', range = %.1f, color = colors[index %% 6 + 1]})", self.range)
    else
        lines[2] = string.format("    lights[index] = world:addLight({type = '%s', range = %.1f, color = colors[index %% 6 + 1]})", self.kind, self.range)
    end
    lines[3] = 'end'
    if self.drifting then
        lines[4] = 'lights[index].position = m.vec3(x, y, z)  -- Each light moves on its own circle.'
    else
        lines[4] = '-- The lights stand still, so the view writes its clusters only when the camera moves.'
    end
    lines[5] = 'print(debug.stats().rendering.lights3D, debug.stats().rendering.lightsCut3D)'
    self:setCode(table.concat(lines, '\n'))
end

function ManyLights:update(dt)
    ManyLights.super.update(self, dt)
    if input.pressed('more') then
        self:nextCount(1)
    end
    if input.pressed('fewer') then
        self:nextCount(-1)
    end
    if input.pressed('kind') then
        self:nextKind()
    end
    if input.pressed('drift') then
        self:setDrifting(not self.drifting)
    end

    if self.drifting or self.callAge < ManyLights.callTime then
        debugging.beginScope('drift')
        self:drift(dt)
        debugging.endScope()
    end

    if self.readout:update(dt) then
        local readout = self.readout
        local rendering = readout.stats.rendering
        readout:show('lanterns', Readout.count(#self.lanterns))
        readout:show('taken', Readout.count(rendering.lights3D or 0))
        readout:show('cut', Readout.count(rendering.lightsCut3D or 0))
        readout:show('driftTime', Readout.milliseconds(Readout.scope('drift')))
        self:status(string.format('%s %s, the view takes %s and cuts %s, at %.0f frames per second.', Readout.count(#self.lanterns), ManyLights.kindNames[self.kind], Readout.count(rendering.lights3D or 0), Readout.count(rendering.lightsCut3D or 0), readout.stats.frame.fps))
    end
end

return ManyLights
