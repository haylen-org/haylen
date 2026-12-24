-- Prepared worlds: two pairs of closed crates on the plinth, whose lids of wood hide a surprise each. The surprises of the left pair stand in the world from the start, hidden, and the test compiles their pipelines ahead with `graphics3d.prepareAsync`. Those of the right pair join the world only as their crates open. The view never waits for them: it shows the crates and the plinth on, and each surprise comes in once its pipelines are ready. The test counts how many frames late each pair came after it opened for the first time, none for the left pair, and shows the counts on the labels.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local runner = require('harness.runner')

local PreparedWorlds = haylen.class('PreparedWorlds', Stage3D)

PreparedWorlds.yaw = math.rad(-14)
PreparedWorlds.pitch = math.rad(18)

-- The side of a crate, how far it rises, how long that takes in seconds, and the frames that the test counts after a pair opened, which outlast every pipeline.
PreparedWorlds.crate = 0.8
PreparedWorlds.rise = 1
PreparedWorlds.riseSeconds = 0.8
PreparedWorlds.countedFrames = 60

PreparedWorlds.bounds = m.box3d({-2.3, 0, -0.45}, {2.3, 1.8, 0.45})

-- The surprises from left to right: their pair, the mesh, the middle and the options of the material, whose pipelines nothing else in the scene draws with.
PreparedWorlds.surprises = {
    {pair = 'ahead', mesh = 'ball', at = m.vec3(-1.8, 0.3, 0), material = {baseColor = '#FFB3261E', roughness = 0.6, clearcoat = 1, clearcoatRoughness = 0.03}},
    {pair = 'ahead', mesh = 'knot', at = m.vec3(-0.75, 0.32, 0), material = {model = 'toon', baseColor = '#FF3BB88F', toonBands = 3}},
    {pair = 'late', mesh = 'shade', at = m.vec3(0.75, 0.3, 0), material = {model = 'lambert', baseColor = '#FFFFC93C', doubleSided = true}},
    {pair = 'late', mesh = 'ball', at = m.vec3(1.8, 0.3, 0), material = {model = 'blinnPhong', baseColor = '#B09B6FE0', alphaMode = 'blend'}},
}

-- What the label of each pair says before its count of late frames.
PreparedWorlds.names = {ahead = 'Prepared', late = 'Not prepared'}

PreparedWorlds.code = [[
local surprise = world:add({mesh = mesh, materials = {material}, visible = false})
graphics3d.prepareAsync(world, camera, {owner = self}):await()
surprise.visible = true
-- It shows in the next frame. Without the preparation it
-- comes late, while `surprise.awaitingPipelines` is true.]]

function PreparedWorlds:enter()
    self.results = Results(self.entry.code)
    self.results:set('ahead', 'waiting', 'A prepared surprise comes at once', 'The crates are closed.')
    self.pairs = {ahead = {crates = {}, surprises = {}, lift = 0}, late = {crates = {}, surprises = {}, lift = 0}}
    self.preparedFrames = 0
    self:look({bounds = PreparedWorlds.bounds, yaw = PreparedWorlds.yaw, pitch = PreparedWorlds.pitch})
    self:ground()

    local meshes = PreparedWorlds.meshes()
    local side = PreparedWorlds.crate
    local lid = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(side, side, side), radius = 0.04, segments = 4}))
    for _, surprise in ipairs(PreparedWorlds.surprises) do
        local pair = self.pairs[surprise.pair]
        pair.crates[#pair.crates + 1] = {at = m.vec3(surprise.at.x, side / 2, 0), instance = self:renderWorld():add({mesh = lid, materials = {self:material('wood')}})}
        local options = {mesh = meshes[surprise.mesh], materials = {graphics3d.newMaterial(surprise.material)}, transform = m.compose(surprise.at), visible = false}
        pair.surprises[#pair.surprises + 1] = surprise.pair == 'ahead' and self:renderWorld():add(options) or options
    end
    self:place()

    for name, middle in pairs({ahead = -1.275, late = 1.275}) do
        self.pairs[name].label = self:label({text = PreparedWorlds.names[name], at = m.vec3(middle, side, 0), around = PreparedWorlds.bounds, side = 'above'})
    end
    self:frame({
        hint = 'Open each pair of crates. The surprises on the left come at once, since their pipelines compiled ahead. Those on the right come some frames late, once their pipelines are ready, while the view shows everything else. A pipeline stays once it compiled, so only the first opening since the app started comes late.',
        controls = {
            ui.row{gap = 12,
                ui.button{id = 'ahead', text = 'Left crates', grow = 1, enabled = false, onClick = function() self:toggle('ahead') end},
                ui.button{id = 'late', text = 'Right crates', grow = 1, enabled = false, onClick = function() self:toggle('late') end},
            },
        },
    })
    self:prepare()
end

-- The meshes of the surprises, small enough for the inside of a crate.
function PreparedWorlds.meshes()
    local primitives = graphics3d.primitives
    return {
        ball = graphics3d.newMesh(primitives.sphere({radius = 0.3, widthSegments = 64, heightSegments = 32})),
        knot = graphics3d.newMesh(primitives.torusKnot({radius = 0.19, tube = 0.06, tubularSegments = 192, radialSegments = 24})),
        shade = graphics3d.newMesh(primitives.cylinder({topRadius = 0.16, bottomRadius = 0.28, height = 0.5, radialSegments = 64, capped = false})),
    }
end

-- The crates stay closed until the world is ready, as a loading screen would stay.
function PreparedWorlds:prepare()
    haylen.spawn(function()
        local _, message = graphics3d.prepareAsync(self:renderWorld(), self:eye(), {owner = self}):await()
        if message then
            error(message, 0)
        end
        self.ready = true
        self.gui:set('ahead', {enabled = true})
        self.gui:set('late', {enabled = true})
        self:log('The world was ready after %d frames.', self.preparedFrames)
    end, {owner = self})
end

-- Opens or closes a pair. The surprises of the right pair join the world as their crates open for the first time.
function PreparedWorlds:toggle(name)
    local pair = self.pairs[name]
    pair.open = not pair.open
    if pair.counted then
        return
    end
    pair.counted, pair.late = 0, 0
    for index, surprise in ipairs(pair.surprises) do
        local instance = name == 'late' and self:renderWorld():add(surprise) or surprise
        instance.visible = true
        pair.surprises[index] = instance
    end
end

-- Counts the frames in which a surprise of the pair still waited for its pipelines, and writes the count on the label of the pair.
function PreparedWorlds:count(name, pair)
    if not pair.counted or pair.counted >= PreparedWorlds.countedFrames then
        return
    end
    pair.counted = pair.counted + 1
    local waits = false
    for _, surprise in ipairs(pair.surprises) do
        waits = waits or surprise.awaitingPipelines
    end
    pair.late = pair.late + (waits and 1 or 0)
    if pair.counted < PreparedWorlds.countedFrames then
        return
    end
    Stage3D.setLabel(pair.label, string.format('%s, %d late', PreparedWorlds.names[name], pair.late))
    if name == 'ahead' then
        self.results:set('ahead', pair.late == 0 and 'pass' or 'fail', 'A prepared surprise comes at once', string.format('The surprises came %d frames late.', pair.late))
        self.results:flush()
    end
end

function PreparedWorlds:place()
    for _, pair in pairs(self.pairs) do
        for _, crate in ipairs(pair.crates) do
            crate.instance.transform = m.compose(crate.at + m.vec3(0, m.smoothstep(0, 1, pair.lift) * PreparedWorlds.rise, 0))
        end
    end
end

-- The automatic run opens the left pair and then the right one, and waits for both counts.
function PreparedWorlds:hasPendingSteps()
    local late = self.pairs.late
    return (late.counted or 0) < PreparedWorlds.countedFrames
end

function PreparedWorlds:playSteps()
    if runner.current ~= self or not self.ready then
        return
    end
    local ahead, late = self.pairs.ahead, self.pairs.late
    if not ahead.open then
        self:toggle('ahead')
    elseif not late.open and ahead.counted >= PreparedWorlds.countedFrames then
        self:toggle('late')
    end
end

function PreparedWorlds:update(dt)
    PreparedWorlds.super.update(self, dt)
    self.preparedFrames = self.ready and self.preparedFrames or self.preparedFrames + 1
    self:playSteps()
    for name, pair in pairs(self.pairs) do
        self:count(name, pair)
        local step = dt / PreparedWorlds.riseSeconds
        pair.lift = m.clamp(pair.lift + (pair.open and step or -step), 0, 1)
    end
    self:place()
    self:status(self.ready and string.format('The world was ready after %d frames', self.preparedFrames) or 'The world compiles its pipelines behind the closed crates')
end

return PreparedWorlds
