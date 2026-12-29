-- Streamed 3D world: a hot-air balloon flies over a land of hills, lakes and snowy peaks that a seed makes without end, in chunks of 32 by 32 meters around it. Each chunk samples its heights on the task pool, builds its vertices, colors and trees in a job of "haylen.jobs" within the budget of each frame, and becomes one mesh with three levels of detail, while the chunks the balloon leaves behind unload. The panel sets the view distance, the budget of the jobs and the autopilot and makes a new world, and a tap sends the balloon to a point of the land, so the readout shows the chunks loaded, building and waiting, the instances drawn and the triangles of the land.
local debugging = require('haylen.debug')
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local input = require('haylen.input')
local jobs = require('haylen.jobs')
local m = require('haylen.math')
local ui = require('haylen.ui')

local LandChunks = require('categories.stress.land-chunks')
local Lathe = require('categories.stress.lathe')
local OrbitView = require('harness.orbit-view')
local Readout = require('categories.stress.readout')
local Test = require('harness.test')
local Tour = require('categories.stress.tour')
local shapes = require('categories.graphics-3d.shapes')

local StreamedWorld = haylen.class('StreamedWorld', Test)

-- The camera starts at this turn around the balloon and looks down at it gently enough to keep the horizon in view.
StreamedWorld.yaw = math.rad(180)
StreamedWorld.pitch = math.rad(12)

StreamedWorld.firstSeed = 31
StreamedWorld.distances = {{id = '3', text = '3 chunks'}, {id = '5', text = '5 chunks'}, {id = '7', text = '7 chunks'}}
StreamedWorld.budgets = {{id = '2', text = '2 ms'}, {id = '4', text = '4 ms'}, {id = '8', text = '8 ms'}}
StreamedWorld.startDistance = 5
StreamedWorld.startBudget = 4

-- The balloon floats this many meters over the land or the water, at a cruise speed and up to a top speed in meters per second, and turns at most this many radians each second.
StreamedWorld.altitude = 16
StreamedWorld.cruise = 18
StreamedWorld.fastest = 60
StreamedWorld.acceleration = 20
StreamedWorld.turnRate = 1.2

-- The sky behind the land, light blue overhead and paler toward the horizon, in the light that the exposure of the camera shows as these colors.
StreamedWorld.skyLight = {{0, '#FF5F9AE0'}, {1, '#FFCFE2F2'}}

-- The camera sees this far in meters, and the sea reaches past it on every side, so the sea meets the sky at the horizon.
StreamedWorld.farPlane = 2000
StreamedWorld.seaWidth = 4400

-- The camera frames the land around the balloon this many meters from it on each axis, and the balloon reaches a point that a tap names once it is this close.
StreamedWorld.followReach = m.vec3(16, 5, 16)
StreamedWorld.arrival = 6

StreamedWorld.code = [[
local heights = noise:sampleGridAsync({columns = 35, rows = 35, x = x, y = y, step = 1 / 140, octaves = 5}):await()
local data = jobs.spawn(function() return LandChunks.vertices(heights, chunkX, chunkZ, seed) end, {owner = self}).promise:await()
local chunk = graphics3d.newMesh({positions = data.positions, normals = data.normals, colors = data.colors, indices = indices, lods = lods})
world:add({mesh = chunk, materials = {ground}, transform = m.compose({chunkX * 32, 0, chunkZ * 32})})
-- 5 chunks around the balloon, 4 ms of jobs each frame.]]

StreamedWorld.actions = {
    {name = 'fly', type = 'vector', up = {'key:w', 'key:up', 'button:dpadUp'}, down = {'key:s', 'key:down', 'button:dpadDown'}, left = {'key:a', 'key:left', 'button:dpadLeft'}, right = {'key:d', 'key:right', 'button:dpadRight'}, bindings = {{binding = 'stick:left', angularDeadZone = 0.26}}},
    {name = 'farther', type = 'button', bindings = {'key:equal', 'key:keypadAdd', 'button:north'}},
    {name = 'nearer', type = 'button', bindings = {'key:minus', 'key:keypadSubtract', 'button:west'}},
    {name = 'autopilot', type = 'button', bindings = {'key:p', 'button:south'}},
}

function StreamedWorld:enter()
    self.startedBudget = jobs.budget()
    jobs.setBudget(StreamedWorld.startBudget / 1000)
    self.orbit = OrbitView({owner = self, bounds = m.box3d(-StreamedWorld.followReach, StreamedWorld.followReach), yaw = StreamedWorld.yaw, pitch = StreamedWorld.pitch})
    local pane = self.orbit.panes[1]
    local world = pane.world
    pane.ownRig = true
    pane.sun.shadowDistance = 90
    pane.eye.background = {image = StreamedWorld.skyTexture(), fit = 'stretch', intensity = 1 / OrbitView.exposure}
    pane.eye.farPlane = StreamedWorld.farPlane
    self.seed = StreamedWorld.firstSeed
    self.land = LandChunks(self, world, self.seed)
    self.distance = StreamedWorld.startDistance
    self.budget = StreamedWorld.startBudget
    self.autopilot = true
    self.heading = 0
    self.speed = StreamedWorld.cruise
    self.clock = 0
    self.goal = nil
    self.turns = m.noise2d(5)
    self.position = m.vec3(0, self.land:heightAt(0, 0) + StreamedWorld.altitude, 0)

    self.water = world:add({mesh = shapes.floor(1), materials = {graphics3d.newMaterial({baseColor = {r = 0.16, g = 0.36, b = 0.52, a = 1}, roughness = 0.18})}, castsShadows = false})
    self.balloon = world:add({mesh = StreamedWorld.balloonMesh(), materials = {graphics3d.newMaterial({roughness = 0.6})}})
    self.orbit:moveSubject(self.position + m.vec3(0, 6, 0))

    self.readout = Readout(self, {
        {id = 'loaded', label = 'Chunks loaded'},
        {id = 'building', label = 'Chunks building'},
        {id = 'waiting', label = 'Chunks waiting'},
        {id = 'drawn', label = 'Instances drawn'},
        {id = 'culled', label = 'Instances outside the view'},
        {id = 'triangles', label = 'Triangles of the land'},
        {id = 'trees', label = 'Trees'},
        {id = 'streamTime', label = 'Streaming in Lua'},
        {id = 'scriptMemory', label = 'Script memory'},
    })
    self:frame({
        play = true,
        hint = 'The arrows, WASD, the left stick or the remote turn the balloon and change its speed, P or the south button turns the autopilot on and off, and plus and minus or the north and west buttons change the view distance. Chunks build nearest first, a few at a time, and the chunks left behind unload. Tap the land to send the balloon there, drag to turn the view, and use the wheel, a pinch, the right stick or Z and X to move it.',
        controls = {
            self.readout.node,
            ui.divider{},
            ui.label{text = 'View distance', font = 'caption', color = 'textMuted'},
            ui.segmentedControl{id = 'distance', accessibilityLabel = 'View distance', items = StreamedWorld.distances, selected = tostring(self.distance), onChange = function(event) self:setDistance(tonumber(event.selected)) end},
            ui.label{text = 'Budget of the jobs each frame', font = 'caption', color = 'textMuted'},
            ui.segmentedControl{id = 'budget', accessibilityLabel = 'Budget of the jobs each frame', items = StreamedWorld.budgets, selected = tostring(self.budget), onChange = function(event) self:setBudget(tonumber(event.selected)) end},
            ui.toggle{id = 'autopilot', text = 'Autopilot', checked = true, onChange = function(event) self:setAutopilot(event.checked) end},
            ui.button{id = 'newWorld', text = 'New world', onClick = function() self:newWorld() end},
        },
    })
    local actions = {}
    for _, list in ipairs({StreamedWorld.actions, OrbitView.actions()}) do
        for _, action in ipairs(list) do
            actions[#actions + 1] = action
        end
    end
    self:loadActions({actions = actions})
    self:showCode()
    if Tour.wanted(self) then
        Tour(self, self:tourSteps())
    end
end

function StreamedWorld:exit()
    StreamedWorld.super.exit(self)
    jobs.setBudget(self.startedBudget)
end

-- The texture of the sky, painted once for the app.
function StreamedWorld.skyTexture()
    if not StreamedWorld.skyImage then
        local sweep = graphics.newImage(4, 256)
        sweep:fillGradient({angle = math.pi / 2, stops = StreamedWorld.skyLight})
        StreamedWorld.skyImage = graphics.newTexture(sweep, {filter = 'linear'})
    end
    return StreamedWorld.skyImage
end

-- The balloon: a striped envelope, its neck and a basket under it, with its lowest point at its origin.
function StreamedWorld.balloonMesh()
    local red, cream, wicker = {0.78, 0.16, 0.12}, {0.95, 0.86, 0.66}, {0.46, 0.3, 0.16}
    local function stripes(band)
        return band % 2 == 0 and cream or red
    end
    return Lathe.mesh({
        {profile = function(rings) return Lathe.ball(4, rings, stripes) end, center = {0, 8.5, 0}},
        {profile = {{1.6, 5.2, red}, {0.7, 3, red}, {0, 3, red}}},
        {profile = {{0, 1.1, wicker}, {0.75, 1.1, wicker}, {0.6, 0, wicker}, {0, 0, wicker}}},
    }, {{segments = 16, rings = 10}, {segments = 8, rings = 6, screenSize = 0.08}}, 'stress-balloon')
end

-- The steps of the tour of the automatic run: the flight at every view distance and budget, a call to a point, the manual flight and a new world.
function StreamedWorld:tourSteps()
    local function step(change)
        return function()
            change()
            return string.format('a view of %d chunks and %d ms of jobs, with chunks loaded %d and building %d', self.distance, self.budget, self.land.loadedCount, self.land.buildCount)
        end
    end
    return {
        step(function() end),
        step(function() self:setDistance(7) end),
        step(function() self:setBudget(8) end),
        step(function() self:goTo(m.vec3(self.position.x + 120, 0, self.position.z - 60)) end),
        step(function() self:setBudget(2) end),
        step(function() self:setAutopilot(false) end),
        step(function() self:setDistance(3) end),
        step(function() self:newWorld() end),
        step(function() self:setAutopilot(true) end),
    }
end

function StreamedWorld:setDistance(distance)
    self.distance = distance
    self.readout:set('distance', 'selected', tostring(distance))
    self:showCode()
end

function StreamedWorld:setBudget(milliseconds)
    self.budget = milliseconds
    jobs.setBudget(milliseconds / 1000)
    self.readout:set('budget', 'selected', tostring(milliseconds))
    self:showCode()
end

function StreamedWorld:setAutopilot(flying)
    self.autopilot = flying
    self.readout:set('autopilot', 'checked', flying)
end

function StreamedWorld:newWorld()
    self.seed = self.seed + 1
    self.land:reseed(self.seed)
    self:showCode()
end

function StreamedWorld:goTo(point)
    self.goal = point
end

-- A tap sends the balloon to the point of the land under it, which the ray finds by walking over the heights.
function StreamedWorld:sendBalloon(ray)
    local reach = (self.distance + 1) * LandChunks.size
    local last = 0
    for distance = 2, reach * 2, 2 do
        local point = ray:at(distance)
        if point.y <= math.max(self.land:heightAt(point.x, point.z), LandChunks.water) then
            self:goTo(ray:at((last + distance) / 2))
            return
        end
        last = distance
    end
end

-- Turns and speeds the balloon from the devices, toward a point that a tap named, or by the slow noise of the autopilot, then moves it and keeps it over the land.
function StreamedWorld:fly(dt)
    local turnX, turnY = input.vector('fly')
    local turn = 0
    if turnX ~= 0 or turnY ~= 0 then
        self.goal = nil
        turn = -turnX * StreamedWorld.turnRate
        self.speed = m.clamp(self.speed - turnY * StreamedWorld.acceleration * dt, 0, StreamedWorld.fastest)
    elseif self.goal then
        local toward = math.atan(self.goal.x - self.position.x, self.goal.z - self.position.z)
        turn = m.clamp(m.wrapAngle(toward - self.heading) * 2, -StreamedWorld.turnRate, StreamedWorld.turnRate)
        if (self.goal.x - self.position.x) ^ 2 + (self.goal.z - self.position.z) ^ 2 < StreamedWorld.arrival ^ 2 then
            self.goal = nil
        end
    elseif self.autopilot then
        self.clock = self.clock + dt
        turn = self.turns:simplex(self.clock * 0.05, 7) * StreamedWorld.turnRate * 0.6
        self.speed = self.speed + (StreamedWorld.cruise - self.speed) * math.min(1, dt)
    end
    self.heading = self.heading + turn * dt

    local position = self.position
    local x = position.x + math.sin(self.heading) * self.speed * dt
    local z = position.z + math.cos(self.heading) * self.speed * dt
    local ground = math.max(self.land:heightAt(x, z), LandChunks.water)
    local y = position.y + (ground + StreamedWorld.altitude - position.y) * math.min(1, dt * 1.5)
    self.position = m.vec3(x, y, z)
    self.balloon.transform = m.compose(self.position, m.fromAxisAngle(m.vec3(0, 1, 0), self.heading))

    -- The sea follows the balloon on whole chunks.
    local size = LandChunks.size
    local width = StreamedWorld.seaWidth
    self.water.transform = m.compose({math.floor(x / size) * size, LandChunks.water - 0.05, math.floor(z / size) * size}, m.quat(), {width, 1, width})

    -- The camera follows the balloon, and turns behind it while the autopilot flies.
    local orbit = self.orbit
    orbit:moveSubject(self.position + m.vec3(0, 6, 0))
    if self.autopilot and not self.goal and turnX == 0 and turnY == 0 and orbit.control then
        local yaw = orbit:currentYaw()
        local turn = m.wrapAngle(self.heading + math.pi - yaw) * math.min(1, dt * 0.8)
        orbit:turnBy(-turn / OrbitView.rotateSpeed, 0)
    end
end

-- The card follows the view distance, the budget and the seed on screen.
function StreamedWorld:showCode()
    local lines = {
        string.format('local heights = noise:sampleGridAsync({columns = 35, rows = 35, x = x, y = y, step = 1 / %d, octaves = %d}):await()', LandChunks.scale, LandChunks.octaves),
        'local data = jobs.spawn(function() return LandChunks.vertices(heights, chunkX, chunkZ, seed) end, {owner = self}).promise:await()',
        'local chunk = graphics3d.newMesh({positions = data.positions, normals = data.normals, colors = data.colors, indices = indices, lods = lods})',
        string.format('world:add({mesh = chunk, materials = {ground}, transform = m.compose({chunkX * %d, 0, chunkZ * %d})})', LandChunks.size, LandChunks.size),
        string.format('-- Seed %d, %d chunks around the balloon, %d ms of jobs each frame.', self.seed, self.distance, self.budget),
    }
    self:setCode(table.concat(lines, '\n'))
end

function StreamedWorld:update(dt)
    StreamedWorld.super.update(self, dt)
    self.orbit:update(dt, self.stage)
    if self.orbit.tapped then
        self:sendBalloon(self.orbit:ray(self.orbit.tapX, self.orbit.tapY))
    end
    if input.pressed('farther') then
        self:setDistance(math.min(self.distance + 2, 7))
    end
    if input.pressed('nearer') then
        self:setDistance(math.max(self.distance - 2, 3))
    end
    if input.pressed('autopilot') then
        self:setAutopilot(not self.autopilot)
    end
    self:fly(dt)

    debugging.beginScope('stream')
    self.land:stream(self.position.x, self.position.z, self.distance)
    debugging.endScope()

    if self.readout:update(dt) then
        local readout, land = self.readout, self.land
        local rendering = readout.stats.rendering
        readout:show('loaded', Readout.count(land.loadedCount))
        readout:show('building', Readout.count(land.buildCount))
        readout:show('waiting', Readout.count(land.waiting))
        readout:show('drawn', Readout.count(rendering.instances3D or 0))
        readout:show('culled', Readout.count(rendering.culled3D or 0))
        readout:show('triangles', Readout.count(land:triangles()))
        readout:show('trees', Readout.count(land.treeCount))
        readout:show('streamTime', Readout.milliseconds(Readout.scope('stream')))
        readout:show('scriptMemory', string.format('%.1f MB', readout.stats.memory.scripts / 1048576))
        self:status(string.format('Chunks loaded %s, building %s and waiting %s, with %s triangles of land, at %.0f frames per second.', Readout.count(land.loadedCount), Readout.count(land.buildCount), Readout.count(land.waiting), Readout.count(land:triangles()), readout.stats.frame.fps))
    end
end

function StreamedWorld:render()
    self.orbit:render(self.stage)
end

return StreamedWorld
